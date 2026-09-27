# 04 — Arquitetura do sistema

> **Status:** proposta para discussão · **Última revisão:** set/2026

## 1. Princípios arquiteturais

1. **Dispositivo autônomo (decisão da equipe):** o dispositivo baixa (Wi-Fi), guarda (microSD) e toca (Bluetooth para o fone) **sem o celular**, a qualquer distância dele. Nuvem e app servem para configurar, controlar e escolher o conteúdo, **nunca para tocar**.
2. **A nuvem decide, o dispositivo executa:** a nuvem calcula o **estado desejado** de cada dispositivo, o dispositivo relata o **estado real**, e a sincronização reconcilia os dois (modelo declarativo).
3. **Gosto separado de conteúdo:** fontes de gosto e provedores de áudio são plugáveis e independentes ([02 §3.4](02-analise-e-melhorias.md#34-de-onde-vem-o-áudio-provedores-de-conteúdo-plugáveis)).
4. **Canal certo para cada dado:** Bluetooth Clássico para o áudio do fone (**sempre**, decisão da equipe), Wi-Fi para o próprio dispositivo baixar os arquivos e BLE para o app controlar quando está perto.
5. **Simplicidade operacional:** monólito modular + workers na nuvem ([ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem)).
6. **Idempotência:** toda mensagem que cruza a rede pode ser repetida sem efeito duplicado (IDs de mudança, versões de manifesto, hash de arquivo).
7. **Privacidade e segurança por padrão:** o mínimo de dados em cada lugar (ex.: a senha do Wi-Fi fica só no dispositivo).

## 2. Visão de contexto (C4 — nível 1)

```mermaid
flowchart TB
  user(["Usuário"])
  spot["Spotify<br/>arquivo de dados, opcional"]
  idp["Provedor de identidade"]
  subgraph pish["Sistema PISH"]
    app["App mobile<br/>Android e iOS"]
    dev["Dispositivo PISH<br/>vestível"]
    cloud["Nuvem PISH<br/>API, IA e sincronização"]
  end
  fone["Fone Bluetooth"]
  subgraph ext["Serviços de terceiros usados pela nuvem"]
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
  app <-->|"BLE: controle e status"| dev
  app <-->|"HTTPS: API REST"| cloud
  dev <-->|"Wi-Fi HTTPS: sincronização"| cloud
  dev -->|"Bluetooth A2DP e AVRCP"| fone
  dev -->|"HTTPS: baixa episódios"| pod
  cloud --> ext
```

## 3. Visão de containers (C4 — nível 2)

```mermaid
flowchart LR
  subgraph movel["Celular"]
    app["App mobile<br/>Flutter + SQLite local"]
  end
  subgraph vest["Dispositivo PISH"]
    fw["Firmware<br/>ESP-IDF e FreeRTOS"]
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
  app <-->|"BLE GATT"| fw
  app -->|"HTTP local via Wi-Fi<br/>arquivos próprios"| fw
  fw -->|"HTTPS: sync, eventos, OTA"| api
  fw -->|"HTTPS: download com URL assinada"| cdn
```

| Container | Responsabilidade | Tecnologia sugerida | Detalhes |
|---|---|---|---|
| Firmware do dispositivo | Tocar, indexar, sincronizar, registrar eventos, falar BLE | ESP-IDF (C) sobre FreeRTOS; SQLite no microSD | [05](05-dispositivo.md) |
| App mobile | Onboarding, controle, biblioteca, busca, assistente | Flutter + flutter_blue_plus + Drift (SQLite) | [06](06-app-mobile.md) |
| API | Regras de negócio, autenticação, manifestos, catálogo, IA online | Python 3.12 + FastAPI | [08](08-servicos-de-nuvem.md) |
| Workers | Importações, ingestão de catálogo, transcodificação, embeddings, recomendação em lote, exportação LGPD | Python + fila de jobs; FFmpeg, Essentia, CLAP | [08](08-servicos-de-nuvem.md), [09](09-ia-e-recomendacao.md) |
| PostgreSQL + pgvector | Fonte da verdade, busca vetorial | PostgreSQL 16 gerenciado | [07](07-banco-de-dados.md) |
| Armazenamento de objetos + CDN | Arquivos de áudio transcodificados, firmware, exportações | Compatível com S3 (ex.: Cloudflare R2) | [08](08-servicos-de-nuvem.md) |

## 4. Canais de comunicação

Resumo: **o áudio que se ouve sai sempre por Bluetooth Clássico** para o fone; o **Wi-Fi** só traz arquivos para o cartão, sem o celular; o **BLE** só transporta comandos do app quando ele está perto.

| De → Para | Canal | Protocolo | Autenticação | Uso |
|---|---|---|---|---|
| App → Nuvem | Internet | HTTPS, REST/JSON | JWT do provedor de identidade | Conta, biblioteca, catálogo, IA |
| App ↔ Dispositivo | BLE | GATT + mensagens CBOR | Pareamento LE Secure Connections + sessão de app | Comandos, status, listagem, Wi-Fi, *claim* |
| App → Dispositivo | Wi-Fi local | HTTP (rede local) | Token de sessão de uso único (entregue via BLE) | Arquivos próprios do usuário |
| Dispositivo → Nuvem | Wi-Fi | HTTPS, REST/JSON | Credencial do dispositivo → token de acesso curto | Sincronização, eventos, OTA |
| Dispositivo → CDN | Wi-Fi | HTTPS + Range | URL assinada com expiração | Download de áudio e firmware |
| Dispositivo → Publicador de podcast | Wi-Fi | HTTP(S) | — (URL pública do feed) | Download de episódios |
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
  D-->>A: serial, nonce e assinatura com chave de fábrica
  A->>N: POST /v1/devices/claim
  N->>N: Verifica a assinatura com a chave pública registrada
  N-->>A: device_id e token de ativação
  A->>D: Token de ativação, fuso horário e hora atual
  A->>D: Credenciais de Wi-Fi (provisionamento seguro)
  D->>N: POST /v1/device/auth/activate via Wi-Fi
  N-->>D: Credencial permanente do dispositivo
  U->>A: Toca em "Parear fone"
  A->>D: BT_SCAN_HEADPHONES
  D-->>A: Lista de fones encontrados
  U->>A: Escolhe o fone
  A->>D: BT_PAIR_HEADPHONE
  D->>F: Pareamento Bluetooth Clássico (SSP)
  D-->>A: Fone pareado
  Note over A,N: Segue para o quiz e as fontes de gosto (5.2)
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

### 5.3 Sincronização automática

```mermaid
sequenceDiagram
  autonumber
  participant D as Dispositivo
  participant N as API de sincronização
  participant R as Recomendação (workers)
  participant C as CDN
  participant P as App (push)
  Note over R: Job diário, antes da janela típica de carga, recalcula o estado desejado
  R->>N: Atualiza estado desejado e incrementa a versão
  Note over D: Carregando, Wi-Fi conhecido, janela de sincronização
  D->>N: POST /v1/device/sync com versão aplicada, mudanças locais, espaço e bateria
  N->>N: Aplica mudanças locais (lápides, fixações, feedback)
  N->>N: Calcula o delta entre desejado e real
  N-->>D: Manifesto delta com adicionar, remover, playlists e URLs assinadas
  loop Cada item a remover
    D->>D: Apaga o arquivo e a entrada do índice
  end
  loop Cada item a adicionar, enquanto houver espaço e energia
    D->>C: GET URL assinada (Range para retomar)
    C-->>D: Bytes do arquivo
    D->>D: Confere SHA-256, move para a biblioteca e indexa
  end
  opt Usuário começou a ouvir
    D->>D: Pausa os downloads restantes
  end
  D->>N: POST /v1/device/sync/{sessão}/report com aplicados e falhas
  N-->>D: OK e próxima janela sugerida
  N-)P: Push "Sincronização concluída: +18 músicas, 2 episódios"
```

### 5.4 Download manual pelo app

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant N as API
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
    opt App conectado via BLE e dispositivo com Wi-Fi
      A->>D: SYNC_NOW
      D->>N: Sincronização (fluxo 5.3)
    end
  end
```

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
  Note over A,N: Quando houver conexão, app e dispositivo relatam o mesmo change_id e a nuvem aplica uma única vez
```

A remoção feita **no próprio dispositivo** (menu ou botão) segue o mesmo caminho: vira uma mudança local com `change_id`, relatada na próxima sincronização.

### 5.6 Reprodução e ciclo de feedback

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant F as Fone
  participant D as Dispositivo
  participant N as API
  participant R as IA (workers)
  U->>F: Aperta play no fone
  F->>D: AVRCP PLAY
  D->>D: Lê do microSD, decodifica e codifica em SBC
  D->>F: Áudio via A2DP
  U->>D: Pula a faixa aos 10 s
  D->>D: Registra evento skip na posição 10 s
  U->>D: Pressão longa (curtir)
  D->>D: Registra evento like
  Note over D,N: Na próxima sincronização
  D->>N: POST /v1/device/events com lote de eventos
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
  N-->>A: Prévia com explicação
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
  A->>A: Lê as tags e calcula o hash de cada arquivo
  A->>D: LOCAL_TRANSFER_BEGIN via BLE
  D->>D: Confirma Wi-Fi na mesma rede e abre o servidor HTTP local
  D-->>A: IP, porta e token de sessão válido por 10 min
  loop Cada arquivo
    A->>D: PUT /local/files/{hash} com o token
    D->>D: Confere hash e formato e indexa com origem local
    D-->>A: 201 criado
  end
  A->>D: LOCAL_TRANSFER_END
  D->>D: Fecha o servidor local
  Note over A,D: Formato não suportado retorna 415 e o app avisa o usuário
```

### 5.9 Controle à distância

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant A as App
  participant N as Nuvem
  participant D as Dispositivo
  participant F as Fone
  Note over D,F: Na corrida, o PISH toca sozinho e o celular ficou em casa
  D->>F: Áudio via Bluetooth, direto do microSD
  Note over U,N: Mais tarde, no trabalho, com o PISH carregando em casa
  U->>A: Remove uma música e pede um álbum novo
  A->>N: DELETE e POST em /v1/devices/{id}/items
  N->>N: Atualiza o estado desejado e a versão
  D->>N: Verificação periódica pelo Wi-Fi de casa (POST /v1/device/sync)
  N-->>D: Manifesto com a remoção e os itens novos
  D->>D: Apaga, baixa pelo Wi-Fi e indexa
  D->>N: Relatório da sincronização
  N-)A: Push "Pronto: alterações aplicadas no seu PISH"
```

- **Tocar nunca depende do celular:** o dispositivo toca o que está no cartão em qualquer lugar.
- **Pedidos feitos de longe** entram no estado desejado. Enquanto o dispositivo estiver carregando num Wi-Fi conhecido, ele consulta a nuvem periodicamente (ex.: a cada 15–30 min), então o pedido é aplicado em minutos. Fora do Wi-Fi, ele entra na próxima conexão.
- **Com o celular perto**, o app também pode aplicar a ação na hora pelo BLE (remover, fixar, tocar), como no fluxo 5.5.

## 6. Modelo de sincronização

### 6.1 Conceitos

| Conceito | Definição |
|---|---|
| **Estado desejado** | O que a nuvem quer que esteja no dispositivo: itens, origem, fixação, prioridade, playlists |
| **Estado real** | O que o dispositivo relatou que tem, com hash e tamanho |
| **Manifesto** | Resposta da sincronização: a diferença (delta) entre o desejado e o real, mais playlists e URLs assinadas |
| **Versão** | Número que cresce a cada mudança no estado desejado de um dispositivo |
| **Mudança local** | Ação feita no dispositivo ou via BLE (remover, fixar, curtir) com `change_id` único |
| **Lápide** | Registro de "o usuário removeu": impede a IA de adicionar o item de novo |

### 6.2 Reconciliação na nuvem

```mermaid
flowchart TD
  a["Recebe relatório do dispositivo"] --> b["Aplica mudanças locais<br/>remoções, fixações, feedback"]
  b --> c{"Resumo do inventário confere<br/>com o estado real conhecido?"}
  c -->|"não"| d["Pede inventário completo"]
  c -->|"sim"| e["Lê o estado desejado"]
  d --> e
  e --> f["Remover = real menos desejado"]
  e --> g["Adicionar = desejado menos real"]
  f --> h{"Adições cabem no espaço livre<br/>mais o espaço liberado?"}
  g --> h
  h -->|"sim"| i["Ordena por prioridade"]
  h -->|"não"| j["Corta os itens de menor prioridade<br/>nunca fixados nem manuais"]
  i --> k["Gera URLs assinadas"]
  j --> k
  k --> l["Responde manifesto delta com a versão nova"]
```

### 6.3 Aplicação no dispositivo

```mermaid
flowchart TD
  s["Manifesto recebido"] --> r["Remove primeiro, para liberar espaço"]
  r --> n{"Há itens a adicionar?"}
  n -->|"não"| p["Atualiza playlists e grava a versão aplicada"]
  n -->|"sim"| e{"Carregando ou bateria acima de 30%?<br/>Sem reprodução ativa?"}
  e -->|"não"| pa["Pausa e tenta na próxima janela"]
  e -->|"sim"| dl["Baixa para /tmp com Range"]
  dl --> v{"SHA-256 e tamanho conferem?"}
  v -->|"não"| rt["Descarta e marca falha<br/>até 3 tentativas"]
  v -->|"sim"| mv["Renomeia de forma atômica para /media<br/>e grava no índice SQLite"]
  mv --> n
  rt --> n
  pa --> p
  p --> rep["Envia relatório final"]
```

### 6.4 Prioridade de preservação

Quando falta espaço, os itens são preservados nesta ordem (do mais protegido para o menos):

1. **Fixados** (nunca saem automaticamente)
2. **Manuais** (escolhidos pelo usuário)
3. **Arquivos próprios** (vindos do celular)
4. **Episódios de podcast não ouvidos**
5. **Itens da IA com pontuação alta**
6. **Itens da IA com pontuação baixa**, já ouvidos ou pulados

## 7. Tratamento de falhas

| Situação | Comportamento esperado |
|---|---|
| Wi-Fi cai durante o download | Arquivo parcial fica em `/tmp`; retomada com HTTP Range na próxima janela |
| URL assinada expirou | O dispositivo pede um novo manifesto (as URLs são renovadas a cada sincronização) |
| Hash não confere | Descarta o arquivo, faz até 3 novas tentativas e relata a falha; a nuvem investiga a origem |
| microSD cheio | Remove antes de adicionar; se ainda faltar espaço, relata `insufficient_storage` e o app avisa |
| microSD removido ou corrompido | Toca o que estiver acessível, mostra o alerta e oferece reconstruir o índice varrendo os arquivos |
| Bateria baixa durante a sincronização | Interrompe abaixo de 20% se não estiver carregando; retoma depois |
| Nuvem indisponível | Sem impacto na reprodução; nova tentativa com recuo exponencial e variação aleatória (*jitter*) |
| Dispositivo longe de qualquer Wi-Fi por dias | Continua tocando o que já está no cartão; os pedidos feitos no app ficam na nuvem até a próxima conexão |
| Celular perdido, sem bateria ou desligado | Nenhum impacto na reprodução nem na sincronização, que o dispositivo faz sozinho pelo Wi-Fi |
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
