-- =============================================================================
-- PISH — esquema de REFERÊNCIA do banco da nuvem
-- PostgreSQL 16 + pgvector (>= 0.5, por causa do índice HNSW)
--
-- Documento explicativo: docs/07-banco-de-dados.md
-- Este arquivo documenta o modelo e foi validado num PostgreSQL 16 real.
-- No projeto, ele vira a primeira migração da ferramenta escolhida (ex.: Alembic).
--
-- Convenções:
--   * snake_case; um schema por módulo do monólito modular;
--   * chaves UUID (em produção, prefira UUIDv7 gerado pela aplicação);
--   * datas em timestamptz (UTC);
--   * "enums" como text + CHECK, para facilitar a evolução;
--   * nenhum segredo em claro: tokens criptografados (envelope com KMS) ou hash.
-- =============================================================================

CREATE EXTENSION IF NOT EXISTS vector;   -- pgvector: embeddings e busca por similaridade
CREATE EXTENSION IF NOT EXISTS citext;   -- e-mail sem diferenciar maiúsculas/minúsculas
CREATE EXTENSION IF NOT EXISTS pg_trgm;  -- busca aproximada por texto (títulos, artistas)

CREATE SCHEMA identity;   -- contas, consentimentos, pedidos LGPD
CREATE SCHEMA catalog;    -- itens de mídia, artistas, arquivos, licenças, features, embeddings
CREATE SCHEMA device;     -- dispositivos, configurações, firmware (o dispositivo não acessa a nuvem: o app fala por ele)
CREATE SCHEMA library;    -- estado desejado × real, playlists, sincronizações
CREATE SCHEMA taste;      -- fontes de gosto, sinais, perfis, recomendações, assistente
CREATE SCHEMA telemetry;  -- eventos de reprodução e saúde (alto volume, particionado)
CREATE SCHEMA ops;        -- outbox de eventos e auditoria

-- Atualiza updated_at automaticamente
CREATE FUNCTION ops.set_updated_at() RETURNS trigger
LANGUAGE plpgsql AS $$
BEGIN
  NEW.updated_at := now();
  RETURN NEW;
END;
$$;

-- =============================================================================
-- identity
-- =============================================================================

CREATE TABLE identity.users (
  id                     uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  auth_subject           text NOT NULL UNIQUE,          -- ID do usuário no provedor de identidade
  email                  citext NOT NULL UNIQUE,
  display_name           text,
  is_minor               boolean NOT NULL DEFAULT false, -- conta infantil (LGPD, art. 14)
  guardian_user_id       uuid REFERENCES identity.users (id),
  locale                 text NOT NULL DEFAULT 'pt-BR',
  timezone               text NOT NULL DEFAULT 'America/Sao_Paulo',
  status                 text NOT NULL DEFAULT 'active'
                         CHECK (status IN ('active', 'deletion_requested')),
  deletion_requested_at  timestamptz,
  created_at             timestamptz NOT NULL DEFAULT now(),
  updated_at             timestamptz NOT NULL DEFAULT now(),
  CHECK (NOT is_minor OR guardian_user_id IS NOT NULL)
);
CREATE TRIGGER users_updated_at BEFORE UPDATE ON identity.users
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

-- Histórico append-only: o consentimento vigente é a linha mais recente por finalidade
CREATE TABLE identity.consents (
  id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id         uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  purpose         text NOT NULL CHECK (purpose IN (
                    'terms', 'privacy_policy', 'personalization', 'telemetry',
                    'third_party_import', 'local_files_metadata', 'marketing', 'guardian_consent')),
  policy_version  text NOT NULL,
  granted         boolean NOT NULL,
  channel         text NOT NULL CHECK (channel IN ('app', 'web', 'support')),
  created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX consents_user_purpose_idx ON identity.consents (user_id, purpose, created_at DESC);

CREATE TABLE identity.push_tokens (
  id            uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id       uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  platform      text NOT NULL CHECK (platform IN ('android', 'ios')),
  token         text NOT NULL UNIQUE,
  app_version   text,
  created_at    timestamptz NOT NULL DEFAULT now(),
  last_seen_at  timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX push_tokens_user_idx ON identity.push_tokens (user_id);

CREATE TABLE identity.privacy_requests (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id            uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  kind               text NOT NULL CHECK (kind IN ('access', 'export', 'correction', 'deletion')),
  status             text NOT NULL DEFAULT 'pending'
                     CHECK (status IN ('pending', 'processing', 'completed', 'rejected')),
  result_object_key  text,           -- arquivo de exportação no armazenamento (expira em 7 dias)
  requested_at       timestamptz NOT NULL DEFAULT now(),
  completed_at       timestamptz
);
CREATE INDEX privacy_requests_user_idx ON identity.privacy_requests (user_id, requested_at DESC);

-- =============================================================================
-- catalog
-- =============================================================================

-- Perfis de arquivo entregues aos dispositivos (a nuvem transcodifica para eles)
CREATE TABLE catalog.media_profiles (
  code            text PRIMARY KEY,                    -- ex.: 'mp3-192-44k'
  codec           text NOT NULL CHECK (codec IN ('mp3', 'aac', 'opus', 'flac')),
  bitrate_kbps    smallint NOT NULL CHECK (bitrate_kbps > 0),
  sample_rate_hz  integer NOT NULL CHECK (sample_rate_hz > 0),
  channels        smallint NOT NULL DEFAULT 2 CHECK (channels IN (1, 2))
);

-- Provedores de conteúdo plugáveis (ver docs/02 §3.4)
CREATE TABLE catalog.content_providers (
  code               text PRIMARY KEY,               -- 'jamendo', 'podcast_rss', 'librivox', 'user_local'
  name               text NOT NULL,
  kind               text NOT NULL CHECK (kind IN ('open_catalog', 'podcast', 'audiobook', 'user_files', 'licensed')),
  allows_offline     boolean NOT NULL,
  allows_commercial  boolean NOT NULL,
  rehost_allowed     boolean NOT NULL,               -- pode ser transcodificado e servido pela nossa CDN?
  terms_url          text,
  active             boolean NOT NULL DEFAULT true
);

CREATE TABLE catalog.artists (
  id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  name            text NOT NULL,
  sort_name       text,
  musicbrainz_id  uuid UNIQUE,
  country         char(2),
  created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX artists_name_trgm_idx ON catalog.artists USING gin (name gin_trgm_ops);

CREATE TABLE catalog.albums (
  id                      uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  title                   text NOT NULL,
  primary_artist_id       uuid REFERENCES catalog.artists (id),
  release_date            date,
  musicbrainz_release_id  uuid,
  cover_object_key        text
);

CREATE TABLE catalog.podcasts (
  id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  feed_url            text NOT NULL UNIQUE,
  title               text NOT NULL,
  author              text,
  language            text,
  image_url           text,
  podcastindex_id     bigint UNIQUE,
  explicit            boolean NOT NULL DEFAULT false,
  http_etag           text,             -- para GET condicional do feed
  http_last_modified  text,
  last_polled_at      timestamptz,
  poll_error_count    smallint NOT NULL DEFAULT 0,
  created_at          timestamptz NOT NULL DEFAULT now()
);

-- Tudo o que o dispositivo pode tocar é um "item de mídia" (herança em tabela única)
CREATE TABLE catalog.media_items (
  id                        uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  kind                      text NOT NULL CHECK (kind IN ('music_track', 'podcast_episode', 'audiobook_chapter')),
  title                     text NOT NULL,
  duration_ms               integer CHECK (duration_ms > 0),
  language                  text,
  explicit                  boolean NOT NULL DEFAULT false,
  release_date              date,
  -- música
  album_id                  uuid REFERENCES catalog.albums (id),
  isrc                      text,
  musicbrainz_recording_id  uuid,
  -- podcast
  podcast_id                uuid REFERENCES catalog.podcasts (id),
  episode_guid              text,
  -- itens privados (metadados de arquivos próprios, só com consentimento)
  owner_user_id             uuid REFERENCES identity.users (id) ON DELETE CASCADE,
  status                    text NOT NULL DEFAULT 'processing'
                            CHECK (status IN ('processing', 'active', 'unavailable', 'removed')),
  created_at                timestamptz NOT NULL DEFAULT now(),
  updated_at                timestamptz NOT NULL DEFAULT now(),
  CHECK (kind <> 'podcast_episode' OR (podcast_id IS NOT NULL AND episode_guid IS NOT NULL)),
  UNIQUE (podcast_id, episode_guid)
);
CREATE INDEX media_items_title_trgm_idx ON catalog.media_items USING gin (title gin_trgm_ops);
CREATE INDEX media_items_isrc_idx ON catalog.media_items (isrc) WHERE isrc IS NOT NULL;
CREATE INDEX media_items_owner_idx ON catalog.media_items (owner_user_id) WHERE owner_user_id IS NOT NULL;
CREATE INDEX media_items_podcast_idx ON catalog.media_items (podcast_id, release_date DESC) WHERE podcast_id IS NOT NULL;
CREATE TRIGGER media_items_updated_at BEFORE UPDATE ON catalog.media_items
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

CREATE TABLE catalog.media_item_artists (
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  artist_id      uuid NOT NULL REFERENCES catalog.artists (id),
  role           text NOT NULL DEFAULT 'primary' CHECK (role IN ('primary', 'featured', 'composer')),
  position       smallint NOT NULL DEFAULT 0,
  PRIMARY KEY (media_item_id, artist_id, role)
);
CREATE INDEX media_item_artists_artist_idx ON catalog.media_item_artists (artist_id);

-- De onde o item veio e sob qual licença (um item pode ter mais de uma origem)
CREATE TABLE catalog.media_sources (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  media_item_id      uuid NOT NULL REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  provider_code      text NOT NULL REFERENCES catalog.content_providers (code),
  external_id        text NOT NULL,
  source_url         text,            -- ex.: URL do arquivo do episódio no feed (download direto)
  expected_size      bigint,          -- tamanho informado pela origem (quando existir)
  license_code       text,            -- ex.: 'CC-BY-SA-4.0'
  license_url        text,
  attribution_text   text,
  allows_commercial  boolean,
  available          boolean NOT NULL DEFAULT true,
  last_checked_at    timestamptz,
  UNIQUE (provider_code, external_id)
);
CREATE INDEX media_sources_item_idx ON catalog.media_sources (media_item_id);

-- Arquivos transcodificados guardados no armazenamento de objetos (um por perfil)
CREATE TABLE catalog.media_files (
  id             uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  profile_code   text NOT NULL REFERENCES catalog.media_profiles (code),
  object_key     text NOT NULL UNIQUE,
  size_bytes     bigint NOT NULL CHECK (size_bytes > 0),
  sha256         bytea NOT NULL CHECK (octet_length(sha256) = 32),
  loudness_lufs  real,               -- loudness integrada (EBU R128)
  gain_db        real,               -- ganho que o dispositivo aplica para normalizar o volume
  created_at     timestamptz NOT NULL DEFAULT now(),
  UNIQUE (media_item_id, profile_code)
);

-- Características calculadas a partir do áudio (ex.: Essentia), NÃO vindas do Spotify
CREATE TABLE catalog.audio_features (
  media_item_id     uuid PRIMARY KEY REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  bpm               real CHECK (bpm > 0),
  musical_key       text,                 -- ex.: 'A minor'
  energy            real CHECK (energy BETWEEN 0 AND 1),
  danceability      real CHECK (danceability BETWEEN 0 AND 1),
  valence           real CHECK (valence BETWEEN 0 AND 1),        -- humor positivo × negativo
  instrumentalness  real CHECK (instrumentalness BETWEEN 0 AND 1),
  model_version     text NOT NULL,
  computed_at       timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX audio_features_bpm_idx ON catalog.audio_features (bpm);

-- Embeddings de áudio (ex.: CLAP, 512 dimensões). Um índice HNSW parcial por modelo.
CREATE TABLE catalog.media_embeddings (
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  model          text NOT NULL,              -- ex.: 'clap-v1'
  embedding      vector(512) NOT NULL,
  created_at     timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (media_item_id, model)
);
CREATE INDEX media_embeddings_clap_v1_hnsw_idx ON catalog.media_embeddings
  USING hnsw (embedding vector_cosine_ops) WHERE model = 'clap-v1';

CREATE TABLE catalog.tags (
  id    integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  name  text NOT NULL,
  kind  text NOT NULL CHECK (kind IN ('genre', 'mood', 'activity', 'instrument', 'other')),
  UNIQUE (kind, name)
);

CREATE TABLE catalog.media_item_tags (
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id) ON DELETE CASCADE,
  tag_id         integer NOT NULL REFERENCES catalog.tags (id),
  source         text NOT NULL CHECK (source IN ('provider', 'audio_model', 'musicbrainz', 'lastfm', 'editorial')),
  weight         real NOT NULL DEFAULT 1 CHECK (weight BETWEEN 0 AND 1),
  PRIMARY KEY (media_item_id, tag_id, source)
);
CREATE INDEX media_item_tags_tag_idx ON catalog.media_item_tags (tag_id);

-- =============================================================================
-- device
-- =============================================================================

CREATE TABLE device.devices (
  id                        uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  serial_number             text NOT NULL UNIQUE,
  hardware_revision         text NOT NULL,
  factory_public_key        bytea NOT NULL,     -- gravada na fabricação; prova de posse no claim (o app repassa a assinatura)
  owner_user_id             uuid REFERENCES identity.users (id) ON DELETE SET NULL,
  name                      text,
  media_profile             text NOT NULL REFERENCES catalog.media_profiles (code),
  firmware_version          text,
  desired_version           bigint NOT NULL DEFAULT 0,  -- versão atual do estado desejado
  applied_version           bigint NOT NULL DEFAULT 0,  -- última versão que o dispositivo aplicou
  inventory_digest          text,                        -- hash do inventário relatado
  storage_total_bytes       bigint,
  storage_free_bytes        bigint,
  storage_local_bytes       bigint,                      -- arquivos próprios sem metadados na nuvem
  battery_pct               smallint CHECK (battery_pct BETWEEN 0 AND 100),
  status                    text NOT NULL DEFAULT 'unclaimed'
                            CHECK (status IN ('unclaimed', 'active', 'disabled', 'retired')),
  claimed_at                timestamptz,
  last_seen_at              timestamptz,                 -- última sessão do modo de download relatada pelo app
  created_at                timestamptz NOT NULL DEFAULT now(),
  updated_at                timestamptz NOT NULL DEFAULT now(),
  CHECK (applied_version <= desired_version),
  CHECK (status <> 'active' OR owner_user_id IS NOT NULL)
);
CREATE INDEX devices_owner_idx ON device.devices (owner_user_id);
CREATE TRIGGER devices_updated_at BEFORE UPDATE ON device.devices
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

CREATE TABLE device.settings (
  device_id                    uuid PRIMARY KEY REFERENCES device.devices (id) ON DELETE CASCADE,
  auto_download_mode           boolean NOT NULL DEFAULT true,   -- abre o modo de download sozinho numa rede conhecida
  download_only_when_charging  boolean NOT NULL DEFAULT true,
  download_window_start        time NOT NULL DEFAULT '19:00',
  download_window_end          time NOT NULL DEFAULT '07:00',
  download_idle_timeout_min    smallint NOT NULL DEFAULT 10 CHECK (download_idle_timeout_min BETWEEN 1 AND 120),
  auto_quota_pct               smallint NOT NULL DEFAULT 70 CHECK (auto_quota_pct BETWEEN 0 AND 95),
  max_rotation_pct             smallint NOT NULL DEFAULT 20 CHECK (max_rotation_pct BETWEEN 0 AND 100),  -- por remessa
  podcast_keep_days            smallint NOT NULL DEFAULT 7 CHECK (podcast_keep_days >= 0),
  updated_at                   timestamptz NOT NULL DEFAULT now()
);
CREATE TRIGGER settings_updated_at BEFORE UPDATE ON device.settings
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

CREATE TABLE device.firmware_releases (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  version            text NOT NULL,
  hardware_revision  text NOT NULL,
  channel            text NOT NULL DEFAULT 'stable' CHECK (channel IN ('stable', 'beta')),
  object_key         text NOT NULL,
  size_bytes         bigint NOT NULL CHECK (size_bytes > 0),
  sha256             bytea NOT NULL CHECK (octet_length(sha256) = 32),
  rollout_pct        smallint NOT NULL DEFAULT 0 CHECK (rollout_pct BETWEEN 0 AND 100),
  release_notes      text,
  created_at         timestamptz NOT NULL DEFAULT now(),
  UNIQUE (hardware_revision, version)
);

CREATE TABLE device.firmware_updates (
  device_id   uuid NOT NULL REFERENCES device.devices (id) ON DELETE CASCADE,
  release_id  uuid NOT NULL REFERENCES device.firmware_releases (id),
  status      text NOT NULL CHECK (status IN ('offered', 'downloading', 'transferring', 'installed', 'rolled_back', 'failed')),
  error_code  text,
  updated_at  timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (device_id, release_id)
);

-- =============================================================================
-- library
-- =============================================================================

CREATE TABLE library.podcast_subscriptions (
  user_id       uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  podcast_id    uuid NOT NULL REFERENCES catalog.podcasts (id),
  max_episodes  smallint NOT NULL DEFAULT 3 CHECK (max_episodes BETWEEN 1 AND 50),
  created_at    timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (user_id, podcast_id)
);

CREATE TABLE library.playlists (
  id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id     uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  name        text NOT NULL,
  kind        text NOT NULL CHECK (kind IN ('user', 'smart', 'ai_context')),
  rules       jsonb,                    -- regras de playlists inteligentes, ex.: {"bpm": [150, 180]}
  pinned      boolean NOT NULL DEFAULT false,   -- fixa a playlist inteira nos dispositivos
  created_at  timestamptz NOT NULL DEFAULT now(),
  updated_at  timestamptz NOT NULL DEFAULT now(),
  CHECK (kind = 'user' OR rules IS NOT NULL)
);
CREATE INDEX playlists_user_idx ON library.playlists (user_id);
CREATE TRIGGER playlists_updated_at BEFORE UPDATE ON library.playlists
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

CREATE TABLE library.playlist_items (
  playlist_id    uuid NOT NULL REFERENCES library.playlists (id) ON DELETE CASCADE,
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id),
  position       integer NOT NULL,
  added_at       timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (playlist_id, media_item_id)
);

-- ESTADO DESEJADO: o que a nuvem quer em cada dispositivo (inclui lápides)
CREATE TABLE library.desired_items (
  device_id              uuid NOT NULL REFERENCES device.devices (id) ON DELETE CASCADE,
  media_item_id          uuid NOT NULL REFERENCES catalog.media_items (id),
  origin                 text NOT NULL CHECK (origin IN ('manual', 'ai_auto', 'podcast', 'local', 'playlist')),
  state                  text NOT NULL DEFAULT 'desired'
                         CHECK (state IN ('desired', 'removed_by_user', 'evicted')),
  pinned                 boolean NOT NULL DEFAULT false,
  priority               real NOT NULL DEFAULT 0,     -- maior = mais importante manter
  score                  real,                         -- pontuação da IA (origin = ai_auto)
  reason                 jsonb,                        -- explicação estruturada exibida no app
  recommendation_run_id  uuid,                         -- FK criada na seção taste
  changed_in_version     bigint NOT NULL,              -- versão do estado desejado em que mudou
  last_change_id         uuid,                         -- última ação do usuário aplicada
  created_at             timestamptz NOT NULL DEFAULT now(),
  updated_at             timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (device_id, media_item_id),
  CHECK (NOT (pinned AND state <> 'desired'))       -- lápide não pode estar fixada
);
CREATE INDEX desired_items_version_idx ON library.desired_items (device_id, changed_in_version);
CREATE INDEX desired_items_state_idx ON library.desired_items (device_id, state);
CREATE TRIGGER desired_items_updated_at BEFORE UPDATE ON library.desired_items
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

-- ESTADO REAL: o que o dispositivo relatou ter
CREATE TABLE library.device_inventory (
  device_id         uuid NOT NULL REFERENCES device.devices (id) ON DELETE CASCADE,
  media_item_id     uuid NOT NULL REFERENCES catalog.media_items (id),
  size_bytes        bigint NOT NULL CHECK (size_bytes > 0),
  sha256            bytea,
  profile_code      text REFERENCES catalog.media_profiles (code),
  present_since     timestamptz NOT NULL DEFAULT now(),
  last_reported_at  timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (device_id, media_item_id)
);

-- Ações do usuário/dispositivo com ID idempotente (app online, app via BLE ou API local, botão do dispositivo)
CREATE TABLE library.item_changes (
  change_id      uuid PRIMARY KEY,               -- gerado pelo app ou pelo dispositivo
  device_id      uuid NOT NULL REFERENCES device.devices (id) ON DELETE CASCADE,
  media_item_id  uuid REFERENCES catalog.media_items (id),
  action         text NOT NULL CHECK (action IN ('add', 'remove', 'pin', 'unpin', 'restore')),
  actor          text NOT NULL CHECK (actor IN ('app_cloud', 'app_ble', 'app_lan', 'device_ui', 'assistant', 'system')),
  occurred_at    timestamptz NOT NULL,
  received_at    timestamptz NOT NULL DEFAULT now(),
  applied_at     timestamptz
);
CREATE INDEX item_changes_device_idx ON library.item_changes (device_id, occurred_at);

-- Uma sessão do modo de download, relatada pelo app
CREATE TABLE library.sync_sessions (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  device_id          uuid NOT NULL REFERENCES device.devices (id) ON DELETE CASCADE,
  trigger            text NOT NULL CHECK (trigger IN ('app_user', 'device_button', 'auto_charging')),
  transport          text NOT NULL CHECK (transport IN ('wifi_lan', 'wifi_hotspot', 'wifi_softap')),
  relay_platform     text NOT NULL CHECK (relay_platform IN ('android', 'ios')),
  app_version        text,
  ran_offline        boolean NOT NULL DEFAULT false,   -- feita sem internet no celular e relatada depois
  from_version       bigint NOT NULL,
  to_version         bigint NOT NULL,
  status             text NOT NULL DEFAULT 'started' CHECK (status IN ('started', 'completed', 'partial', 'failed')),
  items_added        integer NOT NULL DEFAULT 0,
  items_removed      integer NOT NULL DEFAULT 0,
  items_failed       integer NOT NULL DEFAULT 0,
  bytes_transferred  bigint NOT NULL DEFAULT 0,
  avg_bytes_per_s    integer CHECK (avg_bytes_per_s >= 0),  -- vazão medida: define o orçamento da próxima remessa
  battery_start_pct  smallint,
  battery_end_pct    smallint,
  error_code         text,
  started_at         timestamptz NOT NULL DEFAULT now(),
  finished_at        timestamptz,
  CHECK (to_version >= from_version)
);
CREATE INDEX sync_sessions_device_idx ON library.sync_sessions (device_id, started_at DESC);

-- =============================================================================
-- taste
-- =============================================================================

CREATE TABLE taste.user_preferences (
  user_id          uuid PRIMARY KEY REFERENCES identity.users (id) ON DELETE CASCADE,
  discovery_level  smallint NOT NULL DEFAULT 30 CHECK (discovery_level BETWEEN 0 AND 100),
  explicit_filter  boolean NOT NULL DEFAULT false,
  quiz_answers     jsonb,
  updated_at       timestamptz NOT NULL DEFAULT now()
);
CREATE TRIGGER user_preferences_updated_at BEFORE UPDATE ON taste.user_preferences
  FOR EACH ROW EXECUTE FUNCTION ops.set_updated_at();

-- Contas externas. 'spotify' só no protótipo: os dados dessa API NÃO são persistidos em
-- taste.signals nem usados por modelos (termos do Spotify) — ver docs/09.
CREATE TABLE taste.linked_accounts (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id            uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  provider           text NOT NULL CHECK (provider IN ('lastfm', 'listenbrainz', 'spotify')),
  external_user_id   text,
  scopes             text[],
  access_token_enc   bytea,          -- criptografado (envelope com KMS)
  refresh_token_enc  bytea,
  token_expires_at   timestamptz,
  status             text NOT NULL DEFAULT 'active' CHECK (status IN ('active', 'error', 'revoked')),
  last_import_at     timestamptz,
  created_at         timestamptz NOT NULL DEFAULT now(),
  UNIQUE (user_id, provider)
);

CREATE TABLE taste.import_jobs (
  id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id            uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  source             text NOT NULL CHECK (source IN ('spotify_export_file', 'lastfm', 'listenbrainz', 'quiz')),
  status             text NOT NULL DEFAULT 'queued' CHECK (status IN ('queued', 'running', 'completed', 'failed')),
  upload_object_key  text,           -- arquivo enviado pelo usuário; apagado após o processamento
  stats              jsonb,
  error              text,
  created_at         timestamptz NOT NULL DEFAULT now(),
  finished_at        timestamptz
);
CREATE INDEX import_jobs_user_idx ON taste.import_jobs (user_id, created_at DESC);

CREATE TABLE taste.signals (
  id                     bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  user_id                uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  source                 text NOT NULL CHECK (source IN ('spotify_export_file', 'lastfm', 'listenbrainz', 'quiz')),
  signal_type            text NOT NULL CHECK (signal_type IN (
                           'listen', 'top_artist', 'top_track', 'loved_track', 'quiz_artist', 'quiz_genre')),
  artist_name            text,
  track_title            text,
  artist_id              uuid REFERENCES catalog.artists (id),       -- quando resolvido
  media_item_id          uuid REFERENCES catalog.media_items (id),   -- quando existe no catálogo
  musicbrainz_artist_id  uuid,
  weight                 real NOT NULL DEFAULT 1,
  observed_at            timestamptz NOT NULL,
  expires_at             timestamptz,                                -- retenção
  CHECK (artist_name IS NOT NULL OR track_title IS NOT NULL OR artist_id IS NOT NULL)
);
CREATE INDEX signals_user_idx ON taste.signals (user_id, observed_at DESC);
CREATE INDEX signals_expiry_idx ON taste.signals (expires_at) WHERE expires_at IS NOT NULL;

CREATE TABLE taste.item_feedback (
  user_id        uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id),
  feedback       text NOT NULL CHECK (feedback IN ('like', 'dislike', 'block')),
  source         text NOT NULL CHECK (source IN ('device', 'app', 'assistant')),
  created_at     timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (user_id, media_item_id)
);

CREATE TABLE taste.artist_rules (
  user_id     uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  artist_id   uuid NOT NULL REFERENCES catalog.artists (id),
  rule        text NOT NULL CHECK (rule IN ('favorite', 'block')),
  created_at  timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (user_id, artist_id)
);

-- Agregados de uso (alimentados pela telemetria)
CREATE TABLE taste.item_stats (
  user_id           uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  media_item_id     uuid NOT NULL REFERENCES catalog.media_items (id),
  play_count        integer NOT NULL DEFAULT 0,
  complete_count    integer NOT NULL DEFAULT 0,
  early_skip_count  integer NOT NULL DEFAULT 0,   -- pulos nos primeiros 30 s
  listened_ms       bigint NOT NULL DEFAULT 0,
  last_played_at    timestamptz,
  affinity          real NOT NULL DEFAULT 0,      -- afinidade com decaimento no tempo
  updated_at        timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (user_id, media_item_id)
);

CREATE TABLE taste.profiles (
  user_id            uuid PRIMARY KEY REFERENCES identity.users (id) ON DELETE CASCADE,
  version            integer NOT NULL DEFAULT 1,
  model              text NOT NULL,          -- modelo de embedding usado nos centróides
  centroid           vector(512),            -- gosto geral
  negative_centroid  vector(512),            -- o que a pessoa costuma pular ou rejeitar
  top_genres         jsonb,                  -- ex.: [{"tag": "indie rock", "w": 0.31}]
  top_artists        jsonb,
  computed_at        timestamptz NOT NULL DEFAULT now()
);

-- "Modos" de gosto (ex.: treino, foco, relaxar), obtidos por agrupamento
CREATE TABLE taste.profile_clusters (
  user_id     uuid NOT NULL REFERENCES taste.profiles (user_id) ON DELETE CASCADE,
  cluster_no  smallint NOT NULL,
  label       text,
  centroid    vector(512) NOT NULL,
  weight      real NOT NULL CHECK (weight BETWEEN 0 AND 1),
  PRIMARY KEY (user_id, cluster_no)
);

CREATE TABLE taste.recommendation_runs (
  id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id           uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  device_id         uuid REFERENCES device.devices (id) ON DELETE CASCADE,
  kind              text NOT NULL CHECK (kind IN ('auto_sync', 'preview', 'assistant', 'context_playlist')),
  model_version     text NOT NULL,
  params            jsonb NOT NULL,          -- pesos, cota, nível de descoberta usados
  candidates_count  integer,
  selected_count    integer,
  selected_bytes    bigint,
  started_at        timestamptz NOT NULL DEFAULT now(),
  finished_at       timestamptz
);
CREATE INDEX recommendation_runs_device_idx ON taste.recommendation_runs (device_id, started_at DESC);

CREATE TABLE taste.recommendation_items (
  run_id         uuid NOT NULL REFERENCES taste.recommendation_runs (id) ON DELETE CASCADE,
  media_item_id  uuid NOT NULL REFERENCES catalog.media_items (id),
  rank           integer NOT NULL,
  score          real NOT NULL,
  selected       boolean NOT NULL,
  reasons        jsonb NOT NULL,     -- ex.: [{"type": "similar_to", "media_item_id": "…"}]
  PRIMARY KEY (run_id, media_item_id)
);

ALTER TABLE library.desired_items
  ADD CONSTRAINT desired_items_recommendation_run_fk
  FOREIGN KEY (recommendation_run_id) REFERENCES taste.recommendation_runs (id) ON DELETE SET NULL;

CREATE TABLE taste.assistant_requests (
  id             uuid PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id        uuid NOT NULL REFERENCES identity.users (id) ON DELETE CASCADE,
  device_id      uuid REFERENCES device.devices (id) ON DELETE SET NULL,
  prompt_text    text NOT NULL,
  intent         jsonb,            -- saída estruturada do LLM, já validada
  llm_model      text,
  input_tokens   integer,
  output_tokens  integer,
  run_id         uuid REFERENCES taste.recommendation_runs (id) ON DELETE SET NULL,
  status         text NOT NULL DEFAULT 'parsed'
                 CHECK (status IN ('parsed', 'previewed', 'confirmed', 'rejected', 'failed')),
  created_at     timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX assistant_requests_user_idx ON taste.assistant_requests (user_id, created_at DESC);

-- =============================================================================
-- telemetry (alto volume: particionado por mês, sem FKs, retenção por partição)
-- Os eventos são gravados no dispositivo e repassados pelo app.
-- =============================================================================

CREATE TABLE telemetry.playback_events (
  device_id      uuid NOT NULL,
  device_seq     bigint NOT NULL,          -- contador monotônico do dispositivo (idempotência)
  occurred_at    timestamptz NOT NULL,
  user_id        uuid NOT NULL,
  media_item_id  uuid,                     -- nulo para arquivo próprio sem consentimento de metadados
  event_type     text NOT NULL CHECK (event_type IN ('play_start', 'play_end', 'skip', 'like', 'pause', 'resume', 'seek')),
  position_ms    integer,
  listened_ms    integer,
  context        text,                     -- ex.: 'shuffle', 'playlist:<id>', 'workout'
  boot_id        integer,                  -- ajuda a corrigir eventos gravados antes do relógio sincronizar
  received_at    timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (device_id, device_seq, occurred_at)
) PARTITION BY RANGE (occurred_at);

CREATE TABLE telemetry.playback_events_2026_10 PARTITION OF telemetry.playback_events
  FOR VALUES FROM ('2026-10-01') TO ('2026-11-01');
CREATE TABLE telemetry.playback_events_2026_11 PARTITION OF telemetry.playback_events
  FOR VALUES FROM ('2026-11-01') TO ('2026-12-01');
-- Recebe eventos com data fora das partições (ex.: relógio do dispositivo ainda não sincronizado)
CREATE TABLE telemetry.playback_events_default PARTITION OF telemetry.playback_events DEFAULT;
CREATE INDEX playback_events_user_idx ON telemetry.playback_events (user_id, occurred_at);

CREATE TABLE telemetry.device_health (
  device_id           uuid NOT NULL,
  reported_at         timestamptz NOT NULL,
  battery_pct         smallint,
  battery_cycles      integer,
  storage_free_bytes  bigint,
  firmware_version    text,
  uptime_s            integer,
  error_counters      jsonb,
  PRIMARY KEY (device_id, reported_at)
) PARTITION BY RANGE (reported_at);
CREATE TABLE telemetry.device_health_default PARTITION OF telemetry.device_health DEFAULT;

-- =============================================================================
-- ops
-- =============================================================================

-- Padrão outbox: o evento é gravado na mesma transação da mudança e publicado depois na fila
CREATE TABLE ops.outbox_events (
  id              bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  aggregate_type  text NOT NULL,          -- ex.: 'device', 'user'
  aggregate_id    uuid NOT NULL,
  event_type      text NOT NULL,          -- ex.: 'sync.manifest_changed'
  payload         jsonb NOT NULL,
  created_at      timestamptz NOT NULL DEFAULT now(),
  published_at    timestamptz
);
CREATE INDEX outbox_unpublished_idx ON ops.outbox_events (id) WHERE published_at IS NULL;

CREATE TABLE ops.audit_log (
  id           bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  actor_type   text NOT NULL CHECK (actor_type IN ('user', 'device', 'admin', 'system')),
  actor_ref    text NOT NULL,       -- ID, ou hash depois da exclusão da conta (pseudonimização)
  action       text NOT NULL,       -- ex.: 'privacy.export_requested', 'device.claimed'
  target_type  text,
  target_ref   text,
  metadata     jsonb,
  created_at   timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX audit_log_created_idx ON ops.audit_log (created_at);

-- =============================================================================
-- Dados de referência
-- =============================================================================

INSERT INTO catalog.media_profiles (code, codec, bitrate_kbps, sample_rate_hz, channels) VALUES
  ('mp3-192-44k', 'mp3', 192, 44100, 2),
  ('aac-160-44k', 'aac', 160, 44100, 2);

-- ATENÇÃO: valores iniciais a CONFIRMAR nos termos de cada provedor antes do uso real.
--   jamendo: API gratuita só para uso não comercial; cada faixa tem a própria licença CC.
--   podcast_rss: o app baixa direto do publicador (sem re-hospedar) e envia ao dispositivo.
--   librivox: domínio público nos EUA; conferir a situação da obra no Brasil (vida do autor + 70 anos).
INSERT INTO catalog.content_providers
  (code, name, kind, allows_offline, allows_commercial, rehost_allowed, terms_url) VALUES
  ('jamendo',     'Jamendo',               'open_catalog', true, false, true,  'https://devportal.jamendo.com/api_terms_of_use'),
  ('podcast_rss', 'Podcasts (RSS)',        'podcast',      true, false, false, NULL),
  ('librivox',    'LibriVox',              'audiobook',    true, true,  true,  NULL),
  ('user_local',  'Arquivos do usuário',   'user_files',   true, false, false, NULL);
