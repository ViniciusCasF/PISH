# 04 — Arquitetura do sistema

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **Decisão da equipe:** todo o áudio chega ao dispositivo **por Bluetooth**, vindo do celular. O dispositivo não tem Wi-Fi ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte)).

## 1. Princípios arquiteturais

1. **Offline-first:** o dispositivo toca tudo sem internet. O celular só é necessário para configurar, controlar e reabastecer.
2. **A nuvem decide, o dispositivo executa:** a nuvem calcula o **estado desejado** de cada dispositivo, o dispositivo relata o **estado real**, e a sincronização reconcilia os dois (modelo declarativo).
3. **Tudo por Bluetooth, com o celular como ponte:** Bluetooth Clássico leva o áudio ao fone; BLE leva comandos e arquivos entre o celular e o dispositivo. **O celular é a única ligação do dispositivo com a internet.**
4. **Gosto separado de conteúdo:** fontes de gosto e provedores de áudio são plugáveis e independentes ([02 §3.4](02-analise-e-melhorias.md#34-de-onde-vem-o-áudio-provedores-de-conteúdo-plugáveis)).
5. **Cada byte transferido conta:** arquivos compactos (Opus), transferência incremental, pré-download no celular e orçamento de transferência por noite.
6. **Confiança ponta a ponta:** o celular apenas repassa. Os manifestos são **assinados pela nuvem** e os relatórios são **assinados pelo dispositivo**, então nenhum dos lados depende de confiar no app.
7. **Idempotência:** toda mensagem pode ser repetida sem efeito duplicado (IDs de mudança, versões de manifesto, hash de arquivo, blocos confirmados).
8. **Simplicidade operacional:** monólito modular + workers na nuvem ([ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem)).

## 2. Visão de contexto (C4 — nível 1)

```mermaid
flowchart TB
  user(["Usuário"])
  spot["Spotify<br/>arquivo de dados, opcional"]
  idp["Provedor de identidade"]
  subgraph pish["Sistema PISH"]
    app["App mobile<br/>ponte com a nuvem"]
    dev["Dispositivo PISH<br/>só Bluetooth"]
    cloud["Nuvem PISH<br/>API, IA e catálogo"]
  end
  fone["Fone Bluetooth"]
  subgraph ext["Serviços de terceiros"]
    direction LR
    lfm["Last.fm e<br/>ListenBrainz"]
    cc["Jamendo e LibriVox<br/>conteúdo aberto"]
    pod["Podcasts<br/>RSS e Podcast Index"]
    mb["MusicBrainz<br/>e AcoustID"]
    llm["Provedor<br/>de LLM"]
    push["FCM e APNs<br/>push"]
  end
  user -->|"usa"| app
  user -->|"ouve e controla"| dev
  spot -.->|"arquivo baixado pelo usuário"| app
  app -->|"login"| idp
  app <-->|"BLE: controle e arquivos"| dev
  app <-->|"HTTPS: API, manifestos e downloads"| cloud
  app -->|"HTTPS: baixa episódios"| pod
  dev -->|"Bluetooth Clássico: A2DP e AVRCP"| fone
  cloud --> ext
```

## 3. Visão de containers (C4 — nível 2)

```mermaid
flowchart LR
  subgraph movel["Celular"]
    app["App mobile<br/>Flutter"]
    cache[("Cache de mídia<br/>+ SQLite local")]
    app --- cache
  end
  subgraph vest["Dispositivo PISH"]
    fw["Firmware<br/>Bluetooth dual-mode"]
    sd[("microSD<br/>áudio + índice SQLite")]
    fw --- sd
  end
  subgraph nuvem["Nuvem PISH"]
    api["API - monólito modular<br/>Python e FastAPI"]
    wk["Workers<br/>jobs assíncronos"]
    sch["Agendador"]
    q[["Fila de jobs"]]
    db[("PostgreSQL + pgvector")]
    obj[("Armazenamento de objetos<br/>áudio, firmware, exportações")]
    cdn["CDN"]
    api --> db
    api --> q
    sch --> q
    q --> wk
    wk --> db
    wk --> obj
    obj --> cdn
  end
  app -->|"REST HTTPS + JWT"| api
  app -->|"HTTPS: download com URL assinada"| cdn
  app <-->|"BLE: comandos, manifesto,<br/>arquivos e relatórios"| fw
  fw -.->|"A2DP"| fone["Fone Bluetooth"]
```

| Container | Responsabilidade | Tecnologia sugerida | Detalhes |
|---|---|---|---|
| Firmware do dispositivo | Tocar, indexar, receber arquivos, aplicar manifestos, registrar eventos, falar BLE e A2DP | SDK do chip escolhido (ex.: ModusToolbox/BTSDK no CYW20721, ESP-IDF no ESP32); SQLite no microSD | [05](05-dispositivo.md) |
| App mobile | Onboarding, controle, biblioteca, busca e, principalmente, **ponte**: baixar, guardar em cache e transferir via Bluetooth | Flutter + BLE (com plugin nativo para L2CAP) + Drift (SQLite) | [06](06-app-mobile.md) |
| API | Regras de negócio, autenticação, manifestos assinados, catálogo, IA online | Python 3.12 + FastAPI | [08](08-servicos-de-nuvem.md) |
| Workers | Importações, ingestão de catálogo, transcodificação (Opus), embeddings, recomendação em lote, exportação LGPD | Python + fila de jobs; FFmpeg, Essentia, CLAP | [08](08-servicos-de-nuvem.md), [09](09-ia-e-recomendacao.md) |
| PostgreSQL + pgvector | Fonte da verdade, busca vetorial | PostgreSQL 16 gerenciado | [07](07-banco-de-dados.md) |
| Armazenamento de objetos + CDN | Áudio transcodificado, firmware, exportações (baixados pelo **celular**) | Compatível com S3 (ex.: Cloudflare R2) | [08](08-servicos-de-nuvem.md) |

## 4. Canais de comunicação

| De → Para | Canal | Protocolo | Proteção | Uso |
|---|---|---|---|---|
| App → Nuvem | Internet | HTTPS, REST/JSON | JWT do provedor de identidade | Conta, biblioteca, catálogo, IA e sincronização **em nome do dispositivo** |
| App → CDN e publicadores | Internet (por padrão, Wi-Fi do celular) | HTTPS | URL assinada (CDN) ou pública (podcast) | Baixar áudio e firmware para o cache do celular |
| App ↔ Dispositivo (controle) | BLE | GATT + mensagens CBOR | Pareamento LE Secure Connections | Comandos, status, listagem, *claim* |
| App → Dispositivo (dados) | BLE | L2CAP CoC (ou GATT sem resposta); SPP opcional no Android | Link criptografado + manifesto assinado + SHA-256 por arquivo | Manifesto, arquivos de mídia, firmware |
| Dispositivo → App (relatórios) | BLE | GATT ou L2CAP | Relatório e eventos **assinados pelo dispositivo** | Estado real, mudanças locais, eventos de uso |
| Dispositivo → Fone | Bluetooth Clássico | A2DP (SBC) + AVRCP | Pareamento SSP | Áudio e botões do fone |
| Nuvem → Terceiros | Internet | REST, OAuth 2.0 | Chaves e tokens em cofre | Last.fm, ListenBrainz, Jamendo, Podcast Index, LLM, push |

Contratos detalhados em [10 — Interfaces e protocolos](10-interfaces-e-protocolos.md).

## 5. Fluxos principais

### 5.1 Primeira configuração

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant D as Dispositivo
  participant N as Nuvem
  participant F as Fone
  U->>A: Cria conta ou faz login
  A->>N: Registra consentimentos
  U->>D: Liga o dispositivo pela primeira vez
  D-->>A: Anúncio BLE "PISH-7F3A"
  A->>D: Conecta e inicia pareamento (LE Secure Connections)
  D->>U: Mostra código de 6 dígitos
  U->>A: Confirma o código
  A->>D: CLAIM_GET_NONCE
  D-->>A: serial, nonce e assinatura com a chave de fábrica
  A->>N: POST /v1/devices/claim
  N->>N: Verifica a assinatura com a chave pública registrada
  N-->>A: device_id e vínculo assinado pela nuvem
  A->>D: CLAIM_COMPLETE com o vínculo, a hora atual e o fuso
  D->>D: Confere a assinatura da nuvem e guarda o vínculo
  U->>A: Toca em "Parear fone"
  A->>D: BT_SCAN_HEADPHONES
  D-->>A: Lista de fones encontrados
  U->>A: Escolhe o fone
  A->>D: BT_PAIR_HEADPHONE
  D->>F: Pareamento Bluetooth Clássico (SSP)
  D-->>A: Fone pareado
  Note over A,N: Segue para o quiz (5.2) e para a primeira carga, feita em etapas (5.3)
```

### 5.2 Conectar fonte de gosto e gerar perfil

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant N as API
  participant W as Workers
  participant X as Last.fm ou ListenBrainz
  participant S as Armazenamento
  participant DB as PostgreSQL
  alt Quiz de onboarding
    U->>A: Escolhe gêneros, artistas e humores
    A->>N: POST /v1/taste/quiz
  else Arquivo de dados do Spotify
    U->>A: Seleciona o .zip recebido do Spotify
    A->>N: POST /v1/taste/imports
    N-->>A: URL de upload assinada
    A->>S: Envia o arquivo
  else Last.fm ou ListenBrainz
    U->>A: Conectar conta
    A->>N: POST /v1/taste/sources/lastfm/connect
    N-->>A: URL de autorização
    U->>X: Autoriza o acesso
    X-->>N: Callback com token
  end
  N->>DB: Registra fonte e job de importação
  N-)W: Evento taste.import_requested
  opt Arquivo enviado
    W->>S: Lê o arquivo e o apaga ao terminar
  end
  opt Conta conectada
    W->>X: Busca histórico e top artistas
  end
  W->>W: Normaliza e resolve entidades (MusicBrainz)
  W->>DB: Grava sinais de gosto
  W->>W: Recalcula o perfil de gosto
  W->>DB: Grava perfil e nova execução de recomendação
  W-)N: Evento taste.profile_updated
  N-->>A: Push: "Seu perfil está pronto"
```

### 5.3 Sincronização automática (celular como ponte)

```mermaid
sequenceDiagram
  autonumber
  participant R as Recomendação
  participant N as API
  participant C as CDN
  participant A as App no celular
  participant D as Dispositivo
  Note over R: Job diário, antes da janela noturna, recalcula o estado desejado
  R->>N: Atualiza o estado desejado e a versão
  Note over A: Durante o dia, com o celular no Wi-Fi
  A->>N: POST /v1/devices/{id}/sync com o último relatório assinado do dispositivo
  N-->>A: Manifesto assinado para o dispositivo + lista de downloads
  A->>C: Baixa os arquivos novos para o cache (URLs assinadas)
  Note over A,D: À noite: dispositivo carregando e sem tocar, celular por perto
  A->>D: Conecta via BLE e envia o manifesto assinado
  D->>D: Confere a assinatura e remove os itens que saíram
  loop Cada item novo, dentro do orçamento da noite
    A->>D: Transfere o arquivo em blocos (L2CAP ou GATT)
    D-->>A: Confirma os blocos recebidos
    D->>D: Confere o SHA-256, move para a biblioteca e indexa
  end
  D-->>A: Relatório assinado (aplicados, falhas, inventário) + eventos de uso
  A->>N: POST /v1/devices/{id}/sync/{sessão}/report e eventos
  A->>A: Libera do cache os arquivos já transferidos
  N-)A: Push "Sincronização concluída: +18 músicas, 2 episódios"
```

### 5.4 Download manual pelo app

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant N as API
  participant C as CDN
  participant D as Dispositivo
  U->>A: Busca "lo-fi para estudar"
  A->>N: GET /v1/catalog/search?q=lo-fi
  N-->>A: Resultados com licença e tamanho
  U->>A: Enviar ao dispositivo
  A->>N: POST /v1/devices/{id}/items com media_item_id
  N->>N: Valida licença, espaço previsto e regras
  alt Falta espaço fora da cota da IA
    N-->>A: 409 sem espaço, com sugestões de remoção
  else Tudo certo
    N->>N: Estado desejado com origem manual e versão +1
    N-->>A: 202 pendente
    A->>N: POST /v1/devices/{id}/sync
    N-->>A: Manifesto assinado + download do item
    A->>C: Baixa o arquivo para o cache
    opt Dispositivo conectado via BLE
      A->>D: Manifesto + transferência do arquivo (fluxo 5.3)
    end
  end
```

Se o dispositivo não estiver por perto, o item fica no cache do celular e entra na próxima conexão.

### 5.5 Remoção de item

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant D as Dispositivo
  participant N as API
  U->>A: Remover faixa
  A->>A: Gera change_id único
  alt App com internet
    A->>N: DELETE /v1/devices/{id}/items/{item} com change_id
    N->>N: Marca removed_by_user (lápide) e versão +1
    N-->>A: 200
    opt BLE conectado
      A->>D: DELETE_ITEM com change_id
      D->>D: Apaga agora e registra change_id
      D-->>A: OK
    end
  else App sem internet e BLE conectado
    A->>D: DELETE_ITEM com change_id
    D->>D: Apaga e registra a mudança local
    D-->>A: OK
    A->>A: Guarda na fila de saída (outbox)
  end
  Note over A,N: Quando houver conexão, o app envia o change_id (da outbox e do relatório do dispositivo) e a nuvem aplica uma única vez
```

A remoção feita **no próprio dispositivo** (menu ou botão) segue o mesmo caminho: vira uma mudança local com `change_id`, que vai no próximo relatório assinado.

### 5.6 Reprodução e ciclo de feedback

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant F as Fone
  participant D as Dispositivo
  participant A as App
  participant N as API
  participant R as IA
  U->>F: Aperta play no fone
  F->>D: AVRCP PLAY
  D->>D: Lê do microSD, decodifica e codifica em SBC
  D->>F: Áudio via A2DP
  U->>D: Pula a faixa aos 10 s
  D->>D: Registra evento skip na posição 10 s
  U->>D: Pressão longa (curtir)
  D->>D: Registra evento like
  Note over D,A: Na próxima conexão com o celular
  D-->>A: Lote de eventos assinado
  A->>N: POST /v1/devices/{id}/events
  N-)R: Evento telemetry.batch_received
  R->>R: Atualiza estatísticas e perfil de gosto
  R->>N: Novo estado desejado para a próxima sincronização
```

### 5.7 Pedido em linguagem natural

*(v2)*

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant N as API - Assistente
  participant L as LLM
  participant R as Recomendação
  U->>A: "2 horas de música animada pra correr amanhã"
  A->>N: POST /v1/assistant/requests
  N->>L: Texto + esquema JSON da intenção
  L-->>N: atividade corrida, energia alta, BPM 150 a 180, 120 min
  N->>N: Valida contra o esquema e aplica limites
  N->>R: Busca no catálogo com filtros e similaridade
  R-->>N: 34 faixas, total 2 h 03 min
  N-->>A: Prévia com explicação e tempo estimado de transferência
  U->>A: Confirmar
  A->>N: POST /v1/assistant/requests/{id}/confirm
  N->>N: Cria playlist "Corrida" e estado desejado com origem manual
  Note over L,R: O LLM nunca escolhe faixas sozinho. Ele só traduz o pedido em filtros sobre o catálogo permitido
```

### 5.8 Transferência de arquivos próprios

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant D as Dispositivo
  U->>A: Escolhe arquivos no seletor do sistema
  A->>A: Lê as tags, calcula o hash e converte formatos não suportados
  A->>D: XFER_BEGIN do tipo local, com metadados, tamanho e hash
  D-->>A: OK e ponto de retomada
  loop Cada bloco
    A->>D: Dados do arquivo (L2CAP ou GATT)
    D-->>A: Confirmação periódica
  end
  D->>D: Confere hash e formato e indexa com origem local
  D-->>A: Item salvo
  Note over A,D: Os arquivos próprios não passam pela nuvem
```

## 6. Modelo de sincronização

### 6.1 Conceitos

| Conceito | Definição |
|---|---|
| **Estado desejado** | O que a nuvem quer que esteja no dispositivo: itens, origem, fixação, prioridade, playlists |
| **Estado real** | O que o dispositivo relatou ter, com hash e tamanho |
| **Manifesto** | A diferença (delta) entre o desejado e o real, mais playlists. É **assinado pela nuvem** e entregue pelo app |
| **Relatório** | O que o dispositivo aplicou, o que falhou, o inventário e as mudanças locais. É **assinado pelo dispositivo** e entregue pelo app |
| **Versão** | Número que cresce a cada mudança no estado desejado de um dispositivo |
| **Mudança local** | Ação feita no dispositivo ou via BLE (remover, fixar, curtir) com `change_id` único |
| **Lápide** | Registro de "o usuário removeu": impede a IA de adicionar o item de novo |
| **Cache do celular** | Arquivos pré-baixados esperando a próxima conexão com o dispositivo |
| **Orçamento de transferência** | Quantos MB cabem numa sincronização noturna (vazão medida × tempo típico de conexão) |

### 6.2 Reconciliação na nuvem

```mermaid
flowchart TD
  a["Recebe o relatório assinado, repassado pelo app"] --> v{"Assinatura do dispositivo<br/>e contador válidos?"}
  v -->|"não"| x["Rejeita e registra alerta"]
  v -->|"sim"| b["Aplica mudanças locais<br/>remoções, fixações, feedback"]
  b --> c{"Resumo do inventário confere<br/>com o estado real conhecido?"}
  c -->|"não"| d["Pede inventário completo"]
  c -->|"sim"| e["Lê o estado desejado"]
  d --> e
  e --> f["Remover = real menos desejado"]
  e --> g["Adicionar = desejado menos real"]
  f --> h{"Adições cabem no espaço livre<br/>e no orçamento de transferência?"}
  g --> h
  h -->|"sim"| i["Ordena por prioridade"]
  h -->|"não"| j["Corta os itens de menor prioridade<br/>nunca fixados nem manuais"]
  i --> k["Assina o manifesto para o dispositivo<br/>e gera URLs para o celular"]
  j --> k
  k --> l["Responde ao app com a versão nova"]
```

### 6.3 Aplicação no dispositivo

```mermaid
flowchart TD
  s["Manifesto recebido do celular"] --> sig{"Assinatura da nuvem válida<br/>e versão maior que a atual?"}
  sig -->|"não"| rej["Rejeita e informa o app"]
  sig -->|"sim"| r["Remove primeiro, para liberar espaço"]
  r --> n{"Há itens a receber?"}
  n -->|"não"| p["Atualiza playlists e grava a versão aplicada"]
  n -->|"sim"| e{"Carregando ou bateria acima de 30%?<br/>Sem reprodução ativa?"}
  e -->|"não"| pa["Pausa e continua na próxima conexão"]
  e -->|"sim"| dl["Recebe em /tmp, em blocos confirmados"]
  dl --> v{"SHA-256 e tamanho conferem?"}
  v -->|"não"| rt["Descarta e marca falha<br/>até 3 tentativas"]
  v -->|"sim"| mv["Renomeia de forma atômica para /media<br/>e grava no índice SQLite"]
  mv --> n
  rt --> n
  pa --> p
  p --> rep["Gera o relatório assinado para o app"]
```

### 6.4 Prioridade de preservação

Quando falta espaço, os itens são preservados nesta ordem (do mais protegido para o menos):

1. **Fixados** (nunca saem automaticamente)
2. **Manuais** (escolhidos pelo usuário)
3. **Arquivos próprios** (vindos do celular)
4. **Episódios de podcast não ouvidos**
5. **Itens da IA com pontuação alta**
6. **Itens da IA com pontuação baixa**, já ouvidos ou pulados

A mesma ordem vale para a **fila de transferência**: quando o orçamento da noite não comporta tudo, os itens manuais e os episódios novos vão primeiro.

### 6.5 Orçamento de transferência

- O app mede a **vazão real** de cada sessão (bytes ÷ tempo) e a envia no relatório.
- A nuvem estima o orçamento da próxima noite: `vazão mediana × tempo típico de conexão` (padrão: 60 min), limitado por `max_transfer_mb_per_sync` do dispositivo.
- A IA usa esse orçamento junto com o espaço livre ([09 §9](09-ia-e-recomendacao.md#9-seleção-sob-restrição-de-armazenamento-e-de-transferência)).
- A **primeira carga** usa várias noites: o app mostra o progresso ("biblioteca inicial: 35%").

## 7. Tratamento de falhas

| Situação | Comportamento esperado |
|---|---|
| Bluetooth cai durante a transferência | O arquivo parcial fica em `/tmp`; a transferência continua do último bloco confirmado na próxima conexão |
| Celular se afasta ou o sistema encerra o app (comum no iOS) | A transferência para; o app retoma quando reconectar. Se passar de 3 dias sem sincronizar, o app avisa o usuário |
| Celular sem internet | O app transfere o que já está no cache; relatórios e eventos esperam na fila |
| Cache do celular cheio | O app baixa na ordem de prioridade do manifesto e libera o que já foi transferido |
| URL assinada expirou | O app pede um manifesto novo (as URLs são renovadas a cada consulta) |
| Hash não confere | Descarta o arquivo, faz até 3 novas tentativas e relata a falha; a nuvem investiga a origem |
| Assinatura do manifesto inválida | O dispositivo rejeita e informa o app; a nuvem registra um alerta de segurança |
| microSD cheio | Remove antes de receber; se ainda faltar espaço, relata `insufficient_storage` e o app avisa |
| microSD removido ou corrompido | Toca o que estiver acessível, mostra o alerta e oferece reconstruir o índice varrendo os arquivos |
| Bateria baixa | Interrompe abaixo de 20% se não estiver carregando; retoma depois |
| Nuvem indisponível | Sem impacto na reprodução; o app usa o cache e tenta de novo com recuo exponencial e variação aleatória (*jitter*) |
| Token de fonte de gosto expirou | Worker marca a fonte como `error`; o app pede para reconectar |
| Fone desconecta | Pausa a reprodução e tenta reconectar por 60 s |
| Eventos de telemetria duplicados | Chave única (`device_id`, `device_seq`) descarta repetições |
| Firmware novo falha ao iniciar | Rollback automático para a partição anterior |

## 8. Visões relacionadas

- Hardware e firmware: [05 — Dispositivo](05-dispositivo.md)
- App: [06 — App mobile](06-app-mobile.md)
- Dados: [07 — Banco de dados](07-banco-de-dados.md)
- Serviços e implantação: [08 — Serviços de nuvem](08-servicos-de-nuvem.md)
- IA: [09 — IA e recomendação](09-ia-e-recomendacao.md)
- Contratos: [10 — Interfaces e protocolos](10-interfaces-e-protocolos.md)
