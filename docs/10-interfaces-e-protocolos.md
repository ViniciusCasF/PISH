# 10 — Interfaces e protocolos

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Contratos entre app, dispositivo e nuvem. **O dispositivo só fala Bluetooth**: tudo entre ele e a nuvem passa pelo app, em mensagens assinadas ponta a ponta. Os exemplos usam o domínio reservado `pish.example` e IDs encurtados com "…".

## 1. Convenções da API REST

| Tema | Convenção |
|---|---|
| Base | `https://api.pish.example/v1` |
| Quem chama | **Somente o app.** O que é do dispositivo (relatórios, inventário, eventos) vai dentro do JSON como *blob* assinado pelo dispositivo |
| Formato | JSON UTF-8, campos em `snake_case`, datas ISO 8601 em UTC |
| Autenticação | `Authorization: Bearer <JWT do provedor de identidade>` |
| Blobs do dispositivo e da nuvem | CBOR em envelope **COSE_Sign1** (RFC 9052) com ECDSA P-256 (ES256), codificado em base64 dentro do JSON |
| Idempotência | Ações sobre itens levam `change_id` (UUID) no corpo; criações aceitam o cabeçalho `Idempotency-Key` |
| Paginação | Por cursor: `?limit=50&cursor=…` → `next_cursor` |
| Erros | `application/problem+json` (RFC 9457) com um `code` estável ([§8](#8-códigos-de-erro)) |
| Versionamento | `/v1` no caminho; mudanças aditivas não quebram clientes; mudanças incompatíveis vão para `/v2` |
| Limites de taxa | `429 Too Many Requests` + `Retry-After` |
| Cache | `ETag` / `If-None-Match` em recursos grandes (catálogo, perfil) |

## 2. API do app

| Método | Caminho | Descrição | Requisito |
|---|---|---|---|
| `GET` / `PATCH` | `/v1/me` | Perfil do usuário | RF-01 |
| `GET` / `PUT` | `/v1/me/consents` | Consentimentos por finalidade | RF-02, RF-82 |
| `POST` | `/v1/me/exports` | Pedir a exportação dos dados | RF-80 |
| `DELETE` | `/v1/me` | Pedir a exclusão da conta | RF-81 |
| `POST` | `/v1/push-tokens` | Registrar o token de push | RF-90 |
| `POST` | `/v1/taste/quiz` | Enviar as respostas do quiz | RF-03 |
| `POST` | `/v1/taste/imports` | Criar importação (devolve URL de upload do arquivo de dados) | RF-04 |
| `POST` | `/v1/taste/sources/{provider}/connect` | Iniciar a conexão com Last.fm, ListenBrainz ou Spotify (protótipo) | RF-05, RF-06 |
| `DELETE` | `/v1/taste/sources/{provider}` | Desconectar a fonte e apagar os sinais dela | RF-81 |
| `GET` / `PUT` | `/v1/taste/profile`, `/v1/taste/preferences` | Ver o perfil; nível de descoberta, filtro de explícito | RF-35 |
| `POST` | `/v1/devices/claim` | Vincular um dispositivo (prova de posse) | RF-11 |
| `GET` / `PATCH` / `DELETE` | `/v1/devices/{id}` | Detalhes, configurações, desvincular | RF-14 |
| `GET` | `/v1/devices/{id}/items` | Itens (filtros: `state`, `origin`, `playlist`) | RF-30 |
| `POST` | `/v1/devices/{id}/items` | Adicionar item manualmente | RF-32 |
| `PATCH` | `/v1/devices/{id}/items/{item_id}` | Fixar ou desafixar | RF-34 |
| `DELETE` | `/v1/devices/{id}/items/{item_id}` | Remover (gera lápide; `?block=true` também bloqueia) | RF-33, RF-36 |
| `GET` | `/v1/devices/{id}/storage` | Uso por origem, cota da IA, espaço livre | RF-31 |
| `POST` | `/v1/devices/{id}/sync` | **Em nome do dispositivo:** envia o último relatório assinado e recebe o manifesto assinado + downloads | RF-40, RF-41, RF-45 |
| `POST` | `/v1/devices/{id}/sync/{session_id}/report` | Entrega o relatório assinado ao fim da sessão | RF-42 |
| `POST` | `/v1/devices/{id}/inventory` | Entrega o inventário completo assinado (quando pedido) | RF-41 |
| `POST` | `/v1/devices/{id}/events` | Entrega lotes de eventos assinados | RF-24 |
| `GET` | `/v1/devices/{id}/firmware/latest` | Versão nova, URL, tamanho, hash e assinatura da imagem | RF-70 |
| `GET` | `/v1/devices/{id}/sync-sessions` | Histórico de sincronizações | RF-40 |
| `GET` | `/v1/recommendations/preview?device_id=` | O que entra e o que sai na próxima sincronização | RF-53 |
| `POST` | `/v1/feedback` | Curtir, não gostei, bloquear | RF-36 |
| `GET` | `/v1/catalog/search?q=` | Busca (música, artistas) | RF-32 |
| `GET` | `/v1/catalog/items/{id}` | Detalhes, licença e atribuição | RF-39 |
| `GET` / `POST` / `DELETE` | `/v1/podcasts/search`, `/v1/podcasts/subscriptions` | Busca e assinaturas de podcasts | RF-60 |
| `GET` / `POST` / `PATCH` / `DELETE` | `/v1/playlists[/{id}[/items]]` | Playlists do usuário | RF-38 |
| `POST` | `/v1/assistant/requests` e `/{id}/confirm` | Assistente (v2) | RF-55 |

**Exemplo: adicionar um item manualmente**

```http
POST /v1/devices/0192f6e1-…/items
Authorization: Bearer eyJ…
Content-Type: application/json

{
  "change_id": "0192f7a2-6c1e-7b3a-9f10-2d5e8c4b1a77",
  "media_item_id": "0192f79b-1d2c-7a8e-b3f4-5a6b7c8d9e0f",
  "pinned": false
}
```

Resposta `202 Accepted`:

```json
{
  "state": "pending",
  "desired_version": 42,
  "estimated_bytes": 2881000,
  "estimated_transfer_s": 48,
  "free_bytes_after": 1203456000
}
```

Resposta `409 Conflict` (sem espaço):

```json
{
  "type": "https://api.pish.example/errors/insufficient-storage",
  "title": "Sem espaço no dispositivo",
  "status": 409,
  "code": "insufficient_storage",
  "detail": "Faltam 120 MB fora da cota da IA.",
  "missing_bytes": 125829120,
  "suggestions": [
    { "media_item_id": "0192f6aa-…", "reason": "não tocado há 30 dias" }
  ]
}
```

## 3. Protocolo BLE (app ↔ dispositivo)

### 3.1 Anúncio

- Nome: `PISH-XXXX` (4 últimos caracteres do serial).
- UUID do serviço PISH no pacote de anúncio.
- *Manufacturer data*: versão do protocolo + se o dispositivo já tem dono (para o app mostrar "novo dispositivo").

### 3.2 Serviços, características e canais

| Serviço | UUID | Características |
|---|---|---|
| Device Information (padrão) | `0x180A` | Fabricante, modelo, serial, versão de firmware |
| Battery (padrão) | `0x180F` | Nível de bateria (leitura + notificação) |
| **PISH** | `b2e20001-ecb6-44da-9abd-d03dc86add1c` | Ver abaixo |

| Característica / canal | UUID ou identificador | Propriedades | Uso |
|---|---|---|---|
| `Command` | `b2e20002-…` | Escrita com resposta, **link criptografado** | App → dispositivo: comandos |
| `Response/Event` | `b2e20003-…` | Notificação, **link criptografado** | Respostas (pelo `seq`), eventos e confirmações de transferência |
| `Bulk` | `b2e20004-…` | Notificação, **link criptografado** | Dispositivo → app: listagens, relatórios e lotes de eventos |
| `Info` | `b2e20005-…` | Leitura, aberta | Versão do protocolo, capacidades, estado do *claim*, **PSM do canal L2CAP** e bloco máximo |
| `Data` | `b2e20006-…` | Escrita sem resposta, **link criptografado** | App → dispositivo: blocos de dados quando não houver L2CAP |
| **Canal L2CAP CoC** | PSM dinâmico (lido em `Info`) | Canal orientado a conexão, **link criptografado** | App → dispositivo: blocos de dados (**caminho preferido**, sem o custo do GATT) |
| SPP (opcional, só Android) | RFCOMM | Bluetooth Clássico | Via rápida de dados, se o chip tiver Clássico e o app estiver no Android |

### 3.3 Quadros

**Mensagens de controle** (característica `Command`, `Response/Event` e `Bulk`):

| Campo | Tamanho | Descrição |
|---|---|---|
| `version` | 1 byte | Versão do protocolo (1) |
| `type` | 1 byte | `0x01` comando · `0x02` resposta · `0x03` evento · `0x04` fragmento |
| `seq` | 2 bytes | Número de sequência (a resposta repete o `seq` do comando) |
| `flags` | 1 byte | bit 0 = há mais fragmentos |
| `length` | 2 bytes | Tamanho do payload |
| `payload` | N bytes | Mapa **CBOR** (compacto e fácil de gerar em microcontroladores) |

**Blocos de dados** (canal L2CAP, característica `Data` ou SPP):

| Campo | Tamanho | Descrição |
|---|---|---|
| `transfer_id` | 2 bytes | Identifica a transferência aberta por `XFER_BEGIN` |
| `offset` | 4 bytes | Posição do bloco no arquivo |
| `payload` | N bytes | Até o bloco máximo negociado (ex.: 4 KB no L2CAP; MTU − 9 bytes no GATT) |

### 3.4 Comandos

| Opcode | Comando | Payload | Resposta |
|---|---|---|---|
| `0x01` | `GET_STATUS` | — | Bateria, carga, reprodução, armazenamento, versão aplicada, estado da transferência |
| `0x02` | `PLAYBACK` | `action` (play, pause, next, prev, volume), `value` | `ok` |
| `0x03` | `PLAY_ITEM` | `item_id` | `ok` / `not_found` |
| `0x10` | `LIST_ITEMS` | `cursor`, `limit`, `filter` | Páginas pela característica `Bulk` |
| `0x11` | `DELETE_ITEM` | `item_id`, `change_id` | `ok` / `not_found` |
| `0x12` | `SET_PIN` | `item_id`, `pinned`, `change_id` | `ok` |
| `0x13` | `FEEDBACK` | `item_id`, `kind` (like, dislike), `change_id` | `ok` |
| `0x20` | `SET_LINK_MODE` | `mode` (transfer, economy) | `ok`; o dispositivo pede os parâmetros de conexão do modo |
| `0x21` | `XFER_BEGIN` | `transfer_id`, `kind` (manifest, media, local, firmware), `item_id`, `size`, `sha256`, metadados (se `local`) | `ok` + `resume_offset` + `chunk_max` / `storage_full` / `not_in_manifest` |
| `0x22` | `XFER_END` | `transfer_id` | `ok` / `hash_mismatch`. Para `manifest`: `bad_signature` ou lista de itens ainda necessários |
| `0x23` | `XFER_ABORT` | `transfer_id` | `ok` |
| `0x24` | `XFER_STATUS` | `item_id` | `bytes_received` (para retomar) |
| `0x25` | `GET_REPORT` | — | Relatório assinado pela característica `Bulk` |
| `0x26` | `GET_EVENTS` | `after_seq`, `max` | Lote de eventos assinado pela característica `Bulk` |
| `0x27` | `EVENTS_ACK` | `max_seq` | `ok`; o dispositivo apaga os eventos já entregues |
| `0x30` | `BT_SCAN_HEADPHONES` | `duration_s` | `ok` + eventos `HEADPHONE_FOUND` |
| `0x31` | `BT_PAIR_HEADPHONE` | `address` | `ok` / `failed` |
| `0x32` | `BT_FORGET_HEADPHONE` | `address` | `ok` |
| `0x40` | `SET_TIME` | `epoch_ms`, `tz` | `ok` |
| `0x41` | `SET_SETTINGS` | Mapa de configurações locais | `ok` |
| `0x60` | `CLAIM_GET_NONCE` | — | `serial`, `nonce`, `signature` |
| `0x61` | `CLAIM_COMPLETE` | Vínculo assinado pela nuvem (`device_id`, dono, data) | `ok` / `bad_signature` |
| `0x70` | `FIND_DEVICE` | `seconds` | Vibra ou apita |
| `0x71` | `OTA_APPLY` | `transfer_id` da imagem já recebida e verificada | `ok` e reinicia |
| `0x7F` | `FACTORY_RESET` | — | Exige confirmação **física** no dispositivo |

| Evento | Código | Payload |
|---|---|---|
| `STATUS_CHANGED` | `0x81` | Campos alterados |
| `NOW_PLAYING` | `0x82` | `item_id`, posição, estado |
| `STORAGE_CHANGED` | `0x84` | `free_bytes` |
| `HEADPHONE_FOUND` | `0x85` | `name`, `address`, `rssi` |
| `BATTERY_LOW` | `0x86` | `pct` |
| `ITEM_REMOVED` | `0x87` | `item_id`, `change_id` |
| `SYNC_REQUESTED` | `0x88` | — (usuário apertou "sincronizar agora" no dispositivo) |
| `XFER_ACK` | `0x89` | `transfer_id`, `offset` confirmado (gravado no cartão) |
| `XFER_PAUSED` | `0x8A` | `transfer_id`, motivo (`playing`, `low_battery`) |

**Códigos de status:** `ok`, `invalid`, `not_found`, `busy`, `unauthorized`, `low_battery`, `storage_full`, `unsupported`, `bad_signature`, `hash_mismatch`, `not_in_manifest`, `transfer_unknown`.

### 3.5 Transferência em blocos

```mermaid
sequenceDiagram
  autonumber
  participant A as App
  participant D as Dispositivo
  A->>D: SET_LINK_MODE transfer (2M PHY, intervalo curto)
  A->>D: XFER_BEGIN tipo media, item, tamanho e SHA-256
  D-->>A: OK, retomar do byte 0, bloco máximo de 4 KB
  loop Até o fim do arquivo
    A->>D: Blocos de dados pelo canal L2CAP (ou característica Data)
    D-->>A: XFER_ACK a cada 32 KB gravados no cartão
  end
  A->>D: XFER_END
  D->>D: Confere o SHA-256 e renomeia de forma atômica
  D-->>A: OK
  A->>D: SET_LINK_MODE economy ao terminar a fila
  Note over A,D: Se a conexão cair, o app chama XFER_STATUS e continua do último XFER_ACK
```

- **Janela:** o app mantém até 64 KB "em voo" além do último `XFER_ACK`. O dispositivo só confirma o que já gravou no cartão.
- **Ordem da sessão:** 1) `XFER_BEGIN` do tipo `manifest` com o manifesto assinado; 2) o dispositivo confere a assinatura, aplica as remoções e responde com os itens que ainda precisa; 3) os arquivos, na ordem de prioridade; 4) `GET_REPORT` e `GET_EVENTS`.
- **Durante a reprodução:** o dispositivo envia `XFER_PAUSED` (política padrão) ou reduz a janela, para não prejudicar o A2DP.

### 3.6 Segurança do BLE

- Antes do pareamento, só o anúncio e a característica `Info` ficam acessíveis.
- Pareamento **LE Secure Connections** com proteção contra intermediário: comparação numérica (código na tela) ou confirmação por botão nos modelos sem tela.
- O pareamento só é aceito em **modo de pareamento**, ativado pelo usuário no dispositivo. No máximo 3 celulares vinculados.
- **Tudo que transporta dados exige link criptografado**, inclusive o canal L2CAP.
- O dispositivo só aceita **mídia listada num manifesto assinado pela nuvem** (e com o hash que o manifesto indica). A exceção são os arquivos do tipo `local`, enviados pelo usuário numa sessão vinculada.
- Comandos sensíveis (`FACTORY_RESET`, `CLAIM_*`, `OTA_APPLY`) exigem vínculo **e**, no caso do reset, confirmação física.

## 4. Protocolo de sincronização (dispositivo ↔ nuvem)

O dispositivo e a nuvem **não se falam diretamente**. O app transporta *blobs* assinados sem alterá-los:

```mermaid
sequenceDiagram
  autonumber
  participant D as Dispositivo
  participant A as App (ponte)
  participant N as Nuvem
  D-->>A: Relatório assinado pelo dispositivo (GET_REPORT)
  A->>N: POST /v1/devices/{id}/sync com o relatório
  N->>N: Verifica a assinatura e o contador, aplica mudanças e calcula o delta
  N-->>A: Manifesto assinado pela nuvem + lista de downloads
  A->>A: Baixa os arquivos para o cache
  A->>D: Manifesto (XFER tipo manifest) e depois os arquivos
  D->>D: Verifica a assinatura, remove, recebe, confere hashes
  D-->>A: Novo relatório assinado
  A->>N: POST /v1/devices/{id}/sync/{sessão}/report
```

### 4.1 Chaves e assinaturas

| Chave | Onde fica | Assina | Quem verifica |
|---|---|---|---|
| **Chave de fábrica do dispositivo** (ECDSA P-256) | Armazenamento seguro do chip; a pública fica em `devices.factory_public_key` | *Claim*, relatórios, inventário e lotes de eventos (com contador crescente) | Nuvem |
| **Chave de manifesto da nuvem** (ECDSA P-256) | KMS | Vínculos (*claim*) e manifestos | Dispositivo (a chave pública vai no firmware e pode ser trocada por OTA) |
| **Chave de firmware** | Ambiente de build protegido | Imagens de firmware | Bootloader do dispositivo (boot seguro) |

### 4.2 Pedido do manifesto (app → nuvem)

`POST /v1/devices/{id}/sync`

```json
{
  "device_report": "<base64 do relatório COSE_Sign1 assinado pelo dispositivo>",
  "relay": { "platform": "ios", "app_version": "1.3.0", "transport": "ble_l2cap" },
  "cache": { "ready_item_ids": ["0192f7a9-…"], "free_bytes": 1500000000 }
}
```

Resposta:

```json
{
  "session_id": "0192f7c1-…",
  "version": 42,
  "full_inventory_required": false,
  "manifest": "<base64 do manifesto COSE_Sign1 assinado pela nuvem>",
  "downloads": [
    {
      "item_id": "0192f7a9-…",
      "url": "https://cdn.pish.example/m/0192f7a9….opus?exp=…&sig=…",
      "size_bytes": 2881000,
      "sha256": "4be1…"
    },
    {
      "item_id": "0192f7aa-…",
      "url": "https://publicador.example/ep128.mp3",
      "size_bytes": 48211000,
      "sha256": null,
      "recompress": "voice"
    }
  ],
  "transfer_budget_bytes": 215000000,
  "next_check_after": "2026-10-06T12:00:00Z"
}
```

### 4.3 Conteúdo do manifesto

Dentro do envelope assinado (mostrado em JSON para leitura; no fio é CBOR):

```json
{
  "device_id": "0192f6e1-…",
  "version": 42,
  "base_version": 41,
  "issued_at": "2026-10-05T15:02:00Z",
  "remove": ["0192f79b-…"],
  "add": [
    {
      "item_id": "0192f7a9-…",
      "kind": "music_track",
      "title": "Nome da faixa",
      "artist": "Nome do artista",
      "duration_ms": 214000,
      "origin": "ai_auto",
      "pinned": false,
      "priority": 0.62,
      "score": 0.81,
      "gain_db": -3.2,
      "bpm": 128.0,
      "codec": "opus",
      "size_bytes": 2881000,
      "sha256": "4be1…"
    },
    {
      "item_id": "0192f7aa-…",
      "kind": "podcast_episode",
      "title": "Episódio 128",
      "origin": "podcast",
      "sha256": null
    }
  ],
  "update": [
    { "item_id": "0192f6d0-…", "pinned": true, "priority": 10 }
  ],
  "playlists": [
    { "id": "0192f5e2-…", "name": "Treino", "kind": "ai_context", "items": ["0192f7a9-…", "0192f6d0-…"] }
  ],
  "policy": { "only_when_charging": true, "pause_when_playing": true, "min_battery_pct": 30 }
}
```

### 4.4 Relatório do dispositivo

Dentro do envelope assinado pelo dispositivo:

```json
{
  "device_id": "0192f6e1-…",
  "counter": 1088,
  "applied_version": 42,
  "added": ["0192f7a9-…"],
  "removed": ["0192f79b-…"],
  "failed": [
    { "item_id": "0192f7aa-…", "error": "hash_mismatch", "attempts": 3 }
  ],
  "inventory_digest": "sha256:1c7e…",
  "storage": { "total_bytes": 15931539456, "free_bytes": 8123456789, "local_bytes": 512000000 },
  "battery_pct": 91,
  "charging": true,
  "firmware_version": "0.4.2",
  "local_changes": [
    {
      "change_id": "0192f7b0-…",
      "action": "remove",
      "item_id": "0192f6c9-…",
      "actor": "device_ui",
      "occurred_at": "2026-10-05T21:14:03Z"
    }
  ],
  "resume_positions": [
    { "item_id": "0192f6c3-…", "resume_ms": 1834000 }
  ],
  "transfer_stats": { "bytes": 145000000, "seconds": 2410 }
}
```

### 4.5 Regras do protocolo

- **Delta por versão:** o manifesto traz `base_version`. Se ela não for a versão aplicada no dispositivo, ele recusa, e o app pede um manifesto novo. Se o `inventory_digest` não bater, a nuvem devolve `full_inventory_required: true`, e o app busca o inventário assinado e o envia em `POST /v1/devices/{id}/inventory`.
- **`inventory_digest`** = SHA-256 da lista ordenada de linhas `item_id:sha256` dos itens presentes.
- **A versão só avança depois do relatório.** Um manifesto aplicado pela metade é reenviado, e as operações são idempotentes: adicionar um item já presente ou remover um ausente não tem efeito.
- **Contador contra repetição:** cada relatório leva um `counter` maior que o anterior. A nuvem rejeita valores repetidos ou menores (`replayed_report`).
- **URLs expiram** (~2 h). Se expirarem antes do download, o app pede um manifesto novo.
- **Podcasts:** a nuvem não conhece o hash do arquivo final (o app pode recomprimir). O app calcula o hash e o envia no `XFER_BEGIN`, e o dispositivo confere a integridade da transferência.
- **Orçamento:** `transfer_budget_bytes` limita o que o app tenta transferir na sessão. Os itens vêm em ordem de prioridade.

## 5. Arquivos próprios

Os arquivos do celular usam a **mesma transferência em blocos** ([§3.5](#35-transferência-em-blocos)), com `kind = local`:

- O `XFER_BEGIN` leva título, artista, álbum, duração, codec, tamanho e SHA-256.
- Formatos aceitos pelo dispositivo: **Opus** e **MP3**. O app converte os demais antes de enviar (ex.: com a libopus embutida).
- O dispositivo indexa o item com `origin = local` e o inclui no próximo relatório. A nuvem só recebe os metadados com o consentimento `local_files_metadata`; sem ele, só o total de bytes.
- Os arquivos **não passam pela nuvem** ([ADR-010](13-decisoes-de-arquitetura.md#adr-010--arquivos-próprios-não-passam-pela-nuvem-no-mvp)).

## 6. Telemetria

1. O app pede `GET_EVENTS` com `after_seq`; o dispositivo devolve um **lote assinado**.
2. O app envia o lote em `POST /v1/devices/{id}/events` (`{ "batch": "<base64 COSE_Sign1>" }`).
3. A nuvem responde `{ "accepted": 3, "duplicates": 0, "max_seq": 10233 }`.
4. O app envia `EVENTS_ACK` com `max_seq`, e o dispositivo apaga o log local até lá.

Conteúdo do lote (dentro do envelope assinado):

```json
{
  "device_id": "0192f6e1-…",
  "boot_id": 57,
  "events": [
    { "seq": 10231, "t": "2026-10-05T07:02:11Z", "type": "play_start", "item_id": "0192f7a9-…", "ctx": "shuffle" },
    { "seq": 10232, "t": "2026-10-05T07:02:21Z", "type": "skip", "item_id": "0192f7a9-…", "pos_ms": 10400 },
    { "seq": 10233, "t": "2026-10-05T07:05:40Z", "type": "play_end", "item_id": "0192f6d0-…", "listened_ms": 199000 }
  ]
}
```

- `seq` é um contador **monotônico persistido** no dispositivo; `(device_id, seq)` descarta reenvios.
- Sem o consentimento de telemetria, os eventos ficam só no dispositivo (usados localmente) e o app não os busca.

## 7. Integrações externas

| Integração | Autenticação | Uso | Observações |
|---|---|---|---|
| Last.fm | Chave de API + sessão do usuário (autorização web) | Escutas recentes, top artistas, artistas semelhantes | Gratuita para uso não comercial |
| ListenBrainz | Token do usuário | Escutas, estatísticas, similaridades | Dados abertos; as escutas do usuário são públicas lá |
| Spotify (só protótipo) | OAuth 2.0 *Authorization Code* + PKCE | `user-top-read`, `playlist-read-private` apenas para **exibir** sugestões no quiz | Até 5 usuários (modo de desenvolvimento); nada é persistido |
| Jamendo | `client_id` | Busca, metadados, download de áudio | Uso não comercial; licença por faixa |
| Podcast Index | Chave + segredo (hash de autenticação por requisição) | Busca de podcasts e episódios | Gratuita |
| MusicBrainz | `User-Agent` identificável, ~1 requisição/s | Identidade de artistas e gravações | Para volume, usar os *dumps* públicos |
| AcoustID | Chave de API | Identificar pela impressão digital acústica | |
| LLM (v2) | Chave em cofre | Intenção estruturada | [09 §12](09-ia-e-recomendacao.md#12-assistente-em-linguagem-natural-llm) |
| FCM | Conta de serviço | Push (inclusive silencioso, para o app pré-baixar) | Entrega também no iOS (via APNs) |

## 8. Códigos de erro

| `code` | HTTP | Significado |
|---|---|---|
| `insufficient_storage` | 409 | Sem espaço para o download manual |
| `license_not_allowed` | 422 | O item não pode ser usado offline ou comercialmente |
| `device_not_owned` | 403 | O dispositivo não pertence ao usuário |
| `claim_already_done` | 409 | Dispositivo já vinculado a outra conta |
| `invalid_device_signature` | 422 | Relatório, inventário ou lote com assinatura inválida |
| `replayed_report` | 409 | Contador do relatório repetido ou menor que o anterior |
| `version_conflict` | 409 | O estado mudou; recarregar e tentar de novo |
| `source_not_connected` | 409 | Fonte de gosto não conectada ou com token expirado |
| `rate_limited` | 429 | Limite de requisições excedido |
| `validation_error` | 422 | Corpo inválido (lista de campos em `errors`) |
