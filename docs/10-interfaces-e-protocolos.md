# 10 — Interfaces e protocolos

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Contratos entre app, dispositivo e nuvem. Os exemplos usam o domínio reservado `pish.example` e IDs encurtados com "…".

## 1. Convenções da API REST

| Tema | Convenção |
|---|---|
| Base | `https://api.pish.example/v1` |
| Formato | JSON UTF-8, campos em `snake_case`, datas ISO 8601 em UTC |
| Autenticação do app | `Authorization: Bearer <JWT do provedor de identidade>` |
| Autenticação do dispositivo | `Authorization: Bearer <token do dispositivo>` (curto, ~1 h), obtido em `/v1/device/auth/token` |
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
| `POST` | `/v1/devices/{id}/sync-requests` | Pedir sincronização na próxima oportunidade | RF-43 |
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
  "estimated_bytes": 5760000,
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

### 3.2 Serviços e características

| Serviço | UUID | Características |
|---|---|---|
| Device Information (padrão) | `0x180A` | Fabricante, modelo, serial, versão de firmware |
| Battery (padrão) | `0x180F` | Nível de bateria (leitura + notificação) |
| **PISH Controle** | `b2e20001-ecb6-44da-9abd-d03dc86add1c` | Ver abaixo |
| Provisionamento de Wi-Fi | Protocolo de provisionamento da Espressif | Criptografia com prova de posse (código exibido no dispositivo) |

| Característica (PISH Controle) | UUID | Propriedades | Uso |
|---|---|---|---|
| `Command` | `b2e20002-…` | Escrita com resposta, **exige link criptografado** | App → dispositivo: comandos |
| `Response/Event` | `b2e20003-…` | Notificação, **exige link criptografado** | Respostas (pelo `seq`) e eventos assíncronos |
| `Bulk` | `b2e20004-…` | Notificação, **exige link criptografado** | Páginas de listagens grandes |
| `Info` | `b2e20005-…` | Leitura, aberta | Versão do protocolo, capacidades, estado do *claim* |

### 3.3 Quadro de mensagem

| Campo | Tamanho | Descrição |
|---|---|---|
| `version` | 1 byte | Versão do protocolo (1) |
| `type` | 1 byte | `0x01` comando · `0x02` resposta · `0x03` evento · `0x04` fragmento |
| `seq` | 2 bytes | Número de sequência (a resposta repete o `seq` do comando) |
| `flags` | 1 byte | bit 0 = há mais fragmentos |
| `length` | 2 bytes | Tamanho do payload |
| `payload` | N bytes | Mapa **CBOR** (compacto e fácil de gerar no ESP32) |

Mensagens maiores que o MTU negociado são fragmentadas.

### 3.4 Comandos

| Opcode | Comando | Payload | Resposta |
|---|---|---|---|
| `0x01` | `GET_STATUS` | — | Bateria, carga, armazenamento, faixa atual, versão aplicada, estado da sincronização |
| `0x02` | `PLAYBACK` | `action` (play, pause, next, prev, volume), `value` | `ok` |
| `0x03` | `PLAY_ITEM` | `item_id` | `ok` / `not_found` |
| `0x10` | `LIST_ITEMS` | `cursor`, `limit`, `filter` | Páginas pela característica `Bulk` |
| `0x11` | `DELETE_ITEM` | `item_id`, `change_id` | `ok` / `not_found` |
| `0x12` | `SET_PIN` | `item_id`, `pinned`, `change_id` | `ok` |
| `0x13` | `FEEDBACK` | `item_id`, `kind` (like, dislike), `change_id` | `ok` |
| `0x20` | `SYNC_NOW` | — | `ok` / `no_wifi` / `low_battery` |
| `0x30` | `BT_SCAN_HEADPHONES` | `duration_s` | `ok` + eventos `HEADPHONE_FOUND` |
| `0x31` | `BT_PAIR_HEADPHONE` | `address` | `ok` / `failed` |
| `0x32` | `BT_FORGET_HEADPHONE` | `address` | `ok` |
| `0x40` | `SET_TIME` | `epoch_ms`, `tz` | `ok` |
| `0x41` | `SET_SETTINGS` | Mapa de configurações locais | `ok` |
| `0x50` | `LOCAL_TRANSFER_BEGIN` | — | `ip`, `port`, `token`, `expires_s` |
| `0x51` | `LOCAL_TRANSFER_END` | — | `ok` |
| `0x60` | `CLAIM_GET_NONCE` | — | `serial`, `nonce`, `signature` |
| `0x61` | `CLAIM_COMPLETE` | `device_id`, `activation_token` | `ok` |
| `0x70` | `FIND_DEVICE` | `seconds` | Vibra ou apita |
| `0x7F` | `FACTORY_RESET` | — | Exige confirmação **física** no dispositivo |

| Evento | Código | Payload |
|---|---|---|
| `STATUS_CHANGED` | `0x81` | Campos alterados |
| `NOW_PLAYING` | `0x82` | `item_id`, posição, estado |
| `SYNC_PROGRESS` | `0x83` | `done`, `total`, `bytes` |
| `STORAGE_CHANGED` | `0x84` | `free_bytes` |
| `HEADPHONE_FOUND` | `0x85` | `name`, `address`, `rssi` |
| `BATTERY_LOW` | `0x86` | `pct` |
| `ITEM_REMOVED` | `0x87` | `item_id`, `change_id` |

**Códigos de status:** `ok`, `invalid`, `not_found`, `busy`, `unauthorized`, `no_wifi`, `low_battery`, `storage_full`, `unsupported`.

```mermaid
sequenceDiagram
  autonumber
  participant A as App
  participant D as Dispositivo
  A->>D: Command, seq 7, DELETE_ITEM com change_id
  D->>D: Valida, apaga o arquivo e grava pending_change
  D-->>A: Response, seq 7, ok
  D-->>A: Event ITEM_REMOVED
  D-->>A: Event STORAGE_CHANGED
  Note over A,D: Sem resposta em 2 s, o app reenvia com o mesmo seq e change_id, e o dispositivo responde ok sem repetir o efeito
```

### 3.5 Segurança do BLE

- Antes do pareamento, só o anúncio e a característica `Info` ficam acessíveis.
- Pareamento **LE Secure Connections** com proteção contra intermediário: comparação numérica (código na tela) ou confirmação por botão nos modelos sem tela.
- O pareamento só é aceito em **modo de pareamento**, ativado pelo usuário no dispositivo. No máximo 3 celulares vinculados.
- Comandos sensíveis (`FACTORY_RESET`, `CLAIM_*`) exigem vínculo **e** confirmação física.

## 4. Protocolo de sincronização (dispositivo ↔ nuvem)

### 4.1 Autenticação do dispositivo

1. **Ativação** (uma vez, após o *claim*): `POST /v1/device/auth/activate` com o token de ativação recebido via BLE → a nuvem registra a credencial permanente do dispositivo.
2. **Sessão:** `POST /v1/device/auth/token` com `serial`, `timestamp`, `nonce` e uma assinatura (HMAC com o segredo do dispositivo no MVP; ECDSA com chave do dispositivo no produto) → `access_token` válido por ~1 h.

### 4.2 Início da sincronização

`POST /v1/device/sync`

```json
{
  "applied_version": 41,
  "inventory_digest": "sha256:9f2c…",
  "storage": { "total_bytes": 31268536320, "free_bytes": 8123456789, "local_bytes": 512000000 },
  "battery_pct": 87,
  "charging": true,
  "firmware_version": "0.4.2",
  "trigger": "schedule",
  "local_changes": [
    {
      "change_id": "0192f7b0-…",
      "action": "remove",
      "item_id": "0192f79b-…",
      "actor": "device_ui",
      "occurred_at": "2026-10-05T21:14:03Z"
    }
  ],
  "resume_positions": [
    { "item_id": "0192f6c3-…", "resume_ms": 1834000 }
  ]
}
```

Resposta: **manifesto delta**

```json
{
  "session_id": "0192f7c1-…",
  "version": 42,
  "full_inventory_required": false,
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
      "size_bytes": 5136000,
      "sha256": "4be1…",
      "url": "https://cdn.pish.example/m/0192f7a9….mp3?exp=…&sig=…",
      "url_expires_at": "2026-10-05T23:30:00Z"
    },
    {
      "item_id": "0192f7aa-…",
      "kind": "podcast_episode",
      "title": "Episódio 128",
      "origin": "podcast",
      "size_bytes": 48211000,
      "sha256": null,
      "url": "https://publicador.example/ep128.mp3"
    }
  ],
  "update": [
    { "item_id": "0192f6d0-…", "pinned": true, "priority": 10 }
  ],
  "playlists": [
    { "id": "0192f5e2-…", "name": "Treino", "kind": "ai_context", "items": ["0192f7a9-…", "0192f6d0-…"] }
  ],
  "policy": {
    "max_download_bytes": 800000000,
    "pause_when_playing": true,
    "min_battery_pct": 30
  },
  "next_sync_after": "2026-10-06T22:00:00Z"
}
```

### 4.3 Relatório final

`POST /v1/device/sync/{session_id}/report`

```json
{
  "applied_version": 42,
  "added": ["0192f7a9-…"],
  "removed": ["0192f79b-…"],
  "failed": [
    { "item_id": "0192f7aa-…", "error": "size_mismatch", "attempts": 3 }
  ],
  "bytes_downloaded": 612334000,
  "inventory_digest": "sha256:1c7e…",
  "battery_end_pct": 91
}
```

### 4.4 Regras do protocolo

- **Delta por versão:** a nuvem envia só o que mudou desde `applied_version`. Se as versões divergirem ou o `inventory_digest` não bater, ela devolve `full_inventory_required: true`, e o dispositivo envia o inventário completo (paginado) em `POST /v1/device/inventory`.
- **`inventory_digest`** = SHA-256 da lista ordenada de linhas `item_id:sha256` dos itens presentes.
- **A versão só avança depois do relatório.** Um manifesto aplicado pela metade é reenviado, e as operações são idempotentes: adicionar um item já presente ou remover um ausente não tem efeito.
- **URLs assinadas expiram** (~2 h). Se expirarem no meio da sincronização, o dispositivo simplesmente pede um novo manifesto.
- **Podcasts:** `sha256` é nulo (desconhecido antes do download). A validação é pelo tamanho, quando informado, e por uma verificação de decodificação dos primeiros quadros.
- **Arquivos próprios** sem consentimento de metadados entram só como total em `storage.local_bytes`.

## 5. Transferência local (Wi-Fi)

Usada para enviar os arquivos próprios do celular ([04 §5.8](04-arquitetura.md#58-transferência-de-arquivos-próprios)).

| Endpoint no dispositivo | Descrição |
|---|---|
| `PUT /local/files/{sha256}?name=…&size=…` | Corpo = arquivo. Cabeçalho `Authorization: Bearer <token da sessão>` |
| `GET /local/status` | Espaço livre, formatos aceitos |

| Código | Significado |
|---|---|
| `201` | Arquivo gravado e indexado |
| `409` | O arquivo já existe (mesmo hash) |
| `413` | Sem espaço |
| `415` | Formato não suportado |
| `401` | Token inválido ou expirado |

**Segurança:** o servidor só existe durante a sessão aberta via BLE, aceita apenas IPs de rede privada, usa um token aleatório de 128 bits válido por 10 min e confere o formato pelos primeiros bytes do arquivo. Não há TLS na rede local, um risco aceito: o token protege a escrita, e o conteúdo é do próprio usuário.

## 6. Telemetria

`POST /v1/device/events` (enviado durante a sincronização)

```json
{
  "boot_id": 57,
  "events": [
    { "seq": 10231, "t": "2026-10-05T07:02:11Z", "type": "play_start", "item_id": "0192f7a9-…", "ctx": "shuffle" },
    { "seq": 10232, "t": "2026-10-05T07:02:21Z", "type": "skip", "item_id": "0192f7a9-…", "pos_ms": 10400 },
    { "seq": 10233, "t": "2026-10-05T07:05:40Z", "type": "play_end", "item_id": "0192f6d0-…", "listened_ms": 199000 }
  ]
}
```

Resposta: `{ "accepted": 3, "duplicates": 0, "max_seq": 10233 }`. O dispositivo apaga o log local até `max_seq`.

- `seq` é um contador **monotônico persistido** no dispositivo; `(device_id, seq)` descarta reenvios.
- Sem o consentimento de telemetria, os eventos ficam só no dispositivo (usados localmente) e não são enviados.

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
| FCM | Conta de serviço | Push | Entrega também no iOS (via APNs) |

## 8. Códigos de erro

| `code` | HTTP | Significado |
|---|---|---|
| `insufficient_storage` | 409 | Sem espaço para o download manual |
| `license_not_allowed` | 422 | O item não pode ser usado offline ou comercialmente |
| `device_not_owned` | 403 | O dispositivo não pertence ao usuário |
| `claim_already_done` | 409 | Dispositivo já vinculado a outra conta |
| `invalid_signature` | 401 | Assinatura do dispositivo inválida |
| `version_conflict` | 409 | O estado mudou; recarregar e tentar de novo |
| `source_not_connected` | 409 | Fonte de gosto não conectada ou com token expirado |
| `rate_limited` | 429 | Limite de requisições excedido |
| `validation_error` | 422 | Corpo inválido (lista de campos em `errors`) |
