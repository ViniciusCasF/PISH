# 01 — Visão geral do produto

> **Status:** proposta para discussão · **Última revisão:** set/2026

## 1. A ideia em uma frase

**Ideia original:** um dispositivo vestível, parecido com um smartwatch, que guarda músicas num cartão microSD e as transmite por Bluetooth para o fone. Uma IA analisa as playlists do Spotify do usuário para entender o gosto dele e baixa músicas automaticamente. Um app de celular controla o dispositivo: baixar manualmente, ver o que está salvo e remover músicas.

**Ideia refinada (após a análise do [documento 02](02-analise-e-melhorias.md)):**

> **PISH é um player de música vestível autônomo: ele guarda e toca as músicas sozinho, sem o celular por perto.** Para receber músicas novas, ele entra no **modo de download**: com o PISH e o celular na mesma rede Wi-Fi, o dispositivo abre uma porta na rede e o app envia músicas, podcasts e audiolivros de **fontes que permitem uso offline**, escolhidos por uma IA que aprende o gosto do usuário, principalmente com o que ele ouve, pula e curte no próprio dispositivo. Na hora de ouvir, o áudio vai para o fone **por Bluetooth**, em qualquer lugar. O histórico do Spotify (pelo arquivo de dados que o próprio usuário baixa) e serviços como Last.fm e ListenBrainz entram como **fontes opcionais de sinais de gosto**. O Spotify **nunca** é fonte de áudio.

## 2. Problema e oportunidade

| Dor do usuário | Como é resolvida hoje | Limitação |
|---|---|---|
| Quer correr, treinar ou se deslocar **sem levar o celular** | Smartwatches com música offline (Garmin, Apple Watch, Wear OS) | Caros; o usuário precisa escolher o que baixar; bateria do relógio disputada com outras funções |
| **Curadoria offline dá trabalho** | Baixar playlists manualmente no app de streaming | As músicas ficam "velhas"; ninguém atualiza a playlist offline toda semana |
| Espaço limitado no dispositivo | O usuário escolhe o que apagar | Decisão manual e chata; sem critério de uso real |
| Quer um player simples e barato | Players MP3 genéricos | Sem inteligência nenhuma: arrastar arquivos pelo computador |

**Oportunidade:** um player com **curadoria automática contínua**, ou seja, "quase zero manutenção". O app deixa a próxima remessa pronta no celular; quando o PISH e o celular se encontram na mesma rede (normalmente em casa, com o PISH carregando), parte do conteúdo é trocada por coisas novas e relevantes, e a IA aprende com o uso real.

## 3. Proposta de valor

1. **Sem celular para ouvir:** guarda e toca sozinho, a qualquer distância do celular. O celular só entra para abastecer e controlar.
2. **Abastece sem trabalho:** no **modo de download**, com o PISH e o celular na mesma rede Wi-Fi, o app envia as novidades que a IA escolheu e que ele já deixou prontas; o usuário acorda com conteúdo novo.
3. **Aprende com você:** cada "pular", "curtir" e "ouvir até o fim" melhora as próximas escolhas.
4. **Você no controle:** pelo app, dá para baixar, fixar (nunca apagar), remover e bloquear itens, além de ajustar quanto a IA pode ocupar do cartão.
5. **Mais do que música:** podcasts com download automático de episódios novos e audiolivros de domínio público.
6. **Privacidade por padrão:** dados mínimos, consentimento claro, exportação e exclusão (LGPD).

## 4. Público-alvo e personas

| Persona | Contexto | O que valoriza | Implicações no produto |
|---|---|---|---|
| **Ana, 28, corredora amadora** | Treina 4×/semana e não quer carregar o celular | Leveza, bateria, música com energia no ritmo da passada | Modo treino (BPM × cadência), botões físicos, bom encaixe no pulso |
| **Lucas, 19, estudante** | 2 h/dia de ônibus e metrô; plano de dados limitado | Economizar bateria e dados do celular; podcasts | Podcasts automáticos, retomada de episódio, sincronização em casa |
| **Carla, 41, mãe** | Quer dar um player ao filho de 10 anos sem dar um celular | Controle de conteúdo e segurança | Filtro de conteúdo explícito, controle parental, dados de criança (LGPD, art. 14) |

## 5. Principais casos de uso

| ID | Caso de uso | Ator | Detalhamento |
|---|---|---|---|
| UC-01 | Configurar o dispositivo pela primeira vez (conta, pareamento BLE, chave da rede local, Wi-Fi, fone) | Usuário | [04 §5.1](04-arquitetura.md#51-primeira-configuração) |
| UC-02 | Conectar fontes de gosto (arquivo de dados do Spotify, Last.fm, ListenBrainz, quiz) | Usuário | [04 §5.2](04-arquitetura.md#52-conectar-fonte-de-gosto-e-gerar-perfil) |
| UC-03 | Abastecer o dispositivo no modo de download (pelo app, pelo botão ou automático na carga, com o celular na mesma rede) | Usuário / app / IA | [04 §5.3](04-arquitetura.md#53-sincronização-no-modo-de-download) |
| UC-04 | Buscar no catálogo e baixar manualmente para o dispositivo | Usuário | [04 §5.4](04-arquitetura.md#54-download-manual-pelo-app) |
| UC-05 | Transferir arquivos próprios do celular para o dispositivo | Usuário | [04 §5.8](04-arquitetura.md#58-transferência-de-arquivos-próprios) |
| UC-06 | Ver o que está no dispositivo e o uso do armazenamento | Usuário | [06](06-app-mobile.md) |
| UC-07 | Remover itens (pelo app, online ou offline, ou pelo próprio dispositivo) | Usuário | [04 §5.5](04-arquitetura.md#55-remoção-de-item) |
| UC-08 | Fixar itens/playlists para a IA nunca removê-los | Usuário | [03 RN-01](03-requisitos.md#4-regras-de-negócio) |
| UC-09 | Ouvir offline e dar feedback (curtir, pular) | Usuário | [04 §5.6](04-arquitetura.md#56-reprodução-e-ciclo-de-feedback) |
| UC-10 | Pedir em linguagem natural ("2 h de música animada para correr") | Usuário | [04 §5.7](04-arquitetura.md#57-pedido-em-linguagem-natural) |
| UC-11 | Assinar podcasts e receber episódios novos automaticamente | Usuário | [09 §10](09-ia-e-recomendacao.md#10-podcasts-e-audiolivros) |
| UC-12 | Atualizar o firmware (o app envia a imagem no modo de download) | Sistema | [05 §8](05-dispositivo.md#8-atualização-de-firmware-ota) |
| UC-13 | Exportar ou excluir os próprios dados (LGPD) | Usuário | [11 §3](11-seguranca-privacidade-legal.md#3-lgpd--privacidade) |
| UC-14 | Controlar o dispositivo à distância (baixar, remover, fixar com o dispositivo longe; vale no próximo modo de download) | Usuário | [04 §5.9](04-arquitetura.md#59-controle-à-distância) |

## 6. Escopo: MVP × versões futuras

| Funcionalidade | MVP | v2 | Futuro |
|---|:---:|:---:|:---:|
| Reprodução offline via Bluetooth (A2DP) a partir do microSD | ✅ | | |
| Botões físicos + controle pelos botões do fone (AVRCP) | ✅ | | |
| App: parear, ver biblioteca, armazenamento, remover, fixar | ✅ | | |
| Modo de download: o app envia pela rede Wi-Fi local, com manifesto (estado desejado × real) | ✅ | | |
| Pré-carregamento da próxima remessa no celular | ✅ | | |
| Hotspot do celular como rede alternativa | ✅ | | |
| Catálogo aberto (Creative Commons) + podcasts | ✅ | | |
| Arquivos próprios do usuário (celular → dispositivo) | ✅ | | |
| IA v1: perfil de gosto (quiz + importação + uso) e seleção por armazenamento | ✅ | | |
| Importar histórico (arquivo de dados do Spotify, Last.fm, ListenBrainz) | ✅ | | |
| Explicação "por que esta música?" | ✅ | | |
| Playlists automáticas por contexto (treino, foco, relaxar) | | ✅ | |
| Assistente em linguagem natural (LLM) | | ✅ | |
| Modo treino: BPM ↔ cadência (acelerômetro) | | ✅ | |
| Audiolivros de domínio público | | ✅ | |
| Controle parental | | ✅ | |
| Rede própria do PISH (SoftAP) para redes que isolam aparelhos | | ✅ | |
| Cofre pessoal na nuvem para arquivos próprios | | | ✅ |
| Dispositivo baixa sozinho da nuvem, sem o celular (caminho opcional) | | | ✅ |
| Catálogo licenciado (gravadoras) com DRM | | | ✅ |
| Parceria oficial de hardware com serviço de streaming | | | ✅ |
| Placa própria miniaturizada, certificação Anatel | | | ✅ |

## 7. Concorrentes e diferenciais

| Produto | Offline sem celular | Curadoria automática | Observação |
|---|:---:|:---:|---|
| Relógios Garmin com música | ✅ | Parcial (playlists do serviço) | Parceria oficial com serviços de streaming; o usuário escolhe as playlists |
| Apple Watch / Wear OS | ✅ | Parcial | Ecossistema fechado; bateria curta com música |
| Mighty Vibe (clip) | ✅ | Não | "iPod Shuffle do Spotify"; funcionava via **parceria oficial** com Spotify/Amazon Music ([ref.](https://www.gearpatrol.com/tech/a537347/mighty-vibe-review/)) |
| Players MP3 genéricos | ✅ | Não | Gestão manual pelo computador |
| **PISH** | ✅ | **Sim, contínua e explicável** | Multi-fonte (catálogo aberto, arquivos próprios, podcasts); aprende com uso real |

> O caso Mighty Vibe mostra que **a demanda existe**, mas também que tocar o catálogo de um grande serviço de streaming offline **exige parceria formal**. Por isso o PISH começa com fontes abertas e deixa essa parceria como caminho de longo prazo (ver [02 §3.1](02-analise-e-melhorias.md#31-o-spotify-não-permite-baixar-músicas)).

## 8. Premissas e restrições

- **P-01:** não é possível, técnica nem legalmente, baixar o áudio do Spotify para o dispositivo (ver [02](02-analise-e-melhorias.md)).
- **P-02:** o dispositivo não tem rede celular e **não acessa a internet**. Ele usa **Wi-Fi 2,4 GHz** no modo de download, para receber os arquivos do app pela rede local, e **Bluetooth** para o áudio do fone (Clássico) e para o app (BLE).
- **P-03:** o projeto começa como **protótipo** (acadêmico ou de validação). Os custos de licenciamento comercial ficam fora do MVP. *Confirmar com a equipe.*
- **P-04:** o público inicial está no Brasil (LGPD, Anatel, região de nuvem em São Paulo quando possível).
- **P-05:** os fones-alvo são fones Bluetooth comuns (A2DP com codec SBC). Fones que só suportam LE Audio ficam fora do MVP.
- **P-06 (decisão da equipe):** o áudio para o fone é **sempre por Bluetooth**. É inegociável: se um chip não permitir, troca-se o chip.
- **P-07 (decisão da equipe):** o dispositivo é **autônomo para guardar e tocar**. O celular não participa de guardar nem de tocar, e o dispositivo toca mesmo muito longe dele.
- **P-08 (decisão da equipe):** o abastecimento é pelo **modo de download**: o dispositivo abre uma porta na rede Wi-Fi e o app, na mesma rede, envia as músicas por requisições HTTP ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)).

## 9. Mapa mental do produto

```mermaid
mindmap
  root((PISH))
    Dispositivo
      Reprodução offline
      Bluetooth para fones
      microSD
      Modo de download
      Botões e vibração
      Bateria e carga
    App mobile
      Pareamento e Wi-Fi
      Envio ao dispositivo
      Biblioteca e armazenamento
      Download manual
      Remover e fixar
      Assistente
    Nuvem
      Contas e dispositivos
      Catálogo e podcasts
      Sincronização
      Telemetria
    IA
      Perfil de gosto
      Seleção por espaço
      Playlists por contexto
      Explicações
    Confiança
      LGPD
      Licenças e termos
      Segurança
```
