-- =============================================================================
-- SoundWatch (PISH) — modelo do banco em MySQL 8.0
--
-- Versão MySQL do esquema de referência (schema.sql), feita para o diagrama EER
-- (MySQL Workbench) e para a apresentação. Validada num MySQL 8.0 real.
-- O banco da nuvem continua sendo o PostgreSQL 16 + pgvector: o MySQL 8.0 não
-- tem tipo vetor nem índice de similaridade, que a IA usa (ver docs/07).
--
-- Diferenças em relação ao schema.sql:
--   * um único database `soundwatch`; o módulo de cada tabela fica no COMMENT;
--   * device.settings -> device_settings; taste.profiles -> taste_profiles;
--     taste.profile_clusters -> taste_profile_clusters;
--   * UUID em CHAR(36) com DEFAULT (UUID());
--   * "enums" como VARCHAR + CHECK (mesma decisão do schema.sql);
--   * embeddings vector(512) viram BLOB (512 x float32), sem índice HNSW;
--   * índices de trigramas viram FULLTEXT; índices parciais viram índices comuns;
--   * updated_at com ON UPDATE CURRENT_TIMESTAMP (dispensa os gatilhos);
--   * telemetria particionada por RANGE COLUMNS.
--
-- Para ver o diagrama no MySQL Workbench:
--   File > Import > Reverse Engineer MySQL Create Script… (marque "Place imported
--   objects on a diagram") ou rode o script e use Database > Reverse Engineer.
-- =============================================================================

CREATE DATABASE IF NOT EXISTS soundwatch
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_0900_ai_ci;
USE soundwatch;

-- =============================================================================
-- identity
-- =============================================================================

CREATE TABLE users (
  id                     CHAR(36)     NOT NULL DEFAULT (UUID()),
  auth_subject           VARCHAR(255) NOT NULL,                        -- ID do usuário no provedor de identidade
  email                  VARCHAR(255) NOT NULL,                        -- collation _ci: sem diferenciar maiúsculas
  display_name           VARCHAR(120) NULL,
  is_minor               BOOLEAN      NOT NULL DEFAULT FALSE,          -- conta infantil (LGPD, art. 14)
  guardian_user_id       CHAR(36)     NULL,
  locale                 VARCHAR(10)  NOT NULL DEFAULT 'pt-BR',
  timezone               VARCHAR(40)  NOT NULL DEFAULT 'America/Sao_Paulo',
  status                 VARCHAR(20)  NOT NULL DEFAULT 'active',
  deletion_requested_at  DATETIME(3)  NULL,
  created_at             DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  updated_at             DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_users_auth_subject (auth_subject),
  UNIQUE KEY uq_users_email (email),
  KEY ix_users_guardian (guardian_user_id),
  CONSTRAINT fk_users_guardian FOREIGN KEY (guardian_user_id) REFERENCES users (id),
  CONSTRAINT ck_users_status CHECK (status IN ('active', 'deletion_requested')),
  CONSTRAINT ck_users_minor CHECK (NOT is_minor OR guardian_user_id IS NOT NULL)
) ENGINE=InnoDB COMMENT='[identity] Contas dos usuários';

-- Histórico append-only: o consentimento vigente é a linha mais recente por finalidade
CREATE TABLE consents (
  id              CHAR(36)    NOT NULL DEFAULT (UUID()),
  user_id         CHAR(36)    NOT NULL,
  purpose         VARCHAR(30) NOT NULL,
  policy_version  VARCHAR(20) NOT NULL,
  granted         BOOLEAN     NOT NULL,
  channel         VARCHAR(10) NOT NULL,
  created_at      DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  KEY ix_consents_user_purpose (user_id, purpose, created_at DESC),
  CONSTRAINT fk_consents_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_consents_purpose CHECK (purpose IN (
    'terms', 'privacy_policy', 'personalization', 'telemetry',
    'third_party_import', 'local_files_metadata', 'marketing', 'guardian_consent')),
  CONSTRAINT ck_consents_channel CHECK (channel IN ('app', 'web', 'support'))
) ENGINE=InnoDB COMMENT='[identity] Consentimentos (LGPD)';

CREATE TABLE push_tokens (
  id            CHAR(36)     NOT NULL DEFAULT (UUID()),
  user_id       CHAR(36)     NOT NULL,
  platform      VARCHAR(10)  NOT NULL,
  token         VARCHAR(255) NOT NULL,
  app_version   VARCHAR(20)  NULL,
  created_at    DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  last_seen_at  DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_push_tokens_token (token),
  KEY ix_push_tokens_user (user_id),
  CONSTRAINT fk_push_tokens_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_push_tokens_platform CHECK (platform IN ('android', 'ios'))
) ENGINE=InnoDB COMMENT='[identity] Tokens de notificação';

CREATE TABLE privacy_requests (
  id                 CHAR(36)     NOT NULL DEFAULT (UUID()),
  user_id            CHAR(36)     NOT NULL,
  kind               VARCHAR(12)  NOT NULL,
  status             VARCHAR(12)  NOT NULL DEFAULT 'pending',
  result_object_key  VARCHAR(512) NULL,                                -- exportação no armazenamento (expira em 7 dias)
  requested_at       DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  completed_at       DATETIME(3)  NULL,
  PRIMARY KEY (id),
  KEY ix_privacy_requests_user (user_id, requested_at DESC),
  CONSTRAINT fk_privacy_requests_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_privacy_requests_kind CHECK (kind IN ('access', 'export', 'correction', 'deletion')),
  CONSTRAINT ck_privacy_requests_status CHECK (status IN ('pending', 'processing', 'completed', 'rejected'))
) ENGINE=InnoDB COMMENT='[identity] Pedidos de privacidade (LGPD)';

-- =============================================================================
-- catalog
-- =============================================================================

-- Perfis de arquivo entregues aos dispositivos (a nuvem transcodifica para eles)
CREATE TABLE media_profiles (
  code            VARCHAR(20) NOT NULL,                                -- ex.: 'mp3-192-44k'
  codec           VARCHAR(10) NOT NULL,
  bitrate_kbps    SMALLINT    NOT NULL,
  sample_rate_hz  INT         NOT NULL,
  channels        SMALLINT    NOT NULL DEFAULT 2,
  PRIMARY KEY (code),
  CONSTRAINT ck_media_profiles_codec CHECK (codec IN ('mp3', 'aac', 'opus', 'flac')),
  CONSTRAINT ck_media_profiles_bitrate CHECK (bitrate_kbps > 0),
  CONSTRAINT ck_media_profiles_rate CHECK (sample_rate_hz > 0),
  CONSTRAINT ck_media_profiles_channels CHECK (channels IN (1, 2))
) ENGINE=InnoDB COMMENT='[catalog] Perfis de arquivo de áudio';

CREATE TABLE content_providers (
  code               VARCHAR(30)  NOT NULL,                            -- 'jamendo', 'podcast_rss', 'librivox', 'user_local'
  name               VARCHAR(100) NOT NULL,
  kind               VARCHAR(20)  NOT NULL,
  allows_offline     BOOLEAN      NOT NULL,
  allows_commercial  BOOLEAN      NOT NULL,
  rehost_allowed     BOOLEAN      NOT NULL,                            -- pode ser servido pela nossa CDN?
  terms_url          VARCHAR(512) NULL,
  active             BOOLEAN      NOT NULL DEFAULT TRUE,
  PRIMARY KEY (code),
  CONSTRAINT ck_content_providers_kind CHECK (kind IN ('open_catalog', 'podcast', 'audiobook', 'user_files', 'licensed'))
) ENGINE=InnoDB COMMENT='[catalog] Provedores de conteúdo';

CREATE TABLE artists (
  id              CHAR(36)     NOT NULL DEFAULT (UUID()),
  name            VARCHAR(255) NOT NULL,
  sort_name       VARCHAR(255) NULL,
  musicbrainz_id  CHAR(36)     NULL,
  country         CHAR(2)      NULL,
  created_at      DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_artists_musicbrainz (musicbrainz_id),
  FULLTEXT KEY ft_artists_name (name)
) ENGINE=InnoDB COMMENT='[catalog] Artistas';

CREATE TABLE albums (
  id                      CHAR(36)     NOT NULL DEFAULT (UUID()),
  title                   VARCHAR(255) NOT NULL,
  primary_artist_id       CHAR(36)     NULL,
  release_date            DATE         NULL,
  musicbrainz_release_id  CHAR(36)     NULL,
  cover_object_key        VARCHAR(512) NULL,
  PRIMARY KEY (id),
  KEY ix_albums_artist (primary_artist_id),
  CONSTRAINT fk_albums_artist FOREIGN KEY (primary_artist_id) REFERENCES artists (id)
) ENGINE=InnoDB COMMENT='[catalog] Álbuns';

CREATE TABLE podcasts (
  id                  CHAR(36)     NOT NULL DEFAULT (UUID()),
  feed_url            VARCHAR(512) NOT NULL,
  title               VARCHAR(255) NOT NULL,
  author              VARCHAR(255) NULL,
  language            VARCHAR(10)  NULL,
  image_url           VARCHAR(512) NULL,
  podcastindex_id     BIGINT       NULL,
  explicit            BOOLEAN      NOT NULL DEFAULT FALSE,
  http_etag           VARCHAR(255) NULL,                               -- para GET condicional do feed
  http_last_modified  VARCHAR(64)  NULL,
  last_polled_at      DATETIME(3)  NULL,
  poll_error_count    SMALLINT     NOT NULL DEFAULT 0,
  created_at          DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_podcasts_feed_url (feed_url),
  UNIQUE KEY uq_podcasts_podcastindex (podcastindex_id)
) ENGINE=InnoDB COMMENT='[catalog] Podcasts';

-- Tudo o que o dispositivo pode tocar é um "item de mídia" (herança em tabela única)
CREATE TABLE media_items (
  id                        CHAR(36)     NOT NULL DEFAULT (UUID()),
  kind                      VARCHAR(20)  NOT NULL,
  title                     VARCHAR(255) NOT NULL,
  duration_ms               INT          NULL,
  language                  VARCHAR(10)  NULL,
  explicit                  BOOLEAN      NOT NULL DEFAULT FALSE,
  release_date              DATE         NULL,
  album_id                  CHAR(36)     NULL,                         -- música
  isrc                      CHAR(12)     NULL,
  musicbrainz_recording_id  CHAR(36)     NULL,
  podcast_id                CHAR(36)     NULL,                         -- podcast
  episode_guid              VARCHAR(255) NULL,
  owner_user_id             CHAR(36)     NULL,                         -- arquivo próprio (só com consentimento)
  status                    VARCHAR(12)  NOT NULL DEFAULT 'processing',
  created_at                DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  updated_at                DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_media_items_episode (podcast_id, episode_guid),
  KEY ix_media_items_album (album_id),
  KEY ix_media_items_isrc (isrc),
  KEY ix_media_items_owner (owner_user_id),
  KEY ix_media_items_podcast (podcast_id, release_date DESC),
  FULLTEXT KEY ft_media_items_title (title),
  CONSTRAINT fk_media_items_album FOREIGN KEY (album_id) REFERENCES albums (id),
  CONSTRAINT fk_media_items_podcast FOREIGN KEY (podcast_id) REFERENCES podcasts (id),
  CONSTRAINT fk_media_items_owner FOREIGN KEY (owner_user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_media_items_kind CHECK (kind IN ('music_track', 'podcast_episode', 'audiobook_chapter')),
  CONSTRAINT ck_media_items_duration CHECK (duration_ms > 0),
  CONSTRAINT ck_media_items_status CHECK (status IN ('processing', 'active', 'unavailable', 'removed')),
  CONSTRAINT ck_media_items_episode CHECK (kind <> 'podcast_episode' OR (podcast_id IS NOT NULL AND episode_guid IS NOT NULL))
) ENGINE=InnoDB COMMENT='[catalog] Músicas, episódios e capítulos';

CREATE TABLE media_item_artists (
  media_item_id  CHAR(36)    NOT NULL,
  artist_id      CHAR(36)    NOT NULL,
  role           VARCHAR(10) NOT NULL DEFAULT 'primary',
  position       SMALLINT    NOT NULL DEFAULT 0,
  PRIMARY KEY (media_item_id, artist_id, role),
  KEY ix_media_item_artists_artist (artist_id),
  CONSTRAINT fk_media_item_artists_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE,
  CONSTRAINT fk_media_item_artists_artist FOREIGN KEY (artist_id) REFERENCES artists (id),
  CONSTRAINT ck_media_item_artists_role CHECK (role IN ('primary', 'featured', 'composer'))
) ENGINE=InnoDB COMMENT='[catalog] Artistas de cada item';

-- De onde o item veio e sob qual licença (um item pode ter mais de uma origem)
CREATE TABLE media_sources (
  id                 CHAR(36)      NOT NULL DEFAULT (UUID()),
  media_item_id      CHAR(36)      NOT NULL,
  provider_code      VARCHAR(30)   NOT NULL,
  external_id        VARCHAR(255)  NOT NULL,
  source_url         VARCHAR(1024) NULL,                               -- ex.: arquivo do episódio no feed
  expected_size      BIGINT        NULL,
  license_code       VARCHAR(40)   NULL,                               -- ex.: 'CC-BY-SA-4.0'
  license_url        VARCHAR(512)  NULL,
  attribution_text   TEXT          NULL,
  allows_commercial  BOOLEAN       NULL,
  available          BOOLEAN       NOT NULL DEFAULT TRUE,
  last_checked_at    DATETIME(3)   NULL,
  PRIMARY KEY (id),
  UNIQUE KEY uq_media_sources_external (provider_code, external_id),
  KEY ix_media_sources_item (media_item_id),
  CONSTRAINT fk_media_sources_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE,
  CONSTRAINT fk_media_sources_provider FOREIGN KEY (provider_code) REFERENCES content_providers (code)
) ENGINE=InnoDB COMMENT='[catalog] Origem e licença';

-- Arquivos transcodificados guardados no armazenamento de objetos (um por perfil)
CREATE TABLE media_files (
  id             CHAR(36)     NOT NULL DEFAULT (UUID()),
  media_item_id  CHAR(36)     NOT NULL,
  profile_code   VARCHAR(20)  NOT NULL,
  object_key     VARCHAR(512) NOT NULL,
  size_bytes     BIGINT       NOT NULL,
  sha256         BINARY(32)   NOT NULL,
  loudness_lufs  FLOAT        NULL,                                    -- loudness integrada (EBU R128)
  gain_db        FLOAT        NULL,                                    -- ganho aplicado pelo dispositivo
  created_at     DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_media_files_object_key (object_key),
  UNIQUE KEY uq_media_files_item_profile (media_item_id, profile_code),
  KEY ix_media_files_profile (profile_code),
  CONSTRAINT fk_media_files_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE,
  CONSTRAINT fk_media_files_profile FOREIGN KEY (profile_code) REFERENCES media_profiles (code),
  CONSTRAINT ck_media_files_size CHECK (size_bytes > 0)
) ENGINE=InnoDB COMMENT='[catalog] Arquivos transcodificados';

-- Características calculadas a partir do áudio (ex.: Essentia), NÃO vindas do Spotify
CREATE TABLE audio_features (
  media_item_id     CHAR(36)    NOT NULL,
  bpm               FLOAT       NULL,
  musical_key       VARCHAR(20) NULL,                                  -- ex.: 'A minor'
  energy            FLOAT       NULL,
  danceability      FLOAT       NULL,
  valence           FLOAT       NULL,                                  -- humor positivo x negativo
  instrumentalness  FLOAT       NULL,
  model_version     VARCHAR(40) NOT NULL,
  computed_at       DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (media_item_id),
  KEY ix_audio_features_bpm (bpm),
  CONSTRAINT fk_audio_features_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE,
  CONSTRAINT ck_audio_features_bpm CHECK (bpm > 0),
  CONSTRAINT ck_audio_features_energy CHECK (energy BETWEEN 0 AND 1),
  CONSTRAINT ck_audio_features_danceability CHECK (danceability BETWEEN 0 AND 1),
  CONSTRAINT ck_audio_features_valence CHECK (valence BETWEEN 0 AND 1),
  CONSTRAINT ck_audio_features_instrumentalness CHECK (instrumentalness BETWEEN 0 AND 1)
) ENGINE=InnoDB COMMENT='[catalog] Características do áudio';

-- Embeddings de áudio (ex.: CLAP, 512 dimensões). No PostgreSQL: vector(512) + índice HNSW.
CREATE TABLE media_embeddings (
  media_item_id  CHAR(36)    NOT NULL,
  model          VARCHAR(40) NOT NULL,                                 -- ex.: 'clap-v1'
  embedding      BLOB        NOT NULL COMMENT '512 x float32',
  created_at     DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (media_item_id, model),
  CONSTRAINT fk_media_embeddings_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[catalog] Embeddings de áudio';

CREATE TABLE tags (
  id    INT          NOT NULL AUTO_INCREMENT,
  name  VARCHAR(100) NOT NULL,
  kind  VARCHAR(12)  NOT NULL,                                         -- gênero, humor, atividade…
  PRIMARY KEY (id),
  UNIQUE KEY uq_tags_kind_name (kind, name),
  CONSTRAINT ck_tags_kind CHECK (kind IN ('genre', 'mood', 'activity', 'instrument', 'other'))
) ENGINE=InnoDB COMMENT='[catalog] Gêneros e outras etiquetas';

CREATE TABLE media_item_tags (
  media_item_id  CHAR(36)    NOT NULL,
  tag_id         INT         NOT NULL,
  source         VARCHAR(12) NOT NULL,
  weight         FLOAT       NOT NULL DEFAULT 1,
  PRIMARY KEY (media_item_id, tag_id, source),
  KEY ix_media_item_tags_tag (tag_id),
  CONSTRAINT fk_media_item_tags_item FOREIGN KEY (media_item_id) REFERENCES media_items (id) ON DELETE CASCADE,
  CONSTRAINT fk_media_item_tags_tag FOREIGN KEY (tag_id) REFERENCES tags (id),
  CONSTRAINT ck_media_item_tags_source CHECK (source IN ('provider', 'audio_model', 'musicbrainz', 'lastfm', 'editorial')),
  CONSTRAINT ck_media_item_tags_weight CHECK (weight BETWEEN 0 AND 1)
) ENGINE=InnoDB COMMENT='[catalog] Etiquetas de cada item';

-- =============================================================================
-- device
-- =============================================================================

CREATE TABLE devices (
  id                   CHAR(36)       NOT NULL DEFAULT (UUID()),
  serial_number        VARCHAR(40)    NOT NULL,
  hardware_revision    VARCHAR(20)    NOT NULL,
  factory_public_key   VARBINARY(128) NOT NULL,                        -- prova de posse no claim
  owner_user_id        CHAR(36)       NULL,
  name                 VARCHAR(60)    NULL,
  media_profile        VARCHAR(20)    NOT NULL,
  firmware_version     VARCHAR(20)    NULL,
  desired_version      BIGINT         NOT NULL DEFAULT 0,              -- versão atual do estado desejado
  applied_version      BIGINT         NOT NULL DEFAULT 0,              -- última versão aplicada no dispositivo
  inventory_digest     VARCHAR(64)    NULL,                            -- hash do inventário relatado
  storage_total_bytes  BIGINT         NULL,
  storage_free_bytes   BIGINT         NULL,
  storage_local_bytes  BIGINT         NULL,                            -- arquivos próprios sem metadados na nuvem
  battery_pct          SMALLINT       NULL,
  status               VARCHAR(12)    NOT NULL DEFAULT 'unclaimed',
  claimed_at           DATETIME(3)    NULL,
  last_seen_at         DATETIME(3)    NULL,                            -- último modo de download relatado pelo app
  created_at           DATETIME(3)    NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  updated_at           DATETIME(3)    NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_devices_serial (serial_number),
  KEY ix_devices_owner (owner_user_id),
  KEY ix_devices_media_profile (media_profile),
  CONSTRAINT fk_devices_owner FOREIGN KEY (owner_user_id) REFERENCES users (id) ON DELETE SET NULL,
  CONSTRAINT fk_devices_media_profile FOREIGN KEY (media_profile) REFERENCES media_profiles (code),
  CONSTRAINT ck_devices_battery CHECK (battery_pct BETWEEN 0 AND 100),
  CONSTRAINT ck_devices_status CHECK (status IN ('unclaimed', 'active', 'disabled', 'retired')),
  CONSTRAINT ck_devices_versions CHECK (applied_version <= desired_version)
  -- "status = 'active' exige dono" fica na aplicação: o MySQL não aceita CHECK em coluna
  -- que tem ação referencial (owner_user_id usa ON DELETE SET NULL)
) ENGINE=InnoDB COMMENT='[device] Pulseiras';

CREATE TABLE device_settings (
  device_id                    CHAR(36)    NOT NULL,
  auto_download_mode           BOOLEAN     NOT NULL DEFAULT TRUE,      -- abre o modo de download numa rede conhecida
  download_only_when_charging  BOOLEAN     NOT NULL DEFAULT TRUE,
  download_window_start        TIME        NOT NULL DEFAULT '19:00:00',
  download_window_end          TIME        NOT NULL DEFAULT '07:00:00',
  download_idle_timeout_min    SMALLINT    NOT NULL DEFAULT 10,
  auto_quota_pct               SMALLINT    NOT NULL DEFAULT 70,
  max_rotation_pct             SMALLINT    NOT NULL DEFAULT 20,        -- por remessa
  podcast_keep_days            SMALLINT    NOT NULL DEFAULT 7,
  updated_at                   DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (device_id),
  CONSTRAINT fk_device_settings_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT ck_device_settings_idle CHECK (download_idle_timeout_min BETWEEN 1 AND 120),
  CONSTRAINT ck_device_settings_quota CHECK (auto_quota_pct BETWEEN 0 AND 95),
  CONSTRAINT ck_device_settings_rotation CHECK (max_rotation_pct BETWEEN 0 AND 100),
  CONSTRAINT ck_device_settings_podcast CHECK (podcast_keep_days >= 0)
) ENGINE=InnoDB COMMENT='[device] Configurações da pulseira';

CREATE TABLE firmware_releases (
  id                 CHAR(36)     NOT NULL DEFAULT (UUID()),
  version            VARCHAR(20)  NOT NULL,
  hardware_revision  VARCHAR(20)  NOT NULL,
  channel            VARCHAR(10)  NOT NULL DEFAULT 'stable',
  object_key         VARCHAR(512) NOT NULL,
  size_bytes         BIGINT       NOT NULL,
  sha256             BINARY(32)   NOT NULL,
  rollout_pct        SMALLINT     NOT NULL DEFAULT 0,
  release_notes      TEXT         NULL,
  created_at         DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_firmware_releases_hw_version (hardware_revision, version),
  CONSTRAINT ck_firmware_releases_channel CHECK (channel IN ('stable', 'beta')),
  CONSTRAINT ck_firmware_releases_size CHECK (size_bytes > 0),
  CONSTRAINT ck_firmware_releases_rollout CHECK (rollout_pct BETWEEN 0 AND 100)
) ENGINE=InnoDB COMMENT='[device] Versões de firmware';

CREATE TABLE firmware_updates (
  device_id   CHAR(36)    NOT NULL,
  release_id  CHAR(36)    NOT NULL,
  status      VARCHAR(14) NOT NULL,
  error_code  VARCHAR(40) NULL,
  updated_at  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (device_id, release_id),
  KEY ix_firmware_updates_release (release_id),
  CONSTRAINT fk_firmware_updates_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT fk_firmware_updates_release FOREIGN KEY (release_id) REFERENCES firmware_releases (id),
  CONSTRAINT ck_firmware_updates_status CHECK (status IN (
    'offered', 'downloading', 'transferring', 'installed', 'rolled_back', 'failed'))
) ENGINE=InnoDB COMMENT='[device] Atualizações de firmware';

-- =============================================================================
-- library
-- =============================================================================

CREATE TABLE podcast_subscriptions (
  user_id       CHAR(36)    NOT NULL,
  podcast_id    CHAR(36)    NOT NULL,
  max_episodes  SMALLINT    NOT NULL DEFAULT 3,
  created_at    DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id, podcast_id),
  KEY ix_podcast_subscriptions_podcast (podcast_id),
  CONSTRAINT fk_podcast_subscriptions_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_podcast_subscriptions_podcast FOREIGN KEY (podcast_id) REFERENCES podcasts (id),
  CONSTRAINT ck_podcast_subscriptions_max CHECK (max_episodes BETWEEN 1 AND 50)
) ENGINE=InnoDB COMMENT='[library] Assinaturas de podcast';

CREATE TABLE playlists (
  id          CHAR(36)     NOT NULL DEFAULT (UUID()),
  user_id     CHAR(36)     NOT NULL,
  name        VARCHAR(120) NOT NULL,
  kind        VARCHAR(12)  NOT NULL,
  rules       JSON         NULL,                                       -- regras das playlists inteligentes
  pinned      BOOLEAN      NOT NULL DEFAULT FALSE,                     -- fixa a playlist inteira nos dispositivos
  created_at  DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  updated_at  DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  KEY ix_playlists_user (user_id),
  CONSTRAINT fk_playlists_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_playlists_kind CHECK (kind IN ('user', 'smart', 'ai_context')),
  CONSTRAINT ck_playlists_rules CHECK (kind = 'user' OR rules IS NOT NULL)
) ENGINE=InnoDB COMMENT='[library] Playlists';

CREATE TABLE playlist_items (
  playlist_id    CHAR(36)    NOT NULL,
  media_item_id  CHAR(36)    NOT NULL,
  position       INT         NOT NULL,
  added_at       DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (playlist_id, media_item_id),
  KEY ix_playlist_items_item (media_item_id),
  CONSTRAINT fk_playlist_items_playlist FOREIGN KEY (playlist_id) REFERENCES playlists (id) ON DELETE CASCADE,
  CONSTRAINT fk_playlist_items_item FOREIGN KEY (media_item_id) REFERENCES media_items (id)
) ENGINE=InnoDB COMMENT='[library] Músicas de cada playlist';

-- ESTADO DESEJADO: o que a nuvem quer em cada dispositivo (inclui lápides)
CREATE TABLE desired_items (
  device_id              CHAR(36)    NOT NULL,
  media_item_id          CHAR(36)    NOT NULL,
  origin                 VARCHAR(10) NOT NULL,
  state                  VARCHAR(16) NOT NULL DEFAULT 'desired',
  pinned                 BOOLEAN     NOT NULL DEFAULT FALSE,
  priority               FLOAT       NOT NULL DEFAULT 0,               -- maior = mais importante manter
  score                  FLOAT       NULL,                             -- pontuação da IA (origin = ai_auto)
  reason                 JSON        NULL,                             -- explicação exibida no app
  recommendation_run_id  CHAR(36)    NULL,                             -- FK criada depois de recommendation_runs
  changed_in_version     BIGINT      NOT NULL,
  last_change_id         CHAR(36)    NULL,
  created_at             DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  updated_at             DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (device_id, media_item_id),
  KEY ix_desired_items_version (device_id, changed_in_version),
  KEY ix_desired_items_state (device_id, state),
  KEY ix_desired_items_item (media_item_id),
  KEY ix_desired_items_run (recommendation_run_id),
  CONSTRAINT fk_desired_items_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT fk_desired_items_item FOREIGN KEY (media_item_id) REFERENCES media_items (id),
  CONSTRAINT ck_desired_items_origin CHECK (origin IN ('manual', 'ai_auto', 'podcast', 'local', 'playlist')),
  CONSTRAINT ck_desired_items_state CHECK (state IN ('desired', 'removed_by_user', 'evicted')),
  CONSTRAINT ck_desired_items_pinned CHECK (NOT (pinned AND state <> 'desired'))  -- lápide não pode estar fixada
) ENGINE=InnoDB COMMENT='[library] Estado desejado de cada pulseira';

-- ESTADO REAL: o que o dispositivo relatou ter
CREATE TABLE device_inventory (
  device_id         CHAR(36)    NOT NULL,
  media_item_id     CHAR(36)    NOT NULL,
  size_bytes        BIGINT      NOT NULL,
  sha256            BINARY(32)  NULL,
  profile_code      VARCHAR(20) NULL,
  present_since     DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  last_reported_at  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (device_id, media_item_id),
  KEY ix_device_inventory_item (media_item_id),
  KEY ix_device_inventory_profile (profile_code),
  CONSTRAINT fk_device_inventory_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT fk_device_inventory_item FOREIGN KEY (media_item_id) REFERENCES media_items (id),
  CONSTRAINT fk_device_inventory_profile FOREIGN KEY (profile_code) REFERENCES media_profiles (code),
  CONSTRAINT ck_device_inventory_size CHECK (size_bytes > 0)
) ENGINE=InnoDB COMMENT='[library] Músicas que estão na pulseira';

-- Ações do usuário/dispositivo com ID idempotente (app online, BLE, API local, botão)
CREATE TABLE item_changes (
  change_id      CHAR(36)    NOT NULL,                                 -- gerado pelo app ou pelo dispositivo
  device_id      CHAR(36)    NOT NULL,
  media_item_id  CHAR(36)    NULL,
  action         VARCHAR(10) NOT NULL,
  actor          VARCHAR(12) NOT NULL,
  occurred_at    DATETIME(3) NOT NULL,
  received_at    DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  applied_at     DATETIME(3) NULL,
  PRIMARY KEY (change_id),
  KEY ix_item_changes_device (device_id, occurred_at),
  KEY ix_item_changes_item (media_item_id),
  CONSTRAINT fk_item_changes_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT fk_item_changes_item FOREIGN KEY (media_item_id) REFERENCES media_items (id),
  CONSTRAINT ck_item_changes_action CHECK (action IN ('add', 'remove', 'pin', 'unpin', 'restore')),
  CONSTRAINT ck_item_changes_actor CHECK (actor IN ('app_cloud', 'app_ble', 'app_lan', 'device_ui', 'assistant', 'system'))
) ENGINE=InnoDB COMMENT='[library] Ações sobre itens';

-- Uma sessão do modo de download, relatada pelo app
CREATE TABLE sync_sessions (
  id                 CHAR(36)    NOT NULL DEFAULT (UUID()),
  device_id          CHAR(36)    NOT NULL,
  `trigger`          VARCHAR(14) NOT NULL,
  transport          VARCHAR(14) NOT NULL,
  relay_platform     VARCHAR(10) NOT NULL,
  app_version        VARCHAR(20) NULL,
  ran_offline        BOOLEAN     NOT NULL DEFAULT FALSE,               -- feita sem internet e relatada depois
  from_version       BIGINT      NOT NULL,
  to_version         BIGINT      NOT NULL,
  status             VARCHAR(10) NOT NULL DEFAULT 'started',
  items_added        INT         NOT NULL DEFAULT 0,
  items_removed      INT         NOT NULL DEFAULT 0,
  items_failed       INT         NOT NULL DEFAULT 0,
  bytes_transferred  BIGINT      NOT NULL DEFAULT 0,
  avg_bytes_per_s    INT         NULL,                                 -- vazão medida: orçamento da próxima remessa
  battery_start_pct  SMALLINT    NULL,
  battery_end_pct    SMALLINT    NULL,
  error_code         VARCHAR(40) NULL,
  started_at         DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  finished_at        DATETIME(3) NULL,
  PRIMARY KEY (id),
  KEY ix_sync_sessions_device (device_id, started_at DESC),
  CONSTRAINT fk_sync_sessions_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT ck_sync_sessions_trigger CHECK (`trigger` IN ('app_user', 'device_button', 'auto_charging')),
  CONSTRAINT ck_sync_sessions_transport CHECK (transport IN ('wifi_lan', 'wifi_hotspot', 'wifi_softap')),
  CONSTRAINT ck_sync_sessions_platform CHECK (relay_platform IN ('android', 'ios')),
  CONSTRAINT ck_sync_sessions_status CHECK (status IN ('started', 'completed', 'partial', 'failed')),
  CONSTRAINT ck_sync_sessions_rate CHECK (avg_bytes_per_s >= 0),
  CONSTRAINT ck_sync_sessions_versions CHECK (to_version >= from_version)
) ENGINE=InnoDB COMMENT='[library] Envios pelo modo de download';

-- =============================================================================
-- taste
-- =============================================================================

CREATE TABLE user_preferences (
  user_id          CHAR(36)    NOT NULL,
  discovery_level  SMALLINT    NOT NULL DEFAULT 30,
  explicit_filter  BOOLEAN     NOT NULL DEFAULT FALSE,
  quiz_answers     JSON        NULL,
  updated_at       DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id),
  CONSTRAINT fk_user_preferences_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_user_preferences_discovery CHECK (discovery_level BETWEEN 0 AND 100)
) ENGINE=InnoDB COMMENT='[taste] Preferências do usuário';

-- Contas externas. 'spotify' só no protótipo: os dados dessa API NÃO vão para signals
-- nem para os modelos (termos do Spotify) — ver docs/09.
CREATE TABLE linked_accounts (
  id                 CHAR(36)        NOT NULL DEFAULT (UUID()),
  user_id            CHAR(36)        NOT NULL,
  provider           VARCHAR(14)     NOT NULL,
  external_user_id   VARCHAR(255)    NULL,
  scopes             JSON            NULL,
  access_token_enc   VARBINARY(2048) NULL,                             -- criptografado (envelope com KMS)
  refresh_token_enc  VARBINARY(2048) NULL,
  token_expires_at   DATETIME(3)     NULL,
  status             VARCHAR(10)     NOT NULL DEFAULT 'active',
  last_import_at     DATETIME(3)     NULL,
  created_at         DATETIME(3)     NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  UNIQUE KEY uq_linked_accounts_user_provider (user_id, provider),
  CONSTRAINT fk_linked_accounts_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_linked_accounts_provider CHECK (provider IN ('lastfm', 'listenbrainz', 'spotify')),
  CONSTRAINT ck_linked_accounts_status CHECK (status IN ('active', 'error', 'revoked'))
) ENGINE=InnoDB COMMENT='[taste] Contas externas';

CREATE TABLE import_jobs (
  id                 CHAR(36)     NOT NULL DEFAULT (UUID()),
  user_id            CHAR(36)     NOT NULL,
  source             VARCHAR(20)  NOT NULL,
  status             VARCHAR(10)  NOT NULL DEFAULT 'queued',
  upload_object_key  VARCHAR(512) NULL,                                -- apagado após o processamento
  stats              JSON         NULL,
  error              TEXT         NULL,
  created_at         DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  finished_at        DATETIME(3)  NULL,
  PRIMARY KEY (id),
  KEY ix_import_jobs_user (user_id, created_at DESC),
  CONSTRAINT fk_import_jobs_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT ck_import_jobs_source CHECK (source IN ('spotify_export_file', 'lastfm', 'listenbrainz', 'quiz')),
  CONSTRAINT ck_import_jobs_status CHECK (status IN ('queued', 'running', 'completed', 'failed'))
) ENGINE=InnoDB COMMENT='[taste] Importações de gosto';

CREATE TABLE signals (
  id                     BIGINT       NOT NULL AUTO_INCREMENT,
  user_id                CHAR(36)     NOT NULL,
  source                 VARCHAR(20)  NOT NULL,
  signal_type            VARCHAR(12)  NOT NULL,
  artist_name            VARCHAR(255) NULL,
  track_title            VARCHAR(255) NULL,
  artist_id              CHAR(36)     NULL,                            -- quando resolvido
  media_item_id          CHAR(36)     NULL,                            -- quando existe no catálogo
  musicbrainz_artist_id  CHAR(36)     NULL,
  weight                 FLOAT        NOT NULL DEFAULT 1,
  observed_at            DATETIME(3)  NOT NULL,
  expires_at             DATETIME(3)  NULL,                            -- retenção
  PRIMARY KEY (id),
  KEY ix_signals_user (user_id, observed_at DESC),
  KEY ix_signals_expiry (expires_at),
  KEY ix_signals_artist (artist_id),
  KEY ix_signals_item (media_item_id),
  CONSTRAINT fk_signals_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_signals_artist FOREIGN KEY (artist_id) REFERENCES artists (id),
  CONSTRAINT fk_signals_item FOREIGN KEY (media_item_id) REFERENCES media_items (id),
  CONSTRAINT ck_signals_source CHECK (source IN ('spotify_export_file', 'lastfm', 'listenbrainz', 'quiz')),
  CONSTRAINT ck_signals_type CHECK (signal_type IN (
    'listen', 'top_artist', 'top_track', 'loved_track', 'quiz_artist', 'quiz_genre')),
  CONSTRAINT ck_signals_content CHECK (artist_name IS NOT NULL OR track_title IS NOT NULL OR artist_id IS NOT NULL)
) ENGINE=InnoDB COMMENT='[taste] Sinais de gosto';

CREATE TABLE item_feedback (
  user_id        CHAR(36)    NOT NULL,
  media_item_id  CHAR(36)    NOT NULL,
  feedback       VARCHAR(8)  NOT NULL,
  source         VARCHAR(10) NOT NULL,
  created_at     DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id, media_item_id),
  KEY ix_item_feedback_item (media_item_id),
  CONSTRAINT fk_item_feedback_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_item_feedback_item FOREIGN KEY (media_item_id) REFERENCES media_items (id),
  CONSTRAINT ck_item_feedback_feedback CHECK (feedback IN ('like', 'dislike', 'block')),
  CONSTRAINT ck_item_feedback_source CHECK (source IN ('device', 'app', 'assistant'))
) ENGINE=InnoDB COMMENT='[taste] Curtidas e bloqueios';

CREATE TABLE artist_rules (
  user_id     CHAR(36)    NOT NULL,
  artist_id   CHAR(36)    NOT NULL,
  rule        VARCHAR(8)  NOT NULL,
  created_at  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id, artist_id),
  KEY ix_artist_rules_artist (artist_id),
  CONSTRAINT fk_artist_rules_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_artist_rules_artist FOREIGN KEY (artist_id) REFERENCES artists (id),
  CONSTRAINT ck_artist_rules_rule CHECK (rule IN ('favorite', 'block'))
) ENGINE=InnoDB COMMENT='[taste] Artistas favoritos e bloqueados';

-- Agregados de uso (alimentados pela telemetria)
CREATE TABLE item_stats (
  user_id           CHAR(36)    NOT NULL,
  media_item_id     CHAR(36)    NOT NULL,
  play_count        INT         NOT NULL DEFAULT 0,
  complete_count    INT         NOT NULL DEFAULT 0,
  early_skip_count  INT         NOT NULL DEFAULT 0,                    -- pulos nos primeiros 30 s
  listened_ms       BIGINT      NOT NULL DEFAULT 0,
  last_played_at    DATETIME(3) NULL,
  affinity          FLOAT       NOT NULL DEFAULT 0,                    -- afinidade com decaimento no tempo
  updated_at        DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id, media_item_id),
  KEY ix_item_stats_item (media_item_id),
  CONSTRAINT fk_item_stats_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_item_stats_item FOREIGN KEY (media_item_id) REFERENCES media_items (id)
) ENGINE=InnoDB COMMENT='[taste] Estatísticas de uso por música';

CREATE TABLE taste_profiles (
  user_id            CHAR(36)    NOT NULL,
  version            INT         NOT NULL DEFAULT 1,
  model              VARCHAR(40) NOT NULL,                             -- modelo de embedding dos centróides
  centroid           BLOB        NULL COMMENT '512 x float32',         -- gosto geral
  negative_centroid  BLOB        NULL COMMENT '512 x float32',         -- o que a pessoa costuma pular
  top_genres         JSON        NULL,
  top_artists        JSON        NULL,
  computed_at        DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (user_id),
  CONSTRAINT fk_taste_profiles_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[taste] Perfil de gosto';

-- "Modos" de gosto (ex.: treino, foco, relaxar), obtidos por agrupamento
CREATE TABLE taste_profile_clusters (
  user_id     CHAR(36)    NOT NULL,
  cluster_no  SMALLINT    NOT NULL,
  label       VARCHAR(60) NULL,
  centroid    BLOB        NOT NULL COMMENT '512 x float32',
  weight      FLOAT       NOT NULL,
  PRIMARY KEY (user_id, cluster_no),
  CONSTRAINT fk_taste_profile_clusters_profile FOREIGN KEY (user_id) REFERENCES taste_profiles (user_id) ON DELETE CASCADE,
  CONSTRAINT ck_taste_profile_clusters_weight CHECK (weight BETWEEN 0 AND 1)
) ENGINE=InnoDB COMMENT='[taste] Modos de gosto';

CREATE TABLE recommendation_runs (
  id                CHAR(36)    NOT NULL DEFAULT (UUID()),
  user_id           CHAR(36)    NOT NULL,
  device_id         CHAR(36)    NULL,
  kind              VARCHAR(16) NOT NULL,
  model_version     VARCHAR(40) NOT NULL,
  params            JSON        NOT NULL,                              -- pesos, cota e nível de descoberta usados
  candidates_count  INT         NULL,
  selected_count    INT         NULL,
  selected_bytes    BIGINT      NULL,
  started_at        DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  finished_at       DATETIME(3) NULL,
  PRIMARY KEY (id),
  KEY ix_recommendation_runs_device (device_id, started_at DESC),
  KEY ix_recommendation_runs_user (user_id),
  CONSTRAINT fk_recommendation_runs_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_recommendation_runs_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE CASCADE,
  CONSTRAINT ck_recommendation_runs_kind CHECK (kind IN ('auto_sync', 'preview', 'assistant', 'context_playlist'))
) ENGINE=InnoDB COMMENT='[taste] Execuções da recomendação';

CREATE TABLE recommendation_items (
  run_id         CHAR(36) NOT NULL,
  media_item_id  CHAR(36) NOT NULL,
  `rank`         INT      NOT NULL,
  score          FLOAT    NOT NULL,
  selected       BOOLEAN  NOT NULL,
  reasons        JSON     NOT NULL,                                    -- ex.: [{"type": "similar_to", ...}]
  PRIMARY KEY (run_id, media_item_id),
  KEY ix_recommendation_items_item (media_item_id),
  CONSTRAINT fk_recommendation_items_run FOREIGN KEY (run_id) REFERENCES recommendation_runs (id) ON DELETE CASCADE,
  CONSTRAINT fk_recommendation_items_item FOREIGN KEY (media_item_id) REFERENCES media_items (id)
) ENGINE=InnoDB COMMENT='[taste] Músicas recomendadas';

ALTER TABLE desired_items
  ADD CONSTRAINT fk_desired_items_recommendation_run
  FOREIGN KEY (recommendation_run_id) REFERENCES recommendation_runs (id) ON DELETE SET NULL;

CREATE TABLE assistant_requests (
  id             CHAR(36)    NOT NULL DEFAULT (UUID()),
  user_id        CHAR(36)    NOT NULL,
  device_id      CHAR(36)    NULL,
  prompt_text    TEXT        NOT NULL,
  intent         JSON        NULL,                                     -- saída estruturada do LLM, já validada
  llm_model      VARCHAR(60) NULL,
  input_tokens   INT         NULL,
  output_tokens  INT         NULL,
  run_id         CHAR(36)    NULL,
  status         VARCHAR(10) NOT NULL DEFAULT 'parsed',
  created_at     DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  KEY ix_assistant_requests_user (user_id, created_at DESC),
  KEY ix_assistant_requests_device (device_id),
  KEY ix_assistant_requests_run (run_id),
  CONSTRAINT fk_assistant_requests_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_assistant_requests_device FOREIGN KEY (device_id) REFERENCES devices (id) ON DELETE SET NULL,
  CONSTRAINT fk_assistant_requests_run FOREIGN KEY (run_id) REFERENCES recommendation_runs (id) ON DELETE SET NULL,
  CONSTRAINT ck_assistant_requests_status CHECK (status IN ('parsed', 'previewed', 'confirmed', 'rejected', 'failed'))
) ENGINE=InnoDB COMMENT='[taste] Pedidos ao assistente';

-- =============================================================================
-- telemetry (alto volume: particionado, sem FKs, retenção por partição)
-- Os eventos são gravados no dispositivo e repassados pelo app.
-- =============================================================================

CREATE TABLE playback_events (
  device_id      CHAR(36)    NOT NULL,
  device_seq     BIGINT      NOT NULL,                                 -- contador do dispositivo (idempotência)
  occurred_at    DATETIME(3) NOT NULL,
  user_id        CHAR(36)    NOT NULL,
  media_item_id  CHAR(36)    NULL,                                     -- nulo para arquivo próprio sem metadados
  event_type     VARCHAR(12) NOT NULL,
  position_ms    INT         NULL,
  listened_ms    INT         NULL,
  context        VARCHAR(80) NULL,                                     -- ex.: 'shuffle', 'playlist:<id>'
  boot_id        INT         NULL,
  received_at    DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (device_id, device_seq, occurred_at),
  KEY ix_playback_events_user (user_id, occurred_at),
  CONSTRAINT ck_playback_events_type CHECK (event_type IN (
    'play_start', 'play_end', 'skip', 'like', 'pause', 'resume', 'seek'))
) ENGINE=InnoDB COMMENT='[telemetry] Eventos de reprodução'
PARTITION BY RANGE COLUMNS (occurred_at) (
  PARTITION p_anteriores VALUES LESS THAN ('2026-10-01'),
  PARTITION p2026_10     VALUES LESS THAN ('2026-11-01'),
  PARTITION p2026_11     VALUES LESS THAN ('2026-12-01'),
  PARTITION p_futuras    VALUES LESS THAN (MAXVALUE)
);

CREATE TABLE device_health (
  device_id           CHAR(36)    NOT NULL,
  reported_at         DATETIME(3) NOT NULL,
  battery_pct         SMALLINT    NULL,
  battery_cycles      INT         NULL,
  storage_free_bytes  BIGINT      NULL,
  firmware_version    VARCHAR(20) NULL,
  uptime_s            INT         NULL,
  error_counters      JSON        NULL,
  PRIMARY KEY (device_id, reported_at)
) ENGINE=InnoDB COMMENT='[telemetry] Saúde das pulseiras'
PARTITION BY RANGE COLUMNS (reported_at) (
  PARTITION p_anteriores VALUES LESS THAN ('2026-10-01'),
  PARTITION p_futuras    VALUES LESS THAN (MAXVALUE)
);

-- =============================================================================
-- ops
-- =============================================================================

-- Padrão outbox: o evento é gravado na mesma transação da mudança e publicado depois na fila
CREATE TABLE outbox_events (
  id              BIGINT      NOT NULL AUTO_INCREMENT,
  aggregate_type  VARCHAR(30) NOT NULL,                                -- ex.: 'device', 'user'
  aggregate_id    CHAR(36)    NOT NULL,
  event_type      VARCHAR(60) NOT NULL,                                -- ex.: 'sync.manifest_changed'
  payload         JSON        NOT NULL,
  created_at      DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  published_at    DATETIME(3) NULL,
  PRIMARY KEY (id),
  KEY ix_outbox_events_unpublished (published_at, id)
) ENGINE=InnoDB COMMENT='[ops] Outbox de eventos';

CREATE TABLE audit_log (
  id           BIGINT       NOT NULL AUTO_INCREMENT,
  actor_type   VARCHAR(8)   NOT NULL,
  actor_ref    VARCHAR(100) NOT NULL,                                  -- ID, ou hash após a exclusão da conta
  action       VARCHAR(60)  NOT NULL,                                  -- ex.: 'device.claimed'
  target_type  VARCHAR(30)  NULL,
  target_ref   VARCHAR(100) NULL,
  metadata     JSON         NULL,
  created_at   DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  KEY ix_audit_log_created (created_at),
  CONSTRAINT ck_audit_log_actor CHECK (actor_type IN ('user', 'device', 'admin', 'system'))
) ENGINE=InnoDB COMMENT='[ops] Auditoria';

-- =============================================================================
-- Dados de referência
-- =============================================================================

INSERT INTO media_profiles (code, codec, bitrate_kbps, sample_rate_hz, channels) VALUES
  ('mp3-192-44k', 'mp3', 192, 44100, 2),
  ('aac-160-44k', 'aac', 160, 44100, 2);

-- ATENÇÃO: valores iniciais a CONFIRMAR nos termos de cada provedor antes do uso real.
INSERT INTO content_providers
  (code, name, kind, allows_offline, allows_commercial, rehost_allowed, terms_url) VALUES
  ('jamendo',     'Jamendo',             'open_catalog', TRUE, FALSE, TRUE,  'https://devportal.jamendo.com/api_terms_of_use'),
  ('podcast_rss', 'Podcasts (RSS)',      'podcast',      TRUE, FALSE, FALSE, NULL),
  ('librivox',    'LibriVox',            'audiobook',    TRUE, TRUE,  TRUE,  NULL),
  ('user_local',  'Arquivos do usuário', 'user_files',   TRUE, FALSE, FALSE, NULL);
