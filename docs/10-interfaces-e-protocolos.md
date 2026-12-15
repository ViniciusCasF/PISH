# 10 — Interfaces e protocolos

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Contratos entre app, dispositivo e nuvem. Os exemplos usam o domínio reservado `pish.example` e IDs encurtados com "…".
>
> **Quem fala com quem:** o app fala com a nuvem (§1, §2 e §4) e com o dispositivo, por BLE (§3) e, no **modo de download**, pela API local na rede Wi-Fi (§5). **O dispositivo não acessa a internet** ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)).

## 1. Convenções da API REST (nuvem)

| Tema | Convenção |
|---|---|
| Base | `https://api.pish.example/v1` |
| Cliente | Só o app. Na sincronização, ele fala **em nome do dispositivo**, levando o estado real e os eventos lidos pela API local ([§4](#4-sincronização-app--nuvem-em-nome-do-dispositivo)) |
| Formato | JSON UTF-8, campos em `snake_case`, datas ISO 8601 em UTC |
| Autenticação | `Authorization: Bearer <JWT do provedor de identidade>`. Toda rota `/v1/devices/{id}` confere se o dispositivo pertence ao usuário |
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
| `POST` | `/v1/devices/{id}/items` | Adicionar item manualmente (entra na próxima remessa) | RF-32 |
| `PATCH` | `/v1/devices/{id}/items/{item_id}` | Fixar ou desafixar | RF-34 |
| `DELETE` | `/v1/devices/{id}/items/{item_id}` | Remover (gera lápide; `?block=true` também bloqueia) | RF-33, RF-36 |
| `GET` | `/v1/devices/{id}/storage` | Uso por origem, cota da IA, espaço livre | RF-31 |
| `GET` | `/v1/devices/{id}/next-batch` | Próxima remessa prevista: o que entra e o que sai, com explicações e URLs para pré-carregar ([§4.4](#44-pré-carregamento-próxima-remessa)) | RF-46, RF-53 |
| `POST` | `/v1/devices/{id}/sync` | Abrir a sincronização com o estado real lido do dispositivo; devolve o manifesto ([§4.2](#42-início-da-sincronização)) | RF-41, RF-42 |
| `POST` | `/v1/devices/{id}/sync/{session_id}/report` | Relatório do que foi aplicado no dispositivo | RF-41 |
| `POST` | `/v1/devices/{id}/inventory` | Inventário completo, quando a nuvem pedir | RF-42 |
| `POST` | `/v1/devices/{id}/events` | Eventos de uso lidos do dispositivo ([§6](#6-telemetria-dispositivo--app--nuvem)) | RF-24 |
| `GET` | `/v1/devices/{id}/sync-sessions` | Histórico das sessões do modo de download | RF-40 |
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

O item entra na **próxima remessa**: o app o pré-carrega e o envia no próximo modo de download, ou na hora, se o celular estiver na mesma rede do dispositivo.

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
- *Manufacturer data*: versão do protocolo, se o dispositivo já tem dono (para o app mostrar "novo dispositivo") e se o modo de download está ativo.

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
| `0x01` | `GET_STATUS` | — | Bateria, carga, armazenamento, faixa atual, versão aplicada, modo de download (ativo, IP e porta) |
| `0x02` | `PLAYBACK` | `action` (play, pause, next, prev, volume), `value` | `ok` |
| `0x03` | `PLAY_ITEM` | `item_id` | `ok` / `not_found` |
| `0x10` | `LIST_ITEMS` | `cursor`, `limit`, `filter` | Páginas pela característica `Bulk` |
| `0x11` | `DELETE_ITEM` | `item_id`, `change_id` | `ok` / `not_found` |
| `0x12` | `SET_PIN` | `item_id`, `pinned`, `change_id` | `ok` |
| `0x13` | `FEEDBACK` | `item_id`, `kind` (like, dislike), `change_id` | `ok` |
| `0x30` | `BT_SCAN_HEADPHONES` | `duration_s` | `ok` + eventos `HEADPHONE_FOUND` |
| `0x31` | `BT_PAIR_HEADPHONE` | `address` | `ok` / `failed` |
| `0x32` | `BT_FORGET_HEADPHONE` | `address` | `ok` |
| `0x40` | `SET_TIME` | `epoch_ms`, `tz` | `ok` |
| `0x41` | `SET_SETTINGS` | Mapa de configurações locais | `ok` |
| `0x50` | `DOWNLOAD_MODE_START` | `network` (`known`, `hotspot`; `pish_ap` na v2), `max_min` | `ok` + `ip`, `port`, `tls`, `mdns_name` / `no_wifi` / `low_battery` / `busy` |
| `0x51` | `DOWNLOAD_MODE_STOP` | — | `ok` |
| `0x60` | `CLAIM_GET_NONCE` | — | `serial`, `nonce`, `signature` |
| `0x61` | `CLAIM_COMPLETE` | `device_id` | `ok` |
| `0x62` | `LAN_PAIR` | `client_name` | `client_id`, `pairing_key` (32 bytes), `cert_sha256` |
| `0x70` | `FIND_DEVICE` | `seconds` | Vibra ou apita |
| `0x7F` | `FACTORY_RESET` | — | Exige confirmação **física** no dispositivo |

| Evento | Código | Payload |
|---|---|---|
| `STATUS_CHANGED` | `0x81` | Campos alterados |
| `NOW_PLAYING` | `0x82` | `item_id`, posição, estado |
| `DOWNLOAD_MODE_CHANGED` | `0x83` | `active`, `ip`, `port`, `reason` (pedido, inatividade, bateria, fim da janela) |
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
- Comandos sensíveis (`FACTORY_RESET`, `CLAIM_*`, `LAN_PAIR`) exigem vínculo **e** confirmação física.
- A **chave de pareamento da rede local** (`LAN_PAIR`) só trafega uma vez, por este link criptografado. Depois fica na NVS criptografada do dispositivo e no Keychain/Keystore do celular ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)).

## 4. Sincronização (app ↔ nuvem, em nome do dispositivo)

### 4.1 Como funciona

O dispositivo não acessa a nuvem. Numa sessão do modo de download, o app:

1. lê o estado real do dispositivo pela API local ([§5](#5-api-local-do-dispositivo-modo-de-download));
2. leva esse estado à nuvem e recebe o **manifesto delta**;
3. aplica o manifesto no dispositivo (remove, envia, atualiza playlists);
4. devolve o resultado à nuvem.

A autenticação é a do usuário (JWT), e a nuvem confere a posse do dispositivo.

### 4.2 Início da sincronização

`POST /v1/devices/{id}/sync`

```json
{
  "trigger": "auto_charging",
  "transport": "wifi_lan",
  "relay_platform": "android",
  "app_version": "1.3.0",
  "device": {
    "applied_version": 41,
    "inventory_digest": "sha256:9f2c…",
    "storage": { "total_bytes": 31268536320, "free_bytes": 8123456789, "local_bytes": 512000000 },
    "battery_pct": 87,
    "charging": true,
    "firmware_version": "0.4.2"
  },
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
  "firmware": {
    "version": "0.4.3",
    "size_bytes": 1843200,
    "sha256": "7d0e…",
    "url": "https://cdn.pish.example/fw/0.4.3.bin?exp=…&sig=…"
  },
  "policy": {
    "max_transfer_bytes": 900000000,
    "pause_when_playing": true,
    "min_battery_pct": 30
  }
}
```

- As **URLs são para o app**: ele baixa da CDN (ou do publicador, no caso de podcasts) para o cache do celular e depois envia ao dispositivo.
- `max_transfer_bytes` é o **orçamento da remessa**: quanto cabe no tempo típico de uma sessão, pela vazão medida nas sessões anteriores ([09 §9](09-ia-e-recomendacao.md#9-seleção-sob-restrição-de-armazenamento)).
- `firmware` só aparece quando há versão nova liberada para o dispositivo ([05 §8](05-dispositivo.md#8-atualização-de-firmware-ota)).

### 4.3 Relatório final

`POST /v1/devices/{id}/sync/{session_id}/report`

```json
{
  "applied_version": 42,
  "added": ["0192f7a9-…"],
  "removed": ["0192f79b-…"],
  "failed": [
    { "item_id": "0192f7aa-…", "error": "hash_mismatch", "attempts": 3 }
  ],
  "bytes_transferred": 612334000,
  "avg_bytes_per_s": 510000,
  "inventory_digest": "sha256:1c7e…",
  "battery_end_pct": 91,
  "ran_offline": false
}
```

### 4.4 Pré-carregamento (próxima remessa)

`GET /v1/devices/{id}/next-batch` devolve a remessa **prevista**, calculada a partir do último estado real conhecido, no mesmo formato de `add` e `remove` (com URLs assinadas). O app baixa esses arquivos para o cache do celular com antecedência (por padrão, só no Wi-Fi), e a sessão no modo de download não precisa esperar a internet.

É só uma previsão: o manifesto definitivo vem de `POST /sync`. Itens que saírem da previsão ficam no cache até o limite de espaço e depois são apagados.

### 4.5 Regras do protocolo

- **Delta por versão:** a nuvem envia só o que mudou desde `applied_version`. Se as versões divergirem ou o `inventory_digest` não bater, ela devolve `full_inventory_required: true`, e o app lê o inventário do dispositivo (`GET /api/v1/items`) e o envia em `POST /v1/devices/{id}/inventory`.
- **`inventory_digest`** = SHA-256 da lista ordenada de linhas `item_id:sha256` dos itens presentes, calculado pelo dispositivo.
- **A versão só avança depois do relatório.** Um manifesto aplicado pela metade (tempo, bateria ou rede acabaram) é completado na sessão seguinte, e as operações são idempotentes: enviar um item já presente ou remover um ausente não tem efeito.
- **URLs assinadas expiram** (~2 h). Se expirarem no meio da sessão, o app pede o manifesto de novo.
- **Podcasts:** `sha256` é nulo (desconhecido antes do download). O app calcula o hash enquanto baixa e o informa ao dispositivo, que confere o que recebeu. O app também confere o tamanho, quando informado, e decodifica os primeiros quadros.
- **Arquivos próprios** sem consentimento de metadados entram só como total em `storage.local_bytes`.
- **Sessão sem internet no celular:** o app usa o que já tem no cache (remessa pré-carregada e arquivos próprios) e aplica as ações da outbox. O relatório e os eventos ficam na fila do app e são enviados depois, com `ran_offline: true`. A nuvem reconcilia pela versão, pelo resumo do inventário e pelos `change_id`.

## 5. API local do dispositivo (modo de download)

Servidor HTTP do próprio dispositivo, que só existe durante o modo de download. Base: `http://<ip>:8080/api/v1` no protótipo e `https://<ip>:8443/api/v1` a partir do piloto ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)). Corpo em JSON, exceto os bytes dos arquivos.

### 5.1 Ciclo do modo de download

```mermaid
stateDiagram-v2
  state "Wi-Fi desligado" as Off
  state "Conectando à rede" as Join
  state "Porta aberta, aguardando o app" as Wait
  state "Sessão ativa" as Session
  [*] --> Off
  Off --> Join: pedido do app, botão ou carga em rede conhecida
  Join --> Wait: IP obtido, servidor HTTP e mDNS ativos
  Join --> Off: nenhuma rede conhecida em 30 s
  Wait --> Session: desafio-resposta aceito
  Session --> Wait: sessão encerrada ou expirada
  Wait --> Off: 10 min sem sessão
  Session --> Off: DOWNLOAD_MODE_STOP, bateria baixa ou fim da janela
```

Ao voltar para "Wi-Fi desligado", o dispositivo fecha a porta, para de se anunciar e desliga o Wi-Fi.

### 5.2 Descoberta

| Meio | Como | Observação |
|---|---|---|
| **mDNS / DNS-SD** | Serviço `_pish._tcp.local`, instância `PISH-7F3A`, porta no registro SRV, TXT com `id` (4 caracteres), `api=1` e `tls=0` ou `tls=1` | Funciona sem BLE. O TXT é visível a toda a rede, então não leva dado pessoal |
| **BLE** | A resposta de `DOWNLOAD_MODE_START` traz IP e porta | Mais rápido e não depende de multicast, que algumas redes bloqueiam |
| **Último endereço** | O app guarda o último IP e porta que funcionaram | Atalho. A identidade é sempre confirmada no desafio-resposta, então um IP errado não engana o app |

### 5.3 Sessão (desafio-resposta)

```http
POST /api/v1/session/challenge

→ 200 { "device_nonce": "q3V…", "expires_in": 30 }
```

```http
POST /api/v1/session
Content-Type: application/json

{
  "client_id": "c-01",
  "client_nonce": "Zp8…",
  "device_nonce": "q3V…",
  "client_time": "2026-10-05T21:40:00Z",
  "proof": "…"
}

→ 200 { "token": "…", "expires_in": 900, "device_proof": "…" }
```

- `proof` = HMAC-SHA256(chave de pareamento, `"app" ‖ device_nonce ‖ client_nonce ‖ client_id`).
- `device_proof` = HMAC-SHA256(chave de pareamento, `"dev" ‖ client_nonce ‖ device_nonce`). O app confere antes de enviar qualquer coisa: assim ele sabe que fala com o seu PISH.
- `client_time` acerta o relógio do dispositivo, que não tem internet para consultar a hora.
- As demais requisições levam `Authorization: Bearer <token>`. O token fica vinculado ao IP do app e expira após 15 min sem uso ou no fim do modo. Mudanças levam o cabeçalho `X-Change-Id`.

### 5.4 Endpoints

| Método | Caminho | Descrição |
|---|---|---|
| `GET` | `/api/v1/info` | Sem sessão: modelo, versão da API e se usa TLS. Nada pessoal |
| `POST` | `/api/v1/session/challenge`, `/api/v1/session` | Abrir a sessão ([§5.3](#53-sessão-desafio-resposta)) |
| `DELETE` | `/api/v1/session` | Encerrar a sessão; com `?stop_mode=true`, encerra também o modo de download |
| `GET` | `/api/v1/state` | Estado real: versão aplicada, resumo do inventário, espaço, bateria, carga, firmware, mudanças locais e posições de retomada |
| `GET` | `/api/v1/items?cursor=&limit=` | Inventário paginado: ID, tamanho, SHA-256, origem, fixado |
| `POST` | `/api/v1/uploads` | Criar (ou retomar) o envio de um arquivo: tipo, tamanho, SHA-256 e metadados. Reserva o espaço |
| `HEAD` | `/api/v1/uploads/{upload_id}` | Quantos bytes já chegaram (cabeçalho `Upload-Offset`) |
| `PATCH` | `/api/v1/uploads/{upload_id}` | Próximo bloco (`Upload-Offset` + bytes) |
| `POST` | `/api/v1/uploads/{upload_id}/complete` | Conferir o SHA-256, mover para a biblioteca e indexar |
| `DELETE` | `/api/v1/uploads/{upload_id}` | Cancelar e apagar o arquivo parcial |
| `DELETE` | `/api/v1/items/{item_id}` | Remover um item (idempotente) |
| `PATCH` | `/api/v1/items/{item_id}` | Fixar, desafixar, atualizar pontuação ou ganho |
| `PUT` / `DELETE` | `/api/v1/playlists/{playlist_id}` | Substituir ou remover uma playlist inteira |
| `POST` | `/api/v1/sync/commit` | Gravar a versão aplicada e confirmar as mudanças locais que o app já guardou |
| `GET` | `/api/v1/events?after_seq=&limit=` | Eventos de uso, em lotes ([§6](#6-telemetria-dispositivo--app--nuvem)) |
| `POST` | `/api/v1/events/ack` | Confirmar o recebimento até um `seq`; o dispositivo pode apagá-los |
| `PUT` | `/api/v1/settings` | Configurações locais (modo automático, janela e inatividade do modo de download, volume máximo) |
| `POST` | `/api/v1/firmware/install` | Instalar um firmware já enviado por `uploads` (`kind: "firmware"`): confere a assinatura e a versão e grava na partição inativa |

### 5.5 Envio retomável de arquivos

Inspirado no [protocolo tus](https://tus.io/protocols/resumable-upload) (só o núcleo): criar o envio, mandar blocos com o *offset* e, se a conexão cair, perguntar onde parou.

```http
POST /api/v1/uploads
Authorization: Bearer 9f1c…
X-Change-Id: 0192f7d0-…
Content-Type: application/json

{
  "kind": "media",
  "item_id": "0192f7a9-…",
  "size_bytes": 5136000,
  "sha256": "4be1…",
  "metadata": {
    "title": "Nome da faixa",
    "artist": "Nome do artista",
    "duration_ms": 214000,
    "origin": "ai_auto",
    "gain_db": -3.2,
    "score": 0.81,
    "pinned": false
  }
}
```

Resposta `201 Created` (ou `200 OK`, se já havia um envio parcial do mesmo arquivo):

```json
{ "upload_id": "u-5c1e", "offset": 0, "chunk_bytes": 262144 }
```

Cada bloco:

```http
PATCH /api/v1/uploads/u-5c1e
Authorization: Bearer 9f1c…
Upload-Offset: 0
Content-Type: application/offset+octet-stream
Content-Length: 262144

<bytes 0 a 262143>
```

Resposta `204 No Content` com `Upload-Offset: 262144`. O dispositivo grava o bloco em `tmp/`, atualiza o *offset* salvo e só então responde.

- **Queda no meio:** o app pergunta `HEAD /api/v1/uploads/u-5c1e` e continua do `Upload-Offset` devolvido, na mesma sessão ou dias depois.
- **Fim:** `POST /api/v1/uploads/u-5c1e/complete` → `201` com o item indexado, ou `422 hash_mismatch` (o parcial é descartado e o app baixa o arquivo de novo).
- **Arquivo já presente** (mesmo `item_id` e `sha256`): a criação responde `200` com `"status": "already_present"`, e nada é transferido.

### 5.6 Códigos de resposta

| Código | Quando |
|---|---|
| `200` / `201` / `204` | Sucesso |
| `400` | Corpo ou cabeçalho inválido |
| `401` | Sem sessão, token expirado ou IP diferente do da sessão |
| `404` | Item ou envio inexistente |
| `409` | `Upload-Offset` diferente do esperado (a resposta informa o *offset* certo) |
| `413` | Bloco ou arquivo acima do limite |
| `415` | Formato não suportado (conferido pelos primeiros bytes) |
| `422` | SHA-256 não confere (`hash_mismatch`) ou firmware com assinatura ou versão inválida |
| `423` | Já existe outra sessão ativa |
| `429` | Muitas tentativas de autenticação; espera progressiva (`Retry-After`) |
| `503` | Ocupado ou pausado (ex.: música tocando com "pausar envio ao tocar", bateria baixa), com `Retry-After` |
| `507` | Sem espaço no cartão |

### 5.7 Regras e limites

- **Um cliente por vez**, com até 4 conexões HTTP abertas (o servidor do ESP-IDF reserva mais 3 soquetes para uso interno).
- **Blocos** de 256 KiB por padrão (máximo de 1 MiB). **Arquivos** de até 1 GiB.
- **Formatos aceitos no MVP:** MP3 e AAC (ADTS ou M4A) para mídia; imagem assinada para firmware.
- **Ordem recomendada da sessão:** eventos (pequenos, ficam seguros no celular) → remoções (liberam espaço) → envios, por prioridade → playlists → `sync/commit`.
- **Endereços:** só IPv4 de rede privada, na interface Wi-Fi. A porta não é aberta em IPv6.
- **Idempotência:** mudanças levam `X-Change-Id`; envios são identificados por `item_id` + `sha256`.
- **Energia:** abaixo de 30% de bateria e fora da carga, o dispositivo recusa envios novos (`503`) e encerra o modo.

### 5.8 Regras do protótipo (app, dispositivo simulado e Parte 4 do firmware)

> Definidas em 07/12/2026, ao começar o app. Valem para o [dispositivo simulado](../tools/device-sim/README.md), para o [app](../app/README.md) e para o componente `transfer` da Parte 4 do firmware ([docs/hardware](hardware/README.md)). Onde completam o §5.3 a §5.5, valem estas.

**Chave de pareamento sem BLE.** Até o pareamento por BLE existir, a chave sai de um **código de pareamento** de 6 dígitos que a pulseira mostra na tela ao entrar no modo de download (o simulador mostra no terminal):

- chave = SHA-256(UTF-8(`"soundwatch-pairing:" + código`)), 32 bytes;
- é fraca de propósito (10⁶ códigos) e só vale no protótipo; a espera progressiva após 3 erros (`429`) limita as tentativas. Com o BLE, a chave passa a ser a de 256 bits da ADR-013.

**Formato do desafio-resposta (§5.3).**

- `device_nonce` e `client_nonce`: textos ASCII aleatórios com pelo menos 16 bytes de entropia (o app manda 32 dígitos hexadecimais).
- `‖` é a concatenação dos textos em UTF-8, sem separador: `proof` = HMAC-SHA256(chave, `"app" + device_nonce + client_nonce + client_id`), e `device_proof` = HMAC-SHA256(chave, `"dev" + client_nonce + device_nonce`).
- As provas vão em **hexadecimal minúsculo** (64 caracteres).
- Exemplo para conferir uma implementação: com o código `123456`, `device_nonce = "dn"`, `client_nonce = "cn"` e `client_id = "c-01"`, o `proof` é `48df8102d1bd4552ff380582a0c0049c8b3a2e42e7c512188819eff9984f5033`.

**Pastas como playlists.** Cada pasta do cartão é uma playlist ([decisão de 22/11/2026](hardware/README.md#8-decisões)). Por isso:

- Os `metadata` do `POST /api/v1/uploads` levam `playlist` (nome da pasta; vazio = raiz), `title`, `artist` e, opcionalmente, `duration_ms`, `origin` e `source_id` (ID da faixa na fonte).
- No `complete`, o dispositivo grava em `<playlist>/<artist> - <title>.mp3`. Os nomes passam pela regra do FAT32: troca `\ / : * ? " < > |` e caracteres de controle por `_`, tira pontos e espaços das pontas e corta em 80 caracteres (pasta) e 120 (arquivo). Se o nome já existir, acrescenta ` (2)`, ` (3)`...
- A mesma música em duas playlists são **dois itens** (dois arquivos). O app usa `item_id` = `"sp-"` + os 24 primeiros dígitos hexadecimais de SHA-256(`id_da_faixa + "|" + pasta`).
- `GET /api/v1/items` devolve, para cada item: `item_id`, `path` (relativo ao cartão, com `/`), `playlist`, `title`, `artist`, `size_bytes`, `sha256` (ou `null`), `origin` (`app` ou `card`, se foi copiado pelo computador), `pinned`, `duration_ms` e `source_id`, mais `next_cursor` (ou `null`) e `total`. MP3 copiados pelo computador também aparecem, com `item_id` próprio.
- **Novo:** `GET /api/v1/playlists` devolve `{ "playlists": [{ "playlist_id", "name", "item_count", "size_bytes" }] }`. No protótipo, `playlist_id` é o nome da pasta.
- `DELETE /api/v1/playlists/{nome}` apaga a pasta e as músicas dela. `DELETE /api/v1/items/{id}` apaga o arquivo e, se a pasta ficar vazia, a pasta. O `PUT /api/v1/playlists/{id}` fica para depois (`501`).
- Os arquivos do dispositivo (índice, envios parciais) ficam numa pasta oculta `.soundwatch/` na raiz do cartão. O player deve ignorar pastas que começam com ponto.

**Respostas.** Erros em JSON `{ "code", "message" }`. A criação do envio devolve também `status`: `created` (`201`), `resuming` (`200`, com o `offset`) ou `already_present` (`200`, com o `item`). O `409` do `PATCH` traz o `offset` certo no corpo e no cabeçalho `Upload-Offset`. O `complete` devolve `201 { "item": { ... } }`.

**Ainda fora do protótipo:** TLS, mDNS (o app usa o IP e a porta digitados), o tempo de 10 min sem sessão (o simulador não fecha sozinho), eventos e `sync/commit` (o simulador responde, mas não guarda nada útil).

## 6. Telemetria (dispositivo → app → nuvem)

No modo de download, o app lê os eventos gravados pelo dispositivo, guarda-os no próprio banco e só então confirma o recebimento:

```http
GET /api/v1/events?after_seq=10230&limit=500
```

```json
{
  "boot_id": 57,
  "events": [
    { "seq": 10231, "t": "2026-10-05T07:02:11Z", "type": "play_start", "item_id": "0192f7a9-…", "ctx": "shuffle" },
    { "seq": 10232, "t": "2026-10-05T07:02:21Z", "type": "skip", "item_id": "0192f7a9-…", "pos_ms": 10400 },
    { "seq": 10233, "t": "2026-10-05T07:05:40Z", "type": "play_end", "item_id": "0192f6d0-…", "listened_ms": 199000 }
  ],
  "max_seq": 10233
}
```

Depois de gravar o lote, o app confirma com `POST /api/v1/events/ack` (`{ "up_to_seq": 10233 }`), e o dispositivo apaga o log até esse ponto. Quando houver internet, o app envia o mesmo lote a `POST /v1/devices/{id}/events`. Resposta: `{ "accepted": 3, "duplicates": 0, "max_seq": 10233 }`.

- `seq` é um contador **monotônico persistido** no dispositivo; `(device_id, seq)` descarta reenvios.
- Sem o consentimento de telemetria, o app não lê os eventos: eles ficam só no dispositivo, usados pelo aleatório inteligente, e são descartados em rodízio (ex.: últimos 30 dias).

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
| FCM | Conta de serviço | Push, inclusive push silencioso para o app pré-carregar a remessa | Entrega também no iOS (via APNs) |

## 8. Códigos de erro

Erros da API da nuvem (`code` no corpo `problem+json`). Os da API local estão em [§5.6](#56-códigos-de-resposta).

| `code` | HTTP | Significado |
|---|---|---|
| `insufficient_storage` | 409 | Sem espaço para o download manual |
| `license_not_allowed` | 422 | O item não pode ser usado offline ou comercialmente |
| `device_not_owned` | 403 | O dispositivo não pertence ao usuário |
| `claim_already_done` | 409 | Dispositivo já vinculado a outra conta |
| `invalid_claim_proof` | 401 | A assinatura de fábrica do dispositivo não confere no *claim* |
| `version_conflict` | 409 | O estado mudou; recarregar e tentar de novo |
| `session_mismatch` | 409 | O relatório não corresponde à sessão de sincronização aberta |
| `source_not_connected` | 409 | Fonte de gosto não conectada ou com token expirado |
| `rate_limited` | 429 | Limite de requisições excedido |
| `validation_error` | 422 | Corpo inválido (lista de campos em `errors`) |

## 9. Servidor de áudio do protótipo

> [ADR-014](13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável). Código em [`server/`](../server/README.md). Roda no computador da equipe; o app acessa pela rede local.

Base: `http://<ip-do-computador>:8700/api/v1`. Corpo em JSON, exceto o MP3. Se o servidor tiver a variável `SOUNDWATCH_TOKEN`, as rotas (menos `/health`) exigem `Authorization: Bearer <token>`.

| Método | Caminho | Descrição |
|---|---|---|
| `GET` | `/api/v1/health` | Sem token. `{ status, server_version, auth_required, provider, spotdl_version, ffmpeg, official_api }` |
| `POST` | `/api/v1/jobs` | Pede o áudio de até 200 faixas: `{ "tracks": [{ track_id, title, artists, album, duration_ms, source_url }] }` → `202 { "jobs": [...] }`. Idempotente: a mesma faixa devolve o mesmo job; se o anterior falhou, tenta de novo |
| `GET` | `/api/v1/jobs` | Todos os jobs |
| `GET` | `/api/v1/jobs/{track_id}` | Um job: `{ job_id, track_id, status, error, title, artists, file }`. `status`: `queued`, `downloading`, `done` ou `error`. Com `done`, `file` = `{ url, size_bytes, sha256, content_type }` |
| `GET` | `/api/v1/files/{track_id}` | O MP3 (`audio/mpeg`), com o cabeçalho `X-Content-SHA256`. `409` se ainda não está pronto |
| `DELETE` | `/api/v1/files/{track_id}` | Apaga o MP3 do servidor (`409` se ainda está baixando) |

- `track_id` é o ID da faixa no Spotify (letras, números, `_` e `-`, até 64 caracteres). `source_url`, se vier, precisa começar com `https://open.spotify.com/`: o servidor não baixa endereços arbitrários.
- Um download por vez, na ordem de chegada. Os MP3 prontos ficam em `data/tracks/` e continuam valendo depois de reiniciar.
- O MP3 sai em 128 kbps, 44,1 kHz e estéreo, o formato preferido da pulseira.

