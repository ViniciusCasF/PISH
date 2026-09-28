-- =============================================================================
-- SoundWatch — modelo BÁSICO do banco (MySQL 8.0), para a apresentação
--
-- Só as entidades principais do negócio: academia, unidade da academia,
-- usuário, playlist e música. A tabela playlist_musica liga playlists e
-- músicas (uma playlist tem várias músicas e uma música pode estar em várias
-- playlists).
--
-- O modelo completo do sistema está em schema.sql (PostgreSQL) e em
-- schema-mysql.sql (versão MySQL). Ver docs/07-banco-de-dados.md.
-- =============================================================================

CREATE DATABASE IF NOT EXISTS soundwatch_basico
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_0900_ai_ci;
USE soundwatch_basico;

-- Academia parceira, que oferece a pulseira no plano dos alunos
CREATE TABLE academia (
  id_academia  INT          NOT NULL AUTO_INCREMENT,
  nome         VARCHAR(100) NOT NULL,
  cnpj         CHAR(14)     NOT NULL,
  telefone     VARCHAR(20)  NULL,
  email        VARCHAR(100) NULL,
  PRIMARY KEY (id_academia),
  UNIQUE KEY uq_academia_cnpj (cnpj)
) ENGINE=InnoDB COMMENT='[academia] Academias parceiras';

-- Cada academia pode ter várias unidades
CREATE TABLE unidade_academia (
  id_unidade   INT          NOT NULL AUTO_INCREMENT,
  id_academia  INT          NOT NULL,
  nome         VARCHAR(100) NOT NULL,
  endereco     VARCHAR(150) NULL,
  cidade       VARCHAR(60)  NOT NULL,
  estado       CHAR(2)      NOT NULL,
  PRIMARY KEY (id_unidade),
  KEY ix_unidade_academia (id_academia),
  CONSTRAINT fk_unidade_academia FOREIGN KEY (id_academia)
    REFERENCES academia (id_academia) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[academia] Unidades das academias';

-- Usuário do app. id_unidade é nulo quando a pessoa comprou a pulseira direto, sem academia.
CREATE TABLE usuario (
  id_usuario       INT          NOT NULL AUTO_INCREMENT,
  id_unidade       INT          NULL,
  nome             VARCHAR(100) NOT NULL,
  email            VARCHAR(100) NOT NULL,
  senha_hash       VARCHAR(255) NOT NULL,
  data_nascimento  DATE         NULL,
  data_cadastro    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (id_usuario),
  UNIQUE KEY uq_usuario_email (email),
  KEY ix_usuario_unidade (id_unidade),
  CONSTRAINT fk_usuario_unidade FOREIGN KEY (id_unidade)
    REFERENCES unidade_academia (id_unidade) ON DELETE SET NULL
) ENGINE=InnoDB COMMENT='[usuario] Usuários do app';

CREATE TABLE playlist (
  id_playlist     INT          NOT NULL AUTO_INCREMENT,
  id_usuario      INT          NOT NULL,
  nome            VARCHAR(100) NOT NULL,
  criada_pela_ia  BOOLEAN      NOT NULL DEFAULT FALSE,          -- ex.: "Playlist de Recomendados"
  data_criacao    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (id_playlist),
  KEY ix_playlist_usuario (id_usuario),
  CONSTRAINT fk_playlist_usuario FOREIGN KEY (id_usuario)
    REFERENCES usuario (id_usuario) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[playlist] Playlists dos usuários';

CREATE TABLE musica (
  id_musica         INT          NOT NULL AUTO_INCREMENT,
  titulo            VARCHAR(150) NOT NULL,
  artista           VARCHAR(100) NOT NULL,
  genero            VARCHAR(50)  NULL,
  duracao_segundos  INT          NOT NULL,
  PRIMARY KEY (id_musica)
) ENGINE=InnoDB COMMENT='[musica] Catálogo de músicas';

-- Músicas de cada playlist, na ordem em que tocam
CREATE TABLE playlist_musica (
  id_playlist  INT NOT NULL,
  id_musica    INT NOT NULL,
  posicao      INT NOT NULL,
  PRIMARY KEY (id_playlist, id_musica),
  KEY ix_playlist_musica_musica (id_musica),
  CONSTRAINT fk_playlist_musica_playlist FOREIGN KEY (id_playlist)
    REFERENCES playlist (id_playlist) ON DELETE CASCADE,
  CONSTRAINT fk_playlist_musica_musica FOREIGN KEY (id_musica)
    REFERENCES musica (id_musica) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[playlist] Músicas de cada playlist';

-- =============================================================================
-- Dados de exemplo (nomes genéricos, como nas telas do app)
-- =============================================================================

INSERT INTO academia (nome, cnpj, telefone, email) VALUES
  ('Academia 1', '11222333000181', '(11) 4000-0000', 'contato@academia1.com.br');

INSERT INTO unidade_academia (id_academia, nome, endereco, cidade, estado) VALUES
  (1, 'Unidade Centro', 'Rua Exemplo, 100', 'São Paulo', 'SP'),
  (1, 'Unidade Norte',  'Av. Exemplo, 200', 'São Paulo', 'SP');

INSERT INTO usuario (id_unidade, nome, email, senha_hash) VALUES
  (1, 'Usuário 1', 'usuario1@exemplo.com', 'hash-de-exemplo'),
  (NULL, 'Usuário 2', 'usuario2@exemplo.com', 'hash-de-exemplo');

INSERT INTO musica (titulo, artista, genero, duracao_segundos) VALUES
  ('Música 1', 'Artista 1', 'Pop',   192),
  ('Música 2', 'Artista 2', 'Rock',  225),
  ('Música 3', 'Artista 3', 'MPB',   242);

INSERT INTO playlist (id_usuario, nome, criada_pela_ia) VALUES
  (1, 'Playlist de Recomendados', TRUE),
  (1, 'Playlist 1', FALSE);

INSERT INTO playlist_musica (id_playlist, id_musica, posicao) VALUES
  (1, 1, 1), (1, 2, 2), (2, 3, 1);
