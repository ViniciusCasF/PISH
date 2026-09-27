# 09 — IA e recomendação

> **Status:** proposta para discussão · **Última revisão:** set/2026

## 1. O que a IA precisa resolver

O dispositivo tem **espaço limitado** e toca **offline**. Por isso a IA não é um "radinho infinito": ela decide, a cada sincronização, **o que deve estar no cartão**, com três objetivos:

1. **Relevância:** o usuário deve ouvir (e gostar) do que foi baixado.
2. **Frescor e descoberta:** trazer novidades, sem sair demais do gosto da pessoa.
3. **Eficiência:** usar bem o espaço, a bateria e, principalmente, o **tempo de transferência por Bluetooth**: tudo chega pelo celular, e cada MB custa segundos (não trocar tudo todo dia).

Além disso, ela gera **playlists por contexto** (treino, foco, relaxar), **explica** as escolhas e, na v2, atende **pedidos em linguagem natural**.

## 2. Princípios

- **Dados de primeira mão primeiro:** o que o usuário faz no próprio dispositivo é o sinal mais valioso e não depende de terceiros.
- **Conformidade por projeto:** nenhum dado da API do Spotify entra em modelos ([02 §3.3](02-analise-e-melhorias.md#33-os-termos-do-spotify-proíbem-alimentar-ia-com-dados-da-plataforma)); as características de áudio são calculadas por nós.
- **Explicável e controlável:** toda escolha tem um motivo; o usuário ajusta a descoberta, fixa, remove e bloqueia.
- **Simples antes de sofisticado:** heurísticas bem medidas no MVP; modelos aprendidos quando houver dados próprios suficientes.
- **LLM como interface, não como motor:** o LLM traduz pedidos em filtros; quem escolhe as faixas é o motor de recomendação, sobre o catálogo permitido.

## 3. Sinais de entrada

| Sinal | Origem | Peso inicial | Observação |
|---|---|---|---|
| Curtir (pressão longa ou app) | Dispositivo / app | +3 | Explícito |
| Fixar | App | +2 | Explícito |
| Ouvir até o fim (≥ 90%) | Dispositivo | +1 | Implícito forte |
| Repetir (tocar de novo em até 7 dias) | Dispositivo | +1,5 | Implícito forte |
| Ouvir parcialmente (30–90%) | Dispositivo | +0,3 | |
| Pular nos primeiros 30 s | Dispositivo | −1 | Implícito negativo |
| Remover um item da IA | App / dispositivo | −1,5 + lápide | Não volta ao dispositivo (RN-02) |
| "Não gostei" / "não recomendar mais" | App | −3 / bloqueio | Explícito |
| Escuta importada | Arquivo de dados do Spotify, Last.fm, ListenBrainz | +0,5 por escuta (teto por faixa) | Com decaimento no tempo |
| Artista escolhido no quiz | Quiz | +2 no artista | Semente da partida a frio |
| Gênero ou humor escolhido no quiz | Quiz | Semente | |

**Decaimento:** `peso_efetivo = peso × 0,5^(idade_em_dias / 45)`, ou seja, meia-vida de 45 dias. O gosto muda, e o perfil acompanha.

*Os pesos são pontos de partida e devem ser calibrados no piloto (§15).*

## 4. Enriquecimento do catálogo

Cada item do catálogo passa **uma vez** pelo processamento de mídia ([08 §3.6](08-servicos-de-nuvem.md#36-processamento-de-mídia)):

| O quê | Como | Para quê |
|---|---|---|
| **Embedding de áudio** (512 dimensões) | CLAP (modelo aberto que relaciona áudio e texto) | Similaridade entre faixas; busca por texto ("violão calmo") no assistente |
| **BPM, tom, loudness** | Essentia | Modo treino, transições, normalização de volume |
| **Energia, dançabilidade, humor, voz × instrumental** | Classificadores do Essentia | Playlists por contexto e filtros do assistente |
| **Gêneros e tags** | Provedor + MusicBrainz + classificadores | Perfil legível, filtros, explicações |
| **Identidade** | MusicBrainz + impressão digital acústica (AcoustID) | Deduplicar e ligar escutas importadas a itens do catálogo |
| **Artistas semelhantes** | Dados abertos do ListenBrainz e relações do MusicBrainz | Expandir o gosto além das faixas conhecidas |

> Esses dados substituem os *audio features* do Spotify, que foram descontinuados para apps novos em 2024.

## 5. Visão geral do pipeline

```mermaid
flowchart LR
  subgraph entrada["Sinais"]
    s1["Uso no dispositivo"]
    s2["Feedback no app"]
    s3["Importações<br/>arquivo, Last.fm, ListenBrainz"]
    s4["Quiz"]
  end
  subgraph cat["Catálogo enriquecido"]
    c1["Embeddings"]
    c2["Features e tags"]
    c3["Artistas semelhantes"]
  end
  s1 & s2 & s3 & s4 --> perfil["Perfil de gosto<br/>afinidades, modos, perfil negativo"]
  perfil --> cand["Geração de candidatos"]
  cat --> cand
  cand --> rank["Ranqueamento<br/>pontuação + diversidade"]
  rank --> sel["Seleção sob restrição<br/>cota, rotação, regras"]
  sel --> lib["Biblioteca<br/>estado desejado"]
  lib --> man["Manifesto"]
  man --> dev["Dispositivo"]
  dev -->|"eventos de uso"| s1
```

## 6. Perfil de gosto

| Componente | Cálculo | Uso |
|---|---|---|
| **Afinidade por item** | Soma dos pesos dos sinais × decaimento | Base de tudo; alimenta `taste.item_stats.affinity` |
| **Centróide geral** | Média dos embeddings dos itens com afinidade positiva, ponderada pela afinidade | Similaridade geral |
| **Perfil negativo** | Média dos embeddings dos itens com afinidade negativa | Penalizar o que a pessoa costuma pular |
| **Modos de gosto** | *k-means* (k de 2 a 6, escolhido pela silhueta) sobre os itens positivos | Capturar gostos diferentes (ex.: "treino" e "estudo") sem misturá-los numa média sem sentido |
| **Afinidade por artista e por tag** | Soma das afinidades dos itens de cada artista ou tag | Candidatos por artista, explicações, perfil legível |

**Rótulo automático dos modos:** a partir das features médias do grupo. Ex.: BPM alto + energia alta → "treino"; instrumental + energia baixa → "foco".

**Escutas importadas sem item no catálogo** (ex.: um artista famoso que não está no catálogo aberto) viram **sementes de artista**: o sistema busca artistas semelhantes (ListenBrainz/MusicBrainz) **que existem** no catálogo.

## 7. Geração de candidatos

Para cada dispositivo, monta-se um conjunto de ~500 a 2.000 candidatos:

1. **Por similaridade:** para cada modo de gosto, os vizinhos mais próximos no espaço de embeddings (pgvector/HNSW, [07 §5](07-banco-de-dados.md#5-consultas-chave)).
2. **Por artista:** faixas ainda não ouvidas dos artistas favoritos e de artistas semelhantes a eles.
3. **Por tag:** itens bem avaliados das tags fortes do perfil.
4. **Exploração:** itens novos ou bem avaliados fora da "bolha", numa proporção definida pelo **nível de descoberta**.

**Filtros obrigatórios:** item ativo e com licença válida (RN-06); não está no dispositivo; sem lápide nem bloqueio; artista não bloqueado; filtro de explícito (RN-07); nunca itens privados de outros usuários.

## 8. Ranqueamento

**Pontuação (MVP, pesos ajustáveis):**

```text
pontuação = 0,40 × similaridade_com_o_modo
          + 0,20 × afinidade_com_o_artista
          + 0,15 × afinidade_com_as_tags
          + 0,10 × novidade
          + 0,10 × qualidade
          − 0,25 × similaridade_com_o_perfil_negativo
          − penalidades (histórico de pulos, excesso do mesmo artista, removido recentemente)
```

- **Novidade:** 1 para o que nunca foi ouvido, menor para o que esteve no dispositivo recentemente.
- **Qualidade:** taxa de conclusão agregada do item entre usuários da própria plataforma (sinal colaborativo, sem dados de terceiros).
- **Nível de descoberta `d` (0 a 1):** desloca pesos de similaridade para novidade e aumenta a fatia de exploração. Ex.: peso da novidade = 0,05 + 0,25·d.
- **Diversidade (MMR):** a lista final é montada item a item, escolhendo o que maximiza `λ·pontuação − (1−λ)·similaridade_máxima_com_os_já_escolhidos`, com λ ≈ 0,7. Há também um limite de N itens por artista.

**Evolução:** com algumas semanas de telemetria própria, trocar os pesos manuais por um modelo aprendido (ex.: *gradient boosting*) treinado **só com dados de primeira mão**. Rótulo: "tocado por ≥ 50% da duração em até 7 dias após a sincronização".

## 9. Seleção sob restrição de armazenamento e de transferência

É uma variação do **problema da mochila** com **duas** restrições: o espaço da cota no cartão e o **orçamento de transferência** da próxima noite (quantos MB o Bluetooth consegue levar). Como os itens têm tamanhos parecidos, uma estratégia gulosa por "pontuação por MB" com histerese resolve bem.

```text
cota_auto  = armazenamento_total × auto_quota_pct
orçamento  = min(vazão_mediana_medida × tempo_típico_de_conexão, max_transfer_mb_per_sync)
             # ex.: 60 KB/s × 60 min ≈ 215 MB ≈ 70 músicas em Opus
protegidos = fixados + manuais + arquivos próprios + podcasts + lápides   # nunca mexer
atuais     = itens de origem ai_auto no dispositivo

1. Recalcular a utilidade dos atuais:
   utilidade = pontuação × frescor − penalidade_por_pulos
   (itens que chegaram há mais de 21 dias e nunca tocaram perdem frescor)
2. Ordenar os candidatos por pontuação ÷ tamanho, aplicando MMR.
3. Para cada candidato, enquanto a rotação do dia < max_daily_rotation_pct
   e os bytes escolhidos < orçamento (menos o que já está reservado para itens manuais e podcasts):
     se couber no espaço livre da cota → adicionar
     senão, se for ≥ 15% melhor que o atual de menor utilidade → trocar (histerese)
     senão → parar
4. Registrar tudo em recommendation_runs/items, com os motivos.
5. Propor o resultado ao módulo de Biblioteca, que aplica as regras e gera a nova versão.
```

A histerese, o limite de rotação e o orçamento evitam que a biblioteca "mude demais" e que a transferência noturna não termine. Os itens escolhidos já chegam ao app **em ordem de prioridade**: se a noite acabar antes, o que ficou para trás é o menos importante.

## 10. Podcasts e audiolivros

- **Assinaturas:** cada episódio novo vira um item desejado (`origin = 'podcast'`) até `max_episodes` por podcast. Os mais antigos e não ouvidos saem quando o limite estoura.
- **Concluídos** saem após N dias (RN-09), exceto se fixados.
- Podcasts **não** usam a cota da IA. Ficam no espaço gerenciado pelo usuário, com limites por assinatura.
- **O celular baixa direto do publicador** (sem re-hospedar), preservando as estatísticas dele. Quando possível, o app **recomprime para voz** (ex.: Opus 32–48 kbps mono) antes de transferir, o que reduz o tempo de Bluetooth em 2 a 4 vezes.
- **Audiolivros (v2):** capítulos como itens, com posição de retomada; manter no dispositivo os próximos N capítulos.
- **Recomendar podcasts novos:** v2, a partir de tags e da semelhança de descrições.

## 11. Playlists por contexto e modo treino

*(v2)*

| Playlist | Regra inicial |
|---|---|
| **Treino** | BPM entre 150 e 180 (ou metade/dobro) e energia ≥ 0,7 |
| **Foco** | Instrumental ≥ 0,7 e energia ≤ 0,5 |
| **Relaxar** | Energia ≤ 0,4 |
| **Descobertas da semana** | Itens de exploração que entraram na última semana |
| **Favoritas** | Maior afinidade |

As regras vão no campo `rules` de `library.playlists`. A nuvem materializa a lista, e o dispositivo recebe as playlists no manifesto.

**Modo treino (no dispositivo):** o acelerômetro estima a cadência (passos por minuto), e o player escolhe a próxima faixa da playlist Treino com BPM próximo da cadência (±5%, ou metade/dobro). **Roda 100% no dispositivo:** a cadência não vai para a nuvem por padrão (dado de saúde, ver [11](11-seguranca-privacidade-legal.md)).

## 12. Assistente em linguagem natural (LLM)

*(v2)*

**Fluxo:** pedido em texto → LLM com **saída estruturada** (JSON validado por esquema) → validação e limites → motor de recomendação → prévia → confirmação do usuário ([04 §5.7](04-arquitetura.md#57-pedido-em-linguagem-natural)).

**Exemplo de intenção** para "2 horas de música animada pra correr amanhã, sem funk":

```json
{
  "activity": "corrida",
  "duration_min": 120,
  "energy": { "min": 0.7, "max": 1.0 },
  "bpm": { "min": 150, "max": 180 },
  "moods": ["animado"],
  "genres_include": [],
  "genres_exclude": ["funk"],
  "artists_include": [],
  "discovery": "medio",
  "text_query": "música animada para correr"
}
```

- `text_query` passa pelo **codificador de texto do CLAP** e vira um vetor comparável aos embeddings de áudio. É assim que "violão calmo" encontra violão calmo, sem depender de tags perfeitas.
- **Validação:** esquema JSON estrito; faixas numéricas limitadas; gêneros mapeados para o vocabulário de tags (os desconhecidos são ignorados); se o pedido for ambíguo, o app faz uma pergunta curta.
- **Segurança:** o LLM não tem ferramentas com efeito colateral nem escolhe faixas. A saída é validada e o usuário confirma, então o risco de injeção de prompt é baixo.
- **Privacidade:** envia só o texto do pedido e o vocabulário de tags, nunca o histórico pessoal. A transferência internacional fica documentada (LGPD, art. 33).
- **Modelo e custo:** começar com um modelo topo de linha e medir alternativas mais baratas com um conjunto de avaliação; usar *prompt caching* para a parte fixa e lotes para o que não é urgente ([08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos)). O LLM fica atrás de uma interface própria, então trocar de modelo ou de provedor não afeta o resto.

## 13. Explicabilidade

Cada item selecionado guarda os motivos estruturados (`recommendation_items.reasons`, `desired_items.reason`), e o app os transforma em frases com **modelos de texto** (sem LLM, sem custo, sem invenção):

| Tipo de motivo | Frase exibida |
|---|---|
| `similar_to` | "Parecida com *X*, que você curtiu" |
| `because_artist` | "Nova de *Artista*, que você ouve bastante" |
| `mode_match` | "Combina com o seu modo *Foco*" |
| `discovery` | "Descoberta: fora do seu padrão, mas perto do que você gosta" |
| `new_episode` | "Episódio novo de *Podcast*" |
| `user_request` | "Do seu pedido: *música animada para correr*" |

## 14. Partida a frio

- **Dia 0:** o quiz (3–5 gêneros, 3–10 artistas, nível de descoberta) cria modos iniciais a partir dos centróides das tags e da similaridade de artistas.
- **Exploração maior no início**, com a **primeira carga feita em etapas** (ex.: ~70 itens por noite, os de maior chance primeiro), para aprender mais rápido e transferir menos coisa errada.
- **Importações** aceleram: escutas que casam com o catálogo viram afinidade direta; as demais viram sementes de artista.
- Em uma a duas semanas de uso, os dados de primeira mão dominam o perfil.

## 15. Avaliação e métricas

**Offline** (antes de mudar pesos ou modelos): separar parte dos itens positivos de cada usuário e medir Recall@K e nDCG@K, além de cobertura e diversidade.

**Online** (métricas de produto, calibradas no piloto):

| Métrica | Definição | Meta inicial |
|---|---|---|
| **Taxa de acerto da sincronização** | % dos itens automáticos tocados ao menos uma vez em 7 dias | ≥ 50% |
| Pulos precoces | % das reproduções puladas em menos de 30 s | ≤ 25% |
| Conclusão média | % média ouvida por reprodução | ≥ 70% |
| Remoções de itens da IA | % dos itens automáticos removidos pelo usuário | ≤ 5% |
| Diversidade | Artistas distintos a cada 100 itens automáticos | ≥ 40 |
| Descoberta útil | % dos itens de exploração curtidos ou concluídos | ≥ 30% |
| Eficiência | MB transferidos por item efetivamente tocado | Tendência de queda |

**Testes A/B:** divisão por usuário, duração de pelo menos 2 semanas, métrica principal = taxa de acerto da sincronização.

## 16. Ciclo de vida dos modelos

- Pesos e parâmetros **versionados** no repositório. Cada execução grava `model_version` e `params` em `recommendation_runs`.
- Trocar o modelo de embedding significa **reprocessar** o catálogo numa nova versão (`media_embeddings.model`), rodar os dois em paralelo, comparar e só então virar a chave.
- **Avaliação em sombra:** a nova versão calcula seleções sem aplicá-las, para comparar com a atual antes de ativá-la.
- **Rollback:** voltar à versão anterior é trocar a configuração.

## 17. Conformidade e privacidade

- **Fontes permitidas nos modelos:** uso no dispositivo, feedback no app, quiz, arquivo de dados enviado pelo usuário, Last.fm/ListenBrainz (nos termos de cada um). **Nunca** dados obtidos pela API do Spotify.
- **Consentimento de personalização:** sem ele, a seleção usa só o quiz e escolhas editoriais e populares, sem histórico.
- **Inferências sensíveis:** não criar nem exibir rótulos que revelem religião, saúde, orientação sexual ou posição política. Tags com esse potencial ficam fora dos rótulos de perfil e nunca são usadas para anúncios nem compartilhadas.
- **Contas infantis:** filtro de explícito obrigatório e exploração restrita a conteúdo adequado.

## 18. Stack sugerida

| Parte | Sugestão |
|---|---|
| Linguagem | Python 3.12 |
| Features de áudio | Essentia (e seus modelos pré-treinados) |
| Embeddings de áudio e texto | CLAP (PyTorch) |
| Busca vetorial | pgvector (índice HNSW) |
| Agrupamento e modelos clássicos | scikit-learn; *gradient boosting* na evolução |
| Transcodificação e loudness | FFmpeg (filtro de loudness EBU R128) |
| Impressão digital acústica | Chromaprint / AcoustID |
| LLM (v2) | Claude via API, atrás de uma interface própria |
| Experimentos | Registros em `recommendation_runs` + notebooks de análise |
