# 04 — Arquitetura do sistema

> **Status:** proposta para discussão · **Última revisão:** set/2026

## 1. Princípios arquiteturais

1. **Dispositivo autônomo para tocar (decisão da equipe):** o dispositivo guarda (microSD) e toca (Bluetooth para o fone) **sem o celular**, a qualquer distância dele. Nuvem e app servem para escolher o conteúdo, abastecer e controlar, **nunca para tocar**.
2. **Abastecimento pelo modo de download (decisão da equipe):** o dispositivo abre uma porta na rede Wi-Fi e o app, **na mesma rede**, envia os arquivos por requisições HTTP. O dispositivo **não acessa a internet** ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)).
3. **A nuvem decide, o app entrega, o dispositivo guarda:** a nuvem calcula o **estado desejado** de cada dispositivo; o app lê o **estado real** no dispositivo, leva-o à nuvem e aplica o manifesto delta (modelo declarativo).
4. **Gosto separado de conteúdo:** fontes de gosto e provedores de áudio são plugáveis e independentes ([02 §3.4](02-analise-e-melhorias.md#34-de-onde-vem-o-áudio-provedores-de-conteúdo-plugáveis)).
5. **Canal certo para cada dado:** Bluetooth Clássico para o áudio do fone (**sempre**, decisão da equipe), Wi-Fi local para o app enviar os arquivos no modo de download e BLE para o app controlar quando está perto.
6. **Simplicidade operacional:** monólito modular + workers na nuvem ([ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem)); firmware sem cliente de nuvem.
7. **Idempotência e retomada:** toda mensagem que cruza a rede pode ser repetida sem efeito duplicado (IDs de mudança, versões de manifesto, hash de arquivo), e todo envio pode continuar de onde parou.
8. **Privacidade e segurança por padrão:** o mínimo de dados em cada lugar (ex.: a senha do Wi-Fi fica só no dispositivo) e a porta local aberta só no modo de download, com sessão autenticada ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)).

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
    mb["MusicBrainz<br/>e AcoustID"]
    llm["Provedor<br/>de LLM"]
    push["FCM e APNs<br/>push"]
  end
  pod["Publicadores de podcast<br/>RSS"]
  user -->|"usa"| app
  user -->|"ouve e controla"| dev
  spot -.->|"arquivo baixado pelo usuário"| app
  app -->|"login"| idp
  app <-->|"HTTPS: API REST, manifesto e relatórios"| cloud
  app -->|"HTTPS: baixa episódios"| pod
  app -->|"Wi-Fi local: modo de download"| dev
  app <-->|"BLE: controle e status"| dev
  dev -->|"Bluetooth A2DP e AVRCP"| fone
  cloud --> ext
```

## 3. Visão de containers (C4 — nível 2)

```mermaid
flowchart LR
  subgraph movel["Celular"]
    app["App mobile<br/>Flutter + SQLite local"]
    cache[("Cache de mídia<br/>próxima remessa")]
    app --- cache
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
  subgraph vest["Dispositivo PISH"]
    fw["Firmware<br/>ESP-IDF e FreeRTOS"]
    sd[("microSD<br/>áudio + índice SQLite")]
    fw --- sd
  end
  app -->|"REST HTTPS + JWT<br/>manifesto, relatórios, eventos"| api
  app -->|"HTTPS: download com URL assinada"| cdn
  app -->|"BLE GATT: comandos e status"| fw
  app -->|"HTTP local no modo de download<br/>arquivos, remoções, eventos, firmware"| fw
```

| Container | Responsabilidade | Tecnologia sugerida | Detalhes |
|---|---|---|---|
| Firmware do dispositivo | Tocar, indexar, registrar eventos, falar BLE e, no modo de download, servir a API local que recebe os arquivos | ESP-IDF (C) sobre FreeRTOS; SQLite no microSD | [05](05-dispositivo.md) |
| App mobile | Onboarding, controle, biblioteca, busca, assistente e **motor de transferência**: baixa da nuvem para o cache e envia ao dispositivo | Flutter + flutter_blue_plus + Drift (SQLite) | [06](06-app-mobile.md) |
| API | Regras de negócio, autenticação, manifestos, catálogo, IA online | Python 3.12 + FastAPI | [08](08-servicos-de-nuvem.md) |
| Workers | Importações, ingestão de catálogo, transcodificação, embeddings, recomendação em lote, exportação LGPD | Python + fila de jobs; FFmpeg, Essentia, CLAP | [08](08-servicos-de-nuvem.md), [09](09-ia-e-recomendacao.md) |
| PostgreSQL + pgvector | Fonte da verdade, busca vetorial | PostgreSQL 16 gerenciado | [07](07-banco-de-dados.md) |
| Armazenamento de objetos + CDN | Arquivos de áudio transcodificados, firmware, exportações | Compatível com S3 (ex.: Cloudflare R2) | [08](08-servicos-de-nuvem.md) |

## 4. Canais de comunicação

Resumo: **o áudio que se ouve sai sempre por Bluetooth Clássico** para o fone; o **Wi-Fi** só é ligado no modo de download, para o dispositivo receber os arquivos do app pela rede local; o **BLE** transporta comandos do app quando ele está perto e dá a partida no modo de download. **O dispositivo não fala com a internet.**

| De → Para | Canal | Protocolo | Autenticação | Uso |
|---|---|---|---|---|
| App → Nuvem | Internet | HTTPS, REST/JSON | JWT do provedor de identidade | Conta, biblioteca, catálogo, IA; manifesto, relatórios e eventos **em nome do dispositivo** |
| App → CDN | Internet | HTTPS + Range | URL assinada com expiração | Áudio e firmware para o cache do celular |
| App → Publicador de podcast | Internet | HTTP(S) | — (URL pública do feed) | Episódios para o cache do celular |
| App ↔ Dispositivo | BLE | GATT + mensagens CBOR | Pareamento LE Secure Connections | Comandos, status, listagem, Wi-Fi, *claim*, início do modo de download |
| App → Dispositivo | Wi-Fi local (mesma rede) | HTTP no protótipo; HTTPS com certificado fixado a partir do piloto | Sessão por desafio-resposta com a chave de pareamento | **Modo de download:** arquivos, remoções, playlists, eventos, firmware |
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
  N-->>A: device_id
  A->>D: CLAIM_COMPLETE com device_id, fuso horário e hora atual
  A->>D: LAN_PAIR
  D-->>A: Chave de pareamento e impressão digital do certificado
  A->>A: Guarda a chave no Keychain ou Keystore
  A->>D: Credenciais de Wi-Fi (provisionamento seguro)
  D-->>A: Rede testada e IP obtido
  U->>A: Toca em "Parear fone"
  A->>D: BT_SCAN_HEADPHONES
  D-->>A: Lista de fones encontrados
  U->>A: Escolhe o fone
  A->>D: BT_PAIR_HEADPHONE
  D->>F: Pareamento Bluetooth Clássico (SSP)
  D-->>A: Fone pareado
  Note over A,N: Segue para o quiz e as fontes de gosto (5.2) e para a primeira remessa (5.3)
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

### 5.3 Sincronização no modo de download

```mermaid
sequenceDiagram
  autonumber
  participant A as App
  participant N as Nuvem
  participant C as CDN
  participant D as Dispositivo
  Note over N: Job diário recalcula o estado desejado (próxima remessa)
  opt Pré-carregamento, com o celular no Wi-Fi
    A->>N: GET /v1/devices/{id}/next-batch
    N-->>A: Itens previstos com URLs assinadas
    A->>C: Baixa os arquivos para o cache do celular
  end
  Note over A,D: Mesma rede Wi-Fi. Início pelo app (BLE), pelo botão ou sozinho quando carrega
  A->>D: DOWNLOAD_MODE_START via BLE
  D->>D: Liga o Wi-Fi, abre a porta e anuncia _pish._tcp
  D-->>A: IP e porta (ou o app descobre por mDNS)
  A->>D: POST /api/v1/session (desafio-resposta)
  D-->>A: Token de sessão e prova do dispositivo
  A->>D: GET /api/v1/events e GET /api/v1/state
  A->>N: POST /v1/devices/{id}/sync com o estado real e as mudanças locais
  N-->>A: Manifesto delta: remover, adicionar, playlists, firmware
  loop Cada item a remover
    A->>D: DELETE /api/v1/items/{id}
  end
  loop Cada item a adicionar, enquanto houver espaço, energia e tempo
    opt Arquivo fora do cache
      A->>C: GET com URL assinada
    end
    A->>D: POST /api/v1/uploads e PATCH em blocos
    A->>D: POST /api/v1/uploads/{id}/complete
    D->>D: Confere SHA-256, move para a biblioteca e indexa
  end
  A->>D: PUT playlists e POST /api/v1/sync/commit
  A->>N: Relatório da sessão e eventos de uso
  A->>D: DELETE /api/v1/session com fim do modo
  D->>D: Fecha a porta e desliga o Wi-Fi
  A->>A: Notificação "+18 músicas e 2 episódios no seu PISH"
```

- **Quem começa:** o usuário, pelo app ("Enviar agora") ou pelo botão do dispositivo; ou o próprio dispositivo, se o **modo automático** estiver ativo e ele estiver carregando numa rede conhecida dentro da janela configurada.
- **O que acontece no celular:** no Android, o envio continua em segundo plano como serviço em primeiro plano (com notificação); no iOS, ele acontece com o app aberto ([06 §7](06-app-mobile.md#7-modo-de-download-no-app)).
- **Sem internet no celular:** a sessão acontece do mesmo jeito com o que já está no cache e com as ações pendentes; relatório e eventos vão para a nuvem depois ([10 §4.5](10-interfaces-e-protocolos.md#45-regras-do-protocolo)).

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
    A->>A: Pré-carrega o arquivo no cache
    alt Celular na mesma rede do dispositivo
      A->>D: Modo de download e envio na hora (fluxo 5.3)
    else Dispositivo longe
      A->>U: "Vai para o PISH no próximo modo de download"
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
    opt Dispositivo perto (BLE) ou modo de download ativo
      A->>D: DELETE_ITEM via BLE ou DELETE /api/v1/items/{item}
      D->>D: Apaga agora e registra change_id
      D-->>A: OK
    end
  else App sem internet e dispositivo perto
    A->>D: DELETE_ITEM com change_id
    D->>D: Apaga e registra a mudança local
    D-->>A: OK
    A->>A: Guarda na fila de saída (outbox)
  end
  Note over A,N: Na próxima conexão, app e dispositivo relatam o mesmo change_id e a nuvem aplica uma única vez
```

A remoção feita **no próprio dispositivo** (menu ou botão) segue o mesmo caminho: vira uma mudança local com `change_id`, que o app lê no próximo modo de download e leva à nuvem.

### 5.6 Reprodução e ciclo de feedback

```mermaid
sequenceDiagram
  autonumber
  actor U as Usuário
  participant F as Fone
  participant D as Dispositivo
  participant A as App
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
  Note over D,A: No próximo modo de download
  A->>D: GET /api/v1/events
  D-->>A: Lote de eventos
  A->>D: POST /api/v1/events/ack
  A->>N: POST /v1/devices/{id}/events
  N-)R: Evento telemetry.batch_received
  R->>R: Atualiza estatísticas e perfil de gosto
  R->>N: Novo estado desejado para a próxima remessa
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
  A->>A: Lê as tags e calcula o SHA-256 de cada arquivo
  A->>D: DOWNLOAD_MODE_START via BLE, se o modo ainda não estiver ativo
  D-->>A: IP e porta
  A->>D: POST /api/v1/session (desafio-resposta)
  loop Cada arquivo
    A->>D: POST /api/v1/uploads com origem local e SHA-256
    A->>D: PATCH em blocos
    A->>D: POST /api/v1/uploads/{id}/complete
    D->>D: Confere hash e formato e indexa com origem local
    D-->>A: 201 criado
  end
  A->>D: Encerra a sessão
  Note over A,D: Formato não suportado retorna 415 e o app avisa o usuário. Não precisa de internet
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
  Note over U,N: Mais tarde, no trabalho, longe do PISH
  U->>A: Remove uma música e pede um álbum novo
  A->>N: DELETE e POST em /v1/devices/{id}/items
  N->>N: Atualiza o estado desejado e a versão
  opt Celular no Wi-Fi
    A->>N: GET next-batch
    A->>A: Pré-carrega o álbum no cache
  end
  Note over A,D: À noite, PISH carregando e celular na mesma rede de casa
  A->>D: Modo de download (fluxo 5.3): remove a música e envia o álbum
  A->>N: Relatório da sessão
  A->>U: Notificação "Pronto: alterações aplicadas no seu PISH"
```

- **Tocar nunca depende do celular:** o dispositivo toca o que está no cartão em qualquer lugar.
- **Pedidos feitos de longe** entram no estado desejado e ficam na fila até o próximo modo de download. O app já pré-carrega os arquivos, então o envio é rápido quando os dois se encontram na mesma rede.
- **Com o celular perto**, o app aplica a ação na hora: pelo BLE (remover, fixar, tocar) ou pela API local, se o modo de download estiver ativo.

## 6. Modelo de sincronização

### 6.1 Conceitos

| Conceito | Definição |
|---|---|
| **Estado desejado** | O que a nuvem quer que esteja no dispositivo: itens, origem, fixação, prioridade, playlists |
| **Estado real** | O que o dispositivo tem, com hash e tamanho. O app o lê pela API local e o relata à nuvem |
| **Manifesto** | Resposta da sincronização: a diferença (delta) entre o desejado e o real, mais playlists e URLs assinadas para o app baixar |
| **Remessa** | O conjunto de itens enviados numa sessão do modo de download, limitado pelo espaço e pelo tempo de envio |
| **Versão** | Número que cresce a cada mudança no estado desejado de um dispositivo |
| **Mudança local** | Ação feita no dispositivo, via BLE ou via API local (remover, fixar, curtir) com `change_id` único |
| **Lápide** | Registro de "o usuário removeu": impede a IA de adicionar o item de novo |

### 6.2 Reconciliação na nuvem

```mermaid
flowchart TD
  a["Recebe o estado real do dispositivo<br/>trazido pelo app"] --> b["Aplica mudanças locais<br/>remoções, fixações, feedback"]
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
  i --> k["Gera URLs assinadas para o app"]
  j --> k
  k --> l["Responde manifesto delta com a versão nova"]
```

### 6.3 Aplicação no modo de download

```mermaid
flowchart TD
  s["Manifesto recebido pelo app"] --> r["Remove primeiro, para liberar espaço"]
  r --> n{"Há itens a enviar?"}
  n -->|"não"| p["Envia as playlists e grava a versão aplicada"]
  n -->|"sim"| e{"Dispositivo carregando ou acima de 30%?<br/>Sem reprodução ativa? Sessão aberta?"}
  e -->|"não"| pa["Para e deixa o resto para a próxima sessão"]
  e -->|"sim"| c{"Arquivo já está no cache do celular?"}
  c -->|"não"| dl["App baixa da CDN ou do publicador"]
  c -->|"sim"| up["Envia em blocos para tmp/ no cartão"]
  dl --> up
  up --> v{"Dispositivo confere SHA-256 e tamanho?"}
  v -->|"não"| rt["Descarta e baixa de novo<br/>até 3 tentativas"]
  v -->|"sim"| mv["Renomeia de forma atômica para /media<br/>e grava no índice SQLite"]
  mv --> n
  rt --> n
  pa --> p
  p --> rep["App envia o relatório à nuvem"]
```

### 6.4 Prioridade de preservação

Quando falta espaço, os itens são preservados nesta ordem (do mais protegido para o menos):

1. **Fixados** (nunca saem automaticamente)
2. **Manuais** (escolhidos pelo usuário)
3. **Arquivos próprios** (vindos do celular)
4. **Episódios de podcast não ouvidos**
5. **Itens da IA com pontuação alta**
6. **Itens da IA com pontuação baixa**, já ouvidos ou pulados

A mesma ordem define **o que é enviado primeiro** quando a remessa não cabe no tempo da sessão.

## 7. Tratamento de falhas

| Situação | Comportamento esperado |
|---|---|
| Wi-Fi cai ou o celular sai da rede durante o envio | O arquivo parcial fica em `tmp/`, com o *offset* salvo; na próxima sessão, o envio continua de onde parou |
| App fechado ou suspenso no meio (comum no iOS) | A sessão expira; o dispositivo encerra o modo após o tempo de inatividade; nada parcial entra na biblioteca |
| Rede bloqueia a conversa entre aparelhos (isolamento de clientes, rede de convidados) | O app vê o PISH pelo BLE, mas não alcança o IP: explica o problema e oferece o hotspot do celular ou a rede do PISH (v2) |
| Permissão de rede local negada no celular | O app mostra onde reativar (Ajustes do iOS; permissão "Dispositivos por perto" no Android 17+) |
| URL assinada expirou | O app pede o manifesto de novo |
| Hash não confere | O dispositivo recusa (`422`); o app apaga a cópia do cache, baixa de novo (até 3 tentativas) e relata a falha |
| microSD cheio | Remove antes de adicionar; se ainda faltar espaço, o dispositivo responde `507` e o app avisa |
| microSD removido ou corrompido | Toca o que estiver acessível, mostra o alerta e oferece reconstruir o índice varrendo os arquivos |
| Bateria baixa durante o modo de download | Abaixo de 30%, fora da carga, recusa envios novos e encerra o modo; retoma depois |
| Nuvem indisponível ou celular sem internet | Sem impacto na reprodução. O app envia o que já tem no cache, aplica a outbox e guarda relatório e eventos para depois |
| Dispositivo longe do celular por dias | Continua tocando o que está no cartão; os pedidos feitos no app ficam na fila até o próximo modo de download |
| Celular perdido, sem bateria ou desligado | Nenhum impacto na reprodução. Para voltar a abastecer, basta parear outro celular (BLE com confirmação física) e entrar na conta: o estado desejado está na nuvem |
| Token de fonte de gosto expirou | Worker marca a fonte como `error`; o app pede para reconectar |
| Fone desconecta | Pausa a reprodução e tenta reconectar por 60 s |
| Eventos de telemetria duplicados | Chave única (`device_id`, `device_seq`) descarta repetições |
| Firmware novo falha ao iniciar | Rollback automático para a partição anterior; o app relata na sessão seguinte |

## 8. Visões relacionadas

- Hardware e firmware: [05 — Dispositivo](05-dispositivo.md)
- App: [06 — App mobile](06-app-mobile.md)
- Dados: [07 — Banco de dados](07-banco-de-dados.md)
- Serviços e implantação: [08 — Serviços de nuvem](08-servicos-de-nuvem.md)
- IA: [09 — IA e recomendação](09-ia-e-recomendacao.md)
- Contratos: [10 — Interfaces e protocolos](10-interfaces-e-protocolos.md)
