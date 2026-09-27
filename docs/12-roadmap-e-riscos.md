# 12 — Roadmap, riscos e decisões em aberto

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> As durações pressupõem uma equipe de 3 a 4 pessoas em meio período. As datas são **ilustrativas**; ajuste à realidade da equipe.

## 1. Fases

| Fase | Objetivo | Entregas principais | Critério de saída |
|---|---|---|---|
| **0. Descoberta e validação** | Reduzir os maiores riscos antes de construir | Entrevistas com 5–10 pessoas do público; decisão das fontes de conteúdo; leitura dos termos atuais; **prova de conceito de áudio** (MP3 do microSD para o fone); **medição de consumo** | Posicionamento validado; A2DP funcionando por 1 h; autonomia estimada com dados reais |
| **1. Protótipo do dispositivo** | Player autônomo | Botões, índice SQLite, playlists, eventos locais, aleatório inteligente | Uso de um dia inteiro sem celular |
| **2. App + BLE** | Controlar o dispositivo | Pareamento seguro, *claim* (com servidor simulado), Wi-Fi, lista, remover, fixar, status em tempo real, envio de arquivos próprios | Comandos em ≤ 300 ms; remoção offline funcionando |
| **3. Nuvem MVP** | Reabastecimento automático | Contas, dispositivos, catálogo aberto + podcasts, processamento de mídia, sincronização por manifesto, telemetria, push | 100 itens sincronizados sem corrupção; retomada e idempotência testadas |
| **4. IA v1** | Curadoria automática | Quiz, importações, perfil de gosto, embeddings, ranqueamento, seleção por armazenamento, explicações | Métricas offline aceitáveis; prévia coerente para 5 perfis de teste |
| **5. Piloto** | Aprender com uso real | 5–20 usuários por 4 semanas, painel de métricas, ciclo de ajustes | Taxa de acerto da sincronização ≥ 50%; nenhum incidente de dados |
| **6. v2** | Diferenciais | Playlists por contexto, modo treino, assistente em linguagem natural, controle parental, placa própria | Definido após o piloto |

```mermaid
gantt
  title Roadmap sugerido - datas ilustrativas
  dateFormat YYYY-MM-DD
  axisFormat %d/%m
  todayMarker off
  section Descoberta
    Fase 0 - validação e prova de conceito :f0, 2026-10-05, 21d
  section Dispositivo
    Fase 1 - protótipo do dispositivo      :f1, after f0, 35d
  section App
    Fase 2 - app e BLE                     :f2, after f0, 35d
  section Nuvem
    Fase 3 - nuvem MVP                     :f3, after f2, 49d
  section IA
    Fase 4 - IA v1                         :f4, after f3, 35d
  section Piloto
    Fase 5 - piloto com usuários           :f5, after f4, 28d
  section Evolução
    Fase 6 - v2                            :f6, after f5, 56d
```

## 2. Estrutura sugerida do repositório

```text
PISH/
  docs/       documentação (esta pasta)
  firmware/   ESP-IDF (C), com PlatformIO/Arduino só na prova de conceito
  app/        Flutter
  backend/    FastAPI + workers (Python), migrações
  infra/      Terraform/OpenTofu
  tools/      utilitários (ex.: servidor de manifesto de teste, simulador de dispositivo)
```

Um **simulador de dispositivo** (script que fala o protocolo de sincronização) permite desenvolver a nuvem e o app sem depender do hardware.

## 3. Matriz de riscos

| ID | Risco | Prob. | Impacto | Mitigação |
|---|---|:---:|:---:|---|
| R-01 | O catálogo aberto não agrada quem ouve principalmente grandes sucessos | Alta | Alto | Posicionamento "sua coleção + podcasts + descoberta"; validar na Fase 0; Caminho B se houver demanda ([02 §4](02-analise-e-melhorias.md#4-três-caminhos-estratégicos-para-o-conteúdo)) |
| R-02 | Termos de terceiros mudam (Spotify, Jamendo, Last.fm) | Média | Alto | Fontes plugáveis; nada crítico depende de um único terceiro; revisão trimestral dos termos |
| R-03 | Autonomia insuficiente no formato relógio | Média | Alto | Medir na Fase 0; formato clip no MVP; otimizações de energia |
| R-04 | Falhas de áudio por coexistência Wi-Fi/Bluetooth | Média | Médio | Sincronizar na carga; pausar downloads durante a reprodução |
| R-05 | BLE instável entre modelos de celular | Alta | Médio | Matriz de testes com aparelhos Android e iOS; reconexão robusta; comandos idempotentes |
| R-06 | Corrupção do cartão | Baixa | Alto | Gravação atômica, hash, índice reconstruível |
| R-07 | Recomendações fracas no início | Média | Médio | Quiz + importações; exploração controlada; métricas desde o piloto |
| R-08 | Custos de nuvem (tráfego, LLM) | Baixa | Médio | Armazenamento sem custo de saída; limites de uso; medição por usuário |
| R-09 | Incidente de segurança ou vazamento | Baixa | Alto | Controles do [doc 11](11-seguranca-privacidade-legal.md); plano de resposta a incidentes |
| R-10 | Atrasos em homologação e certificações | Média | Médio | Módulo já homologado; planejar cedo (só importa para a venda) |
| R-11 | Escopo grande demais para a equipe | Alta | Alto | MVP enxuto (MoSCoW); tudo que é v2 fica fora do piloto |
| R-12 | Incompatibilidade com alguns fones (AVRCP, volume) | Média | Médio | Testar várias marcas; SBC como codec universal |
| R-13 | Dependência do ESP32 clássico, um chip mais antigo | Baixa | Médio | Camada de abstração de hardware no firmware; plano de evolução para LE Audio |

```mermaid
quadrantChart
  title Riscos - probabilidade x impacto
  x-axis Baixa probabilidade --> Alta probabilidade
  y-axis Baixo impacto --> Alto impacto
  quadrant-1 Tratar primeiro
  quadrant-2 Monitorar de perto
  quadrant-3 Aceitar
  quadrant-4 Mitigar
  R-01 catálogo: [0.85, 0.88]
  R-11 escopo: [0.78, 0.80]
  R-03 autonomia: [0.55, 0.85]
  R-02 termos: [0.50, 0.75]
  R-05 BLE: [0.80, 0.55]
  R-07 recomendação: [0.55, 0.58]
  R-04 coexistência: [0.58, 0.42]
  R-12 fones: [0.62, 0.35]
  R-10 Anatel: [0.45, 0.30]
  R-06 cartão: [0.22, 0.78]
  R-09 incidente: [0.15, 0.92]
  R-08 custos: [0.28, 0.45]
  R-13 chip: [0.20, 0.30]
```

## 4. Perguntas em aberto

Decisões que cabem à equipe e mudam as prioridades:

1. **O PISH é um projeto acadêmico (protótipo) ou pretende virar produto comercial?** Isso muda licenças (Jamendo e Last.fm comerciais), obrigações legais e investimento.
2. **Formato do MVP: relógio ou clip?** Depende da autonomia medida na Fase 0 ([05 §5](05-dispositivo.md#5-orçamento-de-energia)).
3. **Com tela ou sem tela?** Sem tela: mais barato e mais autonomia. Com tela: navegação e pareamento mais fáceis.
4. **Quais fontes de conteúdo entram no MVP?** Sugestão: arquivos próprios + Jamendo + podcasts.
5. **Público principal:** corredores, estudantes ou crianças? Cada um puxa funcionalidades diferentes (modo treino, podcasts, controle parental).
6. **Flutter ou React Native?** Depende da experiência da equipe ([06 §2](06-app-mobile.md#2-tecnologia-sugerida)).
7. **Qual nuvem?** A stack enxuta é recomendada; créditos acadêmicos ou de startup podem favorecer AWS, Google Cloud ou Azure.
8. **Orçamento de hardware do protótipo** e acesso a ferramentas (medidor de corrente, impressora 3D, fabricação de PCB).
9. **Modelo de negócio futuro:** venda do hardware, assinatura ou ambos? Isso afeta o custo aceitável por usuário.

## 5. Próximos passos (próximas 2 semanas)

- [ ] Responder às perguntas 1 a 4 acima
- [ ] Comprar: placa de desenvolvimento **ESP32-WROVER** (não S3!), módulo microSD, bateria LiPo com proteção, módulo medidor de corrente (ex.: INA219), um fone Bluetooth barato para testes
- [ ] Prova de conceito: tocar MP3 do microSD no fone (bibliotecas ESP32-A2DP + arduino-audio-tools) e medir a corrente
- [ ] Entrevistar 5–10 pessoas do público-alvo sobre o posicionamento (coleção + descoberta + podcasts)
- [ ] Criar contas de desenvolvedor no Jamendo e no Podcast Index e testar as APIs
- [ ] Ler os termos atuais de cada provedor ([02 §7](02-analise-e-melhorias.md#7-fontes-consultadas))
- [ ] Criar a estrutura do repositório (§2) e as convenções de contribuição
