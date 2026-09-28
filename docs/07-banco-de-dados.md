# 07 — Arquitetura do banco de dados

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **Esquema de referência:** [`banco-de-dados/schema.sql`](banco-de-dados/schema.sql), validado num PostgreSQL 16 real com pgvector (criação de todas as tabelas, consultas desta página, índice vetorial, partições e restrições).
>
> **Versão MySQL, para diagramas e apresentação:** [`banco-de-dados/schema-mysql.sql`](banco-de-dados/schema-mysql.sql), validada num MySQL 8.0 real (44 tabelas, 58 chaves estrangeiras). O diagrama foi gerado a partir desse banco: [tabelas principais](banco-de-dados/diagrama-mysql-principal.png) e [modelo completo](banco-de-dados/diagrama-mysql-completo.pdf). Para slides há também um [modelo básico em português](banco-de-dados/modelo-basico-mysql.sql) (academia, unidade, usuário, assinatura mensal, pulseira, playlist, música e artista), com o [diagrama](banco-de-dados/diagrama-mysql-basico.png). O banco da nuvem continua sendo o PostgreSQL, porque o MySQL 8.0 não tem tipo vetor para os embeddings da IA.

## 1. Visão geral: três bancos, papéis diferentes

| Banco | Onde | Papel | Tecnologia |
|---|---|---|---|
| **Banco da nuvem** | Nuvem | **Fonte da verdade:** contas, catálogo, estado desejado, perfis de gosto, telemetria | PostgreSQL 16 + pgvector |
| **Índice local do dispositivo** | microSD | O que está no cartão, playlists, mudanças pendentes, envios em andamento, versão aplicada | SQLite |
| **Cache local do app** | Celular | Cópia para uso offline, **outbox** de ações pendentes, fila de transferência (o que enviar ao dispositivo) e fila de repasse (dados do dispositivo a caminho da nuvem) | SQLite (Drift) |

Arquivos de áudio, firmware e exportações **não** ficam no banco: ficam no **armazenamento de objetos** (compatível com S3), e o banco guarda só a chave, o tamanho e o hash.

```mermaid
flowchart LR
  subgraph nuvem["Nuvem"]
    pg[("PostgreSQL + pgvector<br/>fonte da verdade")]
    obj[("Armazenamento de objetos<br/>áudio, firmware, exportações")]
  end
  subgraph cel["Celular"]
    appdb[("SQLite do app<br/>cache, outbox e filas")]
    cache[("Cache de mídia<br/>próxima remessa")]
  end
  subgraph dev["Dispositivo"]
    devdb[("SQLite no microSD<br/>índice local")]
    files[("Arquivos de áudio")]
  end
  pg <-->|"API REST: manifesto, relatórios, eventos"| appdb
  obj -->|"CDN com URL assinada"| cache
  appdb <-->|"BLE e API local: estado, comandos, eventos"| devdb
  cache -->|"modo de download"| files
```

**Por que PostgreSQL + pgvector?** Um único banco resolve dados relacionais (contas, estado desejado), JSON (explicações, regras) e **busca vetorial** (similaridade de áudio para a IA). Isso evita operar um banco vetorial separado no MVP ([ADR-006](13-decisoes-de-arquitetura.md#adr-006--postgresql--pgvector-como-banco-principal)).

## 2. Organização por módulos (schemas)

Cada módulo do monólito tem o seu **schema** e é o único que escreve nele. Chaves estrangeiras entre módulos são permitidas para dados de referência (ex.: `media_items`), mas a lógica de um módulo não altera tabelas de outro.

| Schema | Módulo dono | Tabelas |
|---|---|---|
| `identity` | Identidade e privacidade | `users`, `consents`, `push_tokens`, `privacy_requests` |
| `catalog` | Catálogo e mídia | `media_items`, `artists`, `albums`, `podcasts`, `media_item_artists`, `media_sources`, `media_files`, `audio_features`, `media_embeddings`, `tags`, `media_item_tags`, `content_providers`, `media_profiles` |
| `device` | Dispositivos | `devices`, `settings`, `firmware_releases`, `firmware_updates` |
| `library` | Biblioteca e sincronização | `desired_items`, `device_inventory`, `item_changes`, `sync_sessions`, `playlists`, `playlist_items`, `podcast_subscriptions` |
| `taste` | Gosto e recomendação | `user_preferences`, `linked_accounts`, `import_jobs`, `signals`, `item_feedback`, `artist_rules`, `item_stats`, `profiles`, `profile_clusters`, `recommendation_runs`, `recommendation_items`, `assistant_requests` |
| `telemetry` | Telemetria | `playback_events`, `device_health` (particionadas por mês) |
| `ops` | Plataforma | `outbox_events`, `audit_log` |

**Convenções:** `snake_case`; chaves UUID (UUIDv7 gerado pela aplicação, que é ordenável no tempo); datas em `timestamptz` UTC; "enums" como `text` + `CHECK` (evoluem sem migrações complicadas); segredos nunca em claro (hash ou criptografia com KMS).

## 3. Modelo entidade-relacionamento

### 3.1 Visão geral (relacionamentos principais)

```mermaid
erDiagram
  users ||--o{ consents : "concede"
  users ||--o{ devices : "possui"
  users ||--o| user_preferences : "define"
  users ||--o{ linked_accounts : "conecta"
  users ||--o{ signals : "gera"
  users ||--o| profiles : "tem"
  users ||--o{ playlists : "cria"
  users ||--o{ item_feedback : "avalia"
  users ||--o{ podcast_subscriptions : "assina"
  devices ||--|| settings : "configura"
  devices ||--o{ desired_items : "deve ter"
  devices ||--o{ device_inventory : "tem de fato"
  devices ||--o{ item_changes : "recebe"
  devices ||--o{ sync_sessions : "sincroniza"
  media_items ||--o{ desired_items : "é desejado"
  media_items ||--o{ device_inventory : "está em"
  media_items ||--o{ media_files : "tem arquivos"
  media_items ||--o{ media_sources : "vem de"
  media_items ||--o{ media_embeddings : "tem vetores"
  media_items ||--o| audio_features : "tem"
  podcasts ||--o{ media_items : "episódios"
  podcasts ||--o{ podcast_subscriptions : "é assinado"
  playlists ||--o{ playlist_items : "contém"
  media_items ||--o{ playlist_items : "aparece em"
  recommendation_runs ||--o{ recommendation_items : "pontua"
  recommendation_runs |o--o{ desired_items : "justifica"
```

### 3.2 Identidade e dispositivos

```mermaid
erDiagram
  users {
    uuid id PK
    text auth_subject UK "ID no provedor de identidade"
    citext email UK
    boolean is_minor "conta infantil"
    uuid guardian_user_id FK "responsável"
    text status
  }
  consents {
    uuid id PK
    uuid user_id FK
    text purpose "personalization, telemetry etc."
    text policy_version
    boolean granted
    timestamptz created_at
  }
  privacy_requests {
    uuid id PK
    uuid user_id FK
    text kind "access, export, correction, deletion"
    text status
    text result_object_key
  }
  push_tokens {
    uuid id PK
    uuid user_id FK
    text platform "android ou ios"
    text token UK
  }
  devices {
    uuid id PK
    text serial_number UK
    bytea factory_public_key "prova de posse"
    uuid owner_user_id FK
    text media_profile FK
    bigint desired_version
    bigint applied_version
    bigint storage_free_bytes
    text status
  }
  settings {
    uuid device_id PK, FK
    boolean auto_download_mode "modo automático na carga"
    time download_window_start
    smallint auto_quota_pct "cota da IA"
    smallint max_rotation_pct "por remessa"
  }
  firmware_releases {
    uuid id PK
    text version
    text hardware_revision
    text channel "stable ou beta"
    bytea sha256
    smallint rollout_pct
  }
  firmware_updates {
    uuid device_id PK, FK
    uuid release_id PK, FK
    text status
  }
  users ||--o{ consents : ""
  users ||--o{ privacy_requests : ""
  users ||--o{ push_tokens : ""
  users ||--o{ devices : "possui"
  devices ||--|| settings : ""
  devices ||--o{ firmware_updates : ""
  firmware_releases ||--o{ firmware_updates : ""
```

### 3.3 Catálogo

```mermaid
erDiagram
  media_items {
    uuid id PK
    text kind "music_track, podcast_episode, audiobook_chapter"
    text title
    integer duration_ms
    boolean explicit
    uuid album_id FK
    text isrc
    uuid podcast_id FK
    text episode_guid
    uuid owner_user_id FK "só itens privados"
    text status
  }
  artists {
    uuid id PK
    text name
    uuid musicbrainz_id UK
  }
  albums {
    uuid id PK
    text title
    uuid primary_artist_id FK
  }
  podcasts {
    uuid id PK
    text feed_url UK
    text title
    text http_etag
    timestamptz last_polled_at
  }
  media_item_artists {
    uuid media_item_id PK, FK
    uuid artist_id PK, FK
    text role PK
  }
  content_providers {
    text code PK "jamendo, podcast_rss etc."
    boolean allows_offline
    boolean allows_commercial
    boolean rehost_allowed
  }
  media_sources {
    uuid id PK
    uuid media_item_id FK
    text provider_code FK
    text external_id
    text license_code "ex.: CC-BY-SA-4.0"
    text attribution_text
  }
  media_profiles {
    text code PK "ex.: mp3-192-44k"
    text codec
    smallint bitrate_kbps
    integer sample_rate_hz
  }
  media_files {
    uuid id PK
    uuid media_item_id FK
    text profile_code FK
    text object_key UK
    bigint size_bytes
    bytea sha256
    real gain_db "normalização"
  }
  audio_features {
    uuid media_item_id PK, FK
    real bpm
    real energy
    real danceability
    real valence
    text model_version
  }
  media_embeddings {
    uuid media_item_id PK, FK
    text model PK "ex.: clap-v1"
    vector embedding "512 dimensões"
  }
  tags {
    integer id PK
    text name
    text kind "genre, mood, activity"
  }
  media_item_tags {
    uuid media_item_id PK, FK
    integer tag_id PK, FK
    text source PK
    real weight
  }
  albums ||--o{ media_items : ""
  podcasts ||--o{ media_items : "episódios"
  artists ||--o{ albums : ""
  media_items ||--o{ media_item_artists : ""
  artists ||--o{ media_item_artists : ""
  media_items ||--o{ media_sources : ""
  content_providers ||--o{ media_sources : ""
  media_items ||--o{ media_files : ""
  media_profiles ||--o{ media_files : ""
  media_items ||--o| audio_features : ""
  media_items ||--o{ media_embeddings : ""
  media_items ||--o{ media_item_tags : ""
  tags ||--o{ media_item_tags : ""
```

> **Herança em tabela única:** música, episódio e capítulo de audiolivro ficam em `media_items`, com colunas específicas opcionais e `CHECK`s que garantem a consistência (ex.: episódio exige `podcast_id` e `episode_guid`). Isso simplifica a biblioteca e a sincronização, que tratam tudo como "item". Se as diferenças crescerem, é possível migrar para tabelas de subtipo.

### 3.4 Biblioteca e sincronização

```mermaid
erDiagram
  devices {
    uuid id PK
    bigint desired_version
    bigint applied_version
  }
  media_items {
    uuid id PK
    text kind
  }
  desired_items {
    uuid device_id PK, FK
    uuid media_item_id PK, FK
    text origin "manual, ai_auto, podcast, local, playlist"
    text state "desired, removed_by_user, evicted"
    boolean pinned
    real priority
    real score
    jsonb reason "explicação"
    uuid recommendation_run_id FK
    bigint changed_in_version
  }
  device_inventory {
    uuid device_id PK, FK
    uuid media_item_id PK, FK
    bigint size_bytes
    bytea sha256
    timestamptz last_reported_at
  }
  item_changes {
    uuid change_id PK "idempotência"
    uuid device_id FK
    uuid media_item_id FK
    text action "add, remove, pin, unpin, restore"
    text actor "app_cloud, app_ble, app_lan, device_ui etc."
    timestamptz occurred_at
    timestamptz applied_at
  }
  sync_sessions {
    uuid id PK
    uuid device_id FK
    text transport "wifi_lan, wifi_hotspot, wifi_softap"
    text relay_platform "android ou ios"
    bigint from_version
    bigint to_version
    text status
    bigint bytes_transferred
    integer avg_bytes_per_s "vazão medida"
  }
  playlists {
    uuid id PK
    uuid user_id FK
    text kind "user, smart, ai_context"
    jsonb rules
    boolean pinned
  }
  playlist_items {
    uuid playlist_id PK, FK
    uuid media_item_id PK, FK
    integer position
  }
  podcast_subscriptions {
    uuid user_id PK, FK
    uuid podcast_id PK, FK
    smallint max_episodes
  }
  devices ||--o{ desired_items : "estado desejado"
  devices ||--o{ device_inventory : "estado real"
  devices ||--o{ item_changes : ""
  devices ||--o{ sync_sessions : ""
  media_items ||--o{ desired_items : ""
  media_items ||--o{ device_inventory : ""
  playlists ||--o{ playlist_items : ""
  media_items ||--o{ playlist_items : ""
```

### 3.5 Gosto e recomendação

```mermaid
erDiagram
  users {
    uuid id PK
  }
  user_preferences {
    uuid user_id PK, FK
    smallint discovery_level "0 a 100"
    boolean explicit_filter
    jsonb quiz_answers
  }
  linked_accounts {
    uuid id PK
    uuid user_id FK
    text provider "lastfm, listenbrainz, spotify"
    bytea access_token_enc "criptografado"
    text status
  }
  import_jobs {
    uuid id PK
    uuid user_id FK
    text source "spotify_export_file, lastfm etc."
    text status
    jsonb stats
  }
  signals {
    bigint id PK
    uuid user_id FK
    text source
    text signal_type "listen, top_artist etc."
    uuid artist_id FK
    uuid media_item_id FK
    real weight
    timestamptz expires_at
  }
  item_feedback {
    uuid user_id PK, FK
    uuid media_item_id PK, FK
    text feedback "like, dislike, block"
  }
  artist_rules {
    uuid user_id PK, FK
    uuid artist_id PK, FK
    text rule "favorite ou block"
  }
  item_stats {
    uuid user_id PK, FK
    uuid media_item_id PK, FK
    integer play_count
    integer early_skip_count
    real affinity
  }
  profiles {
    uuid user_id PK, FK
    text model
    vector centroid
    vector negative_centroid
    jsonb top_genres
  }
  profile_clusters {
    uuid user_id PK, FK
    smallint cluster_no PK
    text label "ex.: treino"
    vector centroid
    real weight
  }
  recommendation_runs {
    uuid id PK
    uuid user_id FK
    uuid device_id FK
    text kind "auto_sync, preview, assistant"
    text model_version
    jsonb params
  }
  recommendation_items {
    uuid run_id PK, FK
    uuid media_item_id PK, FK
    integer rank
    real score
    boolean selected
    jsonb reasons
  }
  assistant_requests {
    uuid id PK
    uuid user_id FK
    text prompt_text
    jsonb intent "saída estruturada validada"
    text llm_model
    uuid run_id FK
  }
  users ||--o| user_preferences : ""
  users ||--o{ linked_accounts : ""
  users ||--o{ import_jobs : ""
  users ||--o{ signals : ""
  users ||--o{ item_feedback : ""
  users ||--o{ artist_rules : ""
  users ||--o{ item_stats : ""
  users ||--o| profiles : ""
  profiles ||--o{ profile_clusters : ""
  users ||--o{ recommendation_runs : ""
  recommendation_runs ||--o{ recommendation_items : ""
  users ||--o{ assistant_requests : ""
  recommendation_runs |o--o{ assistant_requests : ""
```

> **Conformidade:** `signals` **não aceita** dados vindos da API do Spotify (o `CHECK` de `source` não inclui essa opção). A conta Spotify (só no protótipo) serve apenas para **exibir** sugestões no quiz. O que entra na IA é a escolha explícita do usuário (`quiz_artist`). Ver [02 §3.3](02-analise-e-melhorias.md#33-os-termos-do-spotify-proíbem-alimentar-ia-com-dados-da-plataforma).

### 3.6 Telemetria e operação

| Tabela | Finalidade | Decisões de projeto |
|---|---|---|
| `telemetry.playback_events` | Eventos de reprodução (início, fim, pulo, curtida…) | Particionada por mês; **sem FKs** (alto volume); chave `(device_id, device_seq, occurred_at)` descarta reenvios; partição `DEFAULT` recebe datas inválidas (relógio ainda não sincronizado) |
| `telemetry.device_health` | Bateria, ciclos, espaço, versão de firmware, contadores de erro | Particionada; retenção curta |
| `ops.outbox_events` | Eventos de domínio gravados **na mesma transação** da mudança e publicados depois na fila | Garante que nenhum evento se perca nem seja publicado sem o dado correspondente |
| `ops.audit_log` | Quem fez o quê (claim, exportação, exclusão, mudança de consentimento) | Após a exclusão da conta, `actor_ref` vira hash (pseudonimização) |

## 4. Tabelas centrais em detalhe

### `library.desired_items`: estado desejado

| Coluna | Tipo | Descrição |
|---|---|---|
| `device_id`, `media_item_id` | uuid (PK) | Qual item em qual dispositivo |
| `origin` | text | `manual`, `ai_auto`, `podcast`, `local`, `playlist` |
| `state` | text | `desired` (deve estar lá), `removed_by_user` (**lápide**, RN-02), `evicted` (a IA tirou) |
| `pinned` | boolean | Fixado: nunca sai automaticamente (RN-01). Uma lápide não pode estar fixada (`CHECK`) |
| `priority` | real | Ordem de preservação quando falta espaço ([04 §6.4](04-arquitetura.md#64-prioridade-de-preservação)) |
| `score`, `reason` | real, jsonb | Pontuação e explicação da IA (exibida no app) |
| `changed_in_version` | bigint | Versão do estado desejado em que a linha mudou. Permite enviar só o **delta** |
| `last_change_id` | uuid | Última ação do usuário aplicada (idempotência) |

### `library.device_inventory`: estado real

Relatado pelo app em nome do dispositivo, a cada sessão do modo de download: o item, o tamanho e o hash do arquivo presente. Arquivos próprios só aparecem aqui com consentimento (`local_files_metadata`). Sem ele, o dispositivo relata apenas o total de bytes (`devices.storage_local_bytes`). Quando o dispositivo relata um arquivo próprio novo, a nuvem cria a linha correspondente em `desired_items` com `origin = 'local'`, para que a reconciliação nunca o remova.

### `library.item_changes`: ações idempotentes

Cada ação do usuário ou do dispositivo (remover, fixar etc.) chega com um `change_id` gerado na origem. A inserção usa `ON CONFLICT (change_id) DO NOTHING`. Se o app e o dispositivo relatarem a mesma remoção, ela é aplicada **uma única vez**.

## 5. Consultas-chave

Todas foram testadas contra o [`schema.sql`](banco-de-dados/schema.sql).

**Itens a adicionar** (desejados que o dispositivo ainda não tem):

```sql
SELECT d.media_item_id, f.object_key, f.size_bytes, f.sha256
FROM library.desired_items d
JOIN device.devices dv ON dv.id = d.device_id
LEFT JOIN library.device_inventory i
       ON i.device_id = d.device_id AND i.media_item_id = d.media_item_id
LEFT JOIN catalog.media_files f            -- episódios de podcast não têm arquivo próprio:
       ON f.media_item_id = d.media_item_id -- o manifesto usa media_sources.source_url
      AND f.profile_code = dv.media_profile
WHERE d.device_id = $1
  AND d.state = 'desired'
  AND i.media_item_id IS NULL
ORDER BY d.pinned DESC, d.priority DESC;
```

**Itens a remover** (presentes, mas não mais desejados):

```sql
SELECT i.media_item_id
FROM library.device_inventory i
LEFT JOIN library.desired_items d
       ON d.device_id = i.device_id AND d.media_item_id = i.media_item_id AND d.state = 'desired'
WHERE i.device_id = $1
  AND d.media_item_id IS NULL;
```

**Uso do armazenamento por origem** (tela Armazenamento):

```sql
SELECT coalesce(d.origin, 'desconhecida') AS origem, count(*) AS itens, sum(i.size_bytes) AS bytes
FROM library.device_inventory i
LEFT JOIN library.desired_items d
       ON d.device_id = i.device_id AND d.media_item_id = i.media_item_id
WHERE i.device_id = $1
GROUP BY 1
ORDER BY 3 DESC;
```

**Candidatos por similaridade de áudio** (IA, usa o índice HNSW parcial do modelo):

```sql
SELECT e.media_item_id, 1 - (e.embedding <=> $1) AS similaridade
FROM catalog.media_embeddings e
JOIN catalog.media_items m ON m.id = e.media_item_id
WHERE e.model = 'clap-v1'            -- o filtro precisa bater com o WHERE do índice parcial
  AND m.status = 'active'
  AND m.owner_user_id IS NULL        -- nunca recomendar itens privados de outros usuários
ORDER BY e.embedding <=> $1          -- $1 = centróide de um "modo" de gosto do usuário
LIMIT 200;
```

## 6. Banco local do dispositivo (SQLite)

Fica em `/pish/db/library.db` no microSD. É **reconstruível** a partir de `manifest/current.json` + varredura dos arquivos.

```sql
-- Itens presentes no cartão
CREATE TABLE items (
  id           TEXT PRIMARY KEY,     -- UUID do item, ou 'local:<sha256>' para arquivos próprios
  kind         TEXT NOT NULL,        -- music_track | podcast_episode | audiobook_chapter
  origin       TEXT NOT NULL,        -- manual | ai_auto | podcast | local | playlist
  title        TEXT NOT NULL,
  artist       TEXT,
  album        TEXT,
  duration_ms  INTEGER,
  bpm          REAL,                 -- modo treino (v2)
  gain_db      REAL NOT NULL DEFAULT 0,
  score        REAL,                 -- usado pelo aleatório inteligente
  pinned       INTEGER NOT NULL DEFAULT 0,
  file_path    TEXT NOT NULL UNIQUE,
  size_bytes   INTEGER NOT NULL,
  sha256       BLOB,
  resume_ms    INTEGER NOT NULL DEFAULT 0,   -- retomada de podcasts/audiolivros
  play_count   INTEGER NOT NULL DEFAULT 0,
  added_at     INTEGER NOT NULL              -- epoch em segundos
);
CREATE INDEX items_origin_idx ON items (origin);
CREATE INDEX items_artist_idx ON items (artist);

CREATE TABLE playlists (
  id        TEXT PRIMARY KEY,
  name      TEXT NOT NULL,
  kind      TEXT NOT NULL,           -- user | smart | ai_context | system
  position  INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE playlist_items (
  playlist_id  TEXT NOT NULL REFERENCES playlists (id) ON DELETE CASCADE,
  item_id      TEXT NOT NULL REFERENCES items (id) ON DELETE CASCADE,
  position     INTEGER NOT NULL,
  PRIMARY KEY (playlist_id, item_id)
);

-- Ações feitas no dispositivo, via BLE ou via API local, ainda não entregues ao app
CREATE TABLE pending_changes (
  change_id    TEXT PRIMARY KEY,
  item_id      TEXT,
  action       TEXT NOT NULL,        -- remove | pin | unpin | like | dislike
  actor        TEXT NOT NULL,        -- device_ui | app_ble | app_lan
  occurred_at  INTEGER NOT NULL
);

-- Envios em andamento no modo de download (retomada pelo offset)
CREATE TABLE uploads (
  upload_id       TEXT PRIMARY KEY,
  kind            TEXT NOT NULL,       -- media | firmware
  item_id         TEXT,                -- nulo para firmware
  expected_size   INTEGER NOT NULL,
  sha256          BLOB NOT NULL,
  bytes_received  INTEGER NOT NULL DEFAULT 0,
  metadata_json   TEXT,                -- título, artista, origem, ganho… (vira linha em items no fim)
  created_at      INTEGER NOT NULL,
  updated_at      INTEGER NOT NULL
);

-- Chave/valor: applied_version, last_session_at, inventory_digest, device_seq, events_acked_seq
CREATE TABLE sync_state (
  key    TEXT PRIMARY KEY,
  value  TEXT NOT NULL
);
```

**Decisões:**

- **Eventos de reprodução não vão para o SQLite:** são gravados em arquivos *append-only* (`/pish/events/`), o que é mais barato e mais resistente a queda de energia, e apagados depois que o app confirma o recebimento.
- **Configurações, chaves de pareamento dos celulares e senhas de Wi-Fi ficam na NVS criptografada da flash**, não no cartão. Os pareamentos Bluetooth ficam na pilha do Bluedroid.
- **Um envio só vira item no fim:** `uploads` guarda o *offset* e os metadados; a linha em `items` só é criada depois de o SHA-256 conferir e o arquivo ser renomeado para o destino.
- `PRAGMA journal_mode=TRUNCATE` e `PRAGMA synchronous=FULL`: o modo WAL normalmente não é suportado no sistema de arquivos do ESP-IDF.
- Migrações via `PRAGMA user_version`, com scripts embutidos no firmware.

## 7. Cache local do app (SQLite)

```sql
CREATE TABLE cached_devices (
  device_id    TEXT PRIMARY KEY,
  name         TEXT,
  state_json   TEXT NOT NULL,        -- último status conhecido (bateria, espaço, versão)
  lan_host     TEXT,                 -- último IP e porta da API local que funcionaram
  lan_port     INTEGER,
  cert_sha256  TEXT,                 -- certificado fixado da API local (a chave de pareamento fica no Keychain/Keystore)
  updated_at   INTEGER NOT NULL
);

CREATE TABLE cached_items (
  device_id      TEXT NOT NULL,
  media_item_id  TEXT NOT NULL,
  title          TEXT NOT NULL,
  artist         TEXT,
  origin         TEXT NOT NULL,
  state          TEXT NOT NULL,      -- present | queued | cached | failed | removed
  pinned         INTEGER NOT NULL DEFAULT 0,
  size_bytes     INTEGER,
  reason_json    TEXT,
  updated_at     INTEGER NOT NULL,
  PRIMARY KEY (device_id, media_item_id)
);

-- Ações do usuário pendentes de envio (ver docs/06 §8)
CREATE TABLE outbox (
  change_id       TEXT PRIMARY KEY,
  device_id       TEXT NOT NULL,
  kind            TEXT NOT NULL,     -- add | remove | pin | unpin | block | feedback
  payload_json    TEXT NOT NULL,
  created_at      INTEGER NOT NULL,
  sent_cloud_at   INTEGER,
  sent_device_at  INTEGER,
  attempts        INTEGER NOT NULL DEFAULT 0,
  last_error      TEXT
);

-- O que enviar ao dispositivo no próximo modo de download (remessa da nuvem e arquivos próprios)
CREATE TABLE transfer_queue (
  device_id    TEXT NOT NULL,
  item_id      TEXT NOT NULL,        -- UUID do item, ou 'local:<sha256>' para arquivos próprios
  kind         TEXT NOT NULL,        -- media | firmware
  source       TEXT NOT NULL,        -- cdn | podcast | phone_file
  source_uri   TEXT NOT NULL,        -- URL assinada, URL do episódio ou URI do arquivo no celular
  size_bytes   INTEGER,
  sha256       TEXT,                 -- nulo em podcasts até o app baixar e calcular
  priority     REAL NOT NULL DEFAULT 0,
  cache_path   TEXT,                 -- arquivo no cache de mídia (nulo para arquivos próprios)
  status       TEXT NOT NULL,        -- queued | caching | cached | sending | done | failed
  upload_id    TEXT,                 -- envio aberto no dispositivo, para retomar
  bytes_sent   INTEGER NOT NULL DEFAULT 0,
  attempts     INTEGER NOT NULL DEFAULT 0,
  last_error   TEXT,
  updated_at   INTEGER NOT NULL,
  PRIMARY KEY (device_id, item_id)
);

-- Dados do dispositivo a caminho da nuvem (eventos, mudanças locais, relatórios de sessão)
CREATE TABLE relay_queue (
  id            INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id     TEXT NOT NULL,
  kind          TEXT NOT NULL,       -- events | local_changes | session_report | inventory
  payload_json  TEXT NOT NULL,
  created_at    INTEGER NOT NULL,
  sent_at       INTEGER,
  attempts      INTEGER NOT NULL DEFAULT 0
);
```

## 8. Retenção de dados

Prazos sugeridos, **a validar juridicamente** ([11](11-seguranca-privacidade-legal.md)):

| Dado | Onde | Retenção |
|---|---|---|
| Eventos brutos de reprodução | `telemetry.playback_events` | 13 meses (partições mensais antigas são descartadas) |
| Estatísticas agregadas | `taste.item_stats` | Enquanto a conta existir |
| Sinais importados | `taste.signals` | Até desconectar a fonte (RN-08) ou 24 meses |
| Arquivo de dados enviado (ex.: export do Spotify) | Armazenamento de objetos | Apagado após o processamento (≤ 7 dias) |
| Pedidos ao assistente | `taste.assistant_requests` | 90 dias |
| Sessões de sincronização | `library.sync_sessions` | 6 meses |
| Cache de mídia no celular | App | Até o dispositivo confirmar o envio, ou pelo limite de espaço do cache |
| Eventos de uso no dispositivo | microSD | Até o app confirmar o recebimento; sem consentimento de telemetria, rodízio de 30 dias |
| Saúde do dispositivo | `telemetry.device_health` | 90 dias |
| Tokens de terceiros | `taste.linked_accounts` | Até desconectar |
| Arquivos de exportação LGPD | Armazenamento de objetos | 7 dias |
| Log de auditoria | `ops.audit_log` | 5 anos, pseudonimizado |

Um **job diário** cria as partições do mês seguinte, descarta as vencidas e apaga os registros expirados (`expires_at`).

## 9. Volumetria estimada (10 mil usuários ativos)

| Tabela | Premissa | Volume |
|---|---|---|
| `playback_events` | ~40 eventos/usuário/dia | ~12 milhões de linhas/mês (~3 GB/mês com índices) |
| `desired_items` + `device_inventory` | ~2.000 itens por dispositivo | ~40 milhões de linhas (~5 GB) |
| `media_items` + `media_embeddings` | 200 mil itens × 512 floats | ~0,4 GB de vetores + ~1 GB de índice HNSW |
| `taste.signals` | Importações de histórico | ~10–50 milhões de linhas (com expiração) |

Tudo cabe numa única instância gerenciada de PostgreSQL de porte médio. O principal crescimento é a telemetria, que é controlada por partições e retenção.

## 10. Operação

- **Migrações:** versionadas (ex.: Alembic), executadas no pipeline de deploy; nunca alterar o banco manualmente.
- **Backups:** *point-in-time recovery* do serviço gerenciado (7–30 dias) + **teste de restauração mensal**.
- **Acesso:** a aplicação usa um usuário com privilégios mínimos por módulo; administradores acessam com auditoria.
- **Criptografia:** em repouso (serviço gerenciado) + colunas sensíveis com envelope KMS (`*_enc`).
- **Réplica de leitura:** só quando a telemetria e os relatórios começarem a disputar recursos com a API.
