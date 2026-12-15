-- =============================================================================
-- SoundWatch — modelo BÁSICO do banco (MySQL 8.0), para a apresentação
--
-- Só as entidades principais: academia, unidade da academia, usuário,
-- pulseira, playlist, música e artista. Duas tabelas de ligação resolvem as
-- relações N para N:
--   * playlist_musica: uma playlist tem várias músicas e uma música pode estar
--     em várias playlists;
--   * pulseira_musica: as músicas que estão guardadas em cada pulseira.
-- As "músicas avulsas" do app não precisam de tabela: são as músicas da
-- pulseira que não estão em nenhuma playlist (ver a view no fim do arquivo).
--
-- Assinatura do app: plano (o que é vendido e o valor mensal), assinatura (quem
-- assinou e quando vence a próxima cobrança) e pagamento (uma cobrança por mês).
-- O procedimento gerar_cobrancas_do_dia, chamado todo dia por um evento do
-- MySQL, cria a cobrança do mês e marca os atrasos; confirmar_pagamento é
-- chamado quando a loja do celular ou o meio de pagamento confirma a cobrança.
-- Quem recebe a pulseira pela academia não tem assinatura aqui: o plano da
-- academia já inclui o app.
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

-- Planos de assinatura do app (ex.: Mensal)
CREATE TABLE plano (
  id_plano      INT          NOT NULL AUTO_INCREMENT,
  nome          VARCHAR(60)  NOT NULL,
  valor_mensal  DECIMAL(8,2) NOT NULL,
  ativo         BOOLEAN      NOT NULL DEFAULT TRUE,              -- ainda está à venda?
  PRIMARY KEY (id_plano),
  CONSTRAINT ck_plano_valor CHECK (valor_mensal >= 0)
) ENGINE=InnoDB COMMENT='[assinatura] Planos de assinatura do app';

-- Assinatura de um usuário. proxima_cobranca avança um mês a cada cobrança gerada.
-- Cada usuário tem no máximo uma assinatura não cancelada (regra da aplicação).
CREATE TABLE assinatura (
  id_assinatura      INT         NOT NULL AUTO_INCREMENT,
  id_usuario         INT         NOT NULL,
  id_plano           INT         NOT NULL,
  status             VARCHAR(10) NOT NULL DEFAULT 'ativa',
  data_inicio        DATE        NOT NULL,
  proxima_cobranca   DATE        NOT NULL,
  data_cancelamento  DATE        NULL,
  PRIMARY KEY (id_assinatura),
  KEY ix_assinatura_usuario (id_usuario),
  KEY ix_assinatura_plano (id_plano),
  KEY ix_assinatura_cobranca (status, proxima_cobranca),
  CONSTRAINT fk_assinatura_usuario FOREIGN KEY (id_usuario)
    REFERENCES usuario (id_usuario) ON DELETE CASCADE,
  CONSTRAINT fk_assinatura_plano FOREIGN KEY (id_plano)
    REFERENCES plano (id_plano),
  CONSTRAINT ck_assinatura_status CHECK (status IN ('ativa', 'atrasada', 'cancelada'))
) ENGINE=InnoDB COMMENT='[assinatura] Assinaturas dos usuários';

-- Uma cobrança por mês de cada assinatura: a chave única impede cobrar o mesmo mês duas vezes
CREATE TABLE pagamento (
  id_pagamento     INT          NOT NULL AUTO_INCREMENT,
  id_assinatura    INT          NOT NULL,
  mes_referencia   DATE         NOT NULL,                        -- primeiro dia do mês cobrado
  valor            DECIMAL(8,2) NOT NULL,
  data_vencimento  DATE         NOT NULL,
  data_pagamento   DATETIME     NULL,                            -- preenchida quando o pagamento é confirmado
  status           VARCHAR(10)  NOT NULL DEFAULT 'pendente',
  forma_pagamento  VARCHAR(12)  NULL,
  PRIMARY KEY (id_pagamento),
  UNIQUE KEY uq_pagamento_mes (id_assinatura, mes_referencia),
  CONSTRAINT fk_pagamento_assinatura FOREIGN KEY (id_assinatura)
    REFERENCES assinatura (id_assinatura) ON DELETE CASCADE,
  CONSTRAINT ck_pagamento_status CHECK (status IN ('pendente', 'pago', 'atrasado', 'cancelado')),
  CONSTRAINT ck_pagamento_forma CHECK (forma_pagamento IN ('cartao', 'pix', 'boleto', 'app_store', 'google_play'))
) ENGINE=InnoDB COMMENT='[assinatura] Cobranças mensais';

-- A pulseira. id_usuario é nulo enquanto ela ainda não foi vinculada a ninguém.
CREATE TABLE pulseira (
  id_pulseira       INT         NOT NULL AUTO_INCREMENT,
  id_usuario        INT         NULL,
  numero_serie      VARCHAR(30) NOT NULL,
  nome              VARCHAR(50) NULL,                        -- ex.: "SoundWatch 7F2A"
  armazenamento_gb  SMALLINT    NOT NULL,                    -- capacidade do cartão de memória
  bateria_pct       SMALLINT    NULL,                        -- última leitura enviada pelo app
  data_ativacao     DATETIME    NULL,
  PRIMARY KEY (id_pulseira),
  UNIQUE KEY uq_pulseira_numero_serie (numero_serie),
  KEY ix_pulseira_usuario (id_usuario),
  CONSTRAINT fk_pulseira_usuario FOREIGN KEY (id_usuario)
    REFERENCES usuario (id_usuario) ON DELETE SET NULL,
  CONSTRAINT ck_pulseira_bateria CHECK (bateria_pct BETWEEN 0 AND 100)
) ENGINE=InnoDB COMMENT='[pulseira] Pulseiras SoundWatch';

CREATE TABLE artista (
  id_artista  INT          NOT NULL AUTO_INCREMENT,
  nome        VARCHAR(100) NOT NULL,
  pais        CHAR(2)      NULL,
  PRIMARY KEY (id_artista)
) ENGINE=InnoDB COMMENT='[musica] Artistas';

CREATE TABLE musica (
  id_musica         INT          NOT NULL AUTO_INCREMENT,
  id_artista        INT          NOT NULL,
  titulo            VARCHAR(150) NOT NULL,
  genero            VARCHAR(50)  NULL,
  duracao_segundos  INT          NOT NULL,
  PRIMARY KEY (id_musica),
  KEY ix_musica_artista (id_artista),
  CONSTRAINT fk_musica_artista FOREIGN KEY (id_artista)
    REFERENCES artista (id_artista)
) ENGINE=InnoDB COMMENT='[musica] Catálogo de músicas';

CREATE TABLE playlist (
  id_playlist     INT          NOT NULL AUTO_INCREMENT,
  id_usuario      INT          NOT NULL,
  nome            VARCHAR(100) NOT NULL,
  criada_pela_ia  BOOLEAN      NOT NULL DEFAULT FALSE,        -- ex.: "Playlist de Recomendados"
  data_criacao    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (id_playlist),
  KEY ix_playlist_usuario (id_usuario),
  CONSTRAINT fk_playlist_usuario FOREIGN KEY (id_usuario)
    REFERENCES usuario (id_usuario) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[playlist] Playlists dos usuários';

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

-- Músicas guardadas em cada pulseira (chegam pelo modo de download, via Wi-Fi)
CREATE TABLE pulseira_musica (
  id_pulseira    INT      NOT NULL,
  id_musica      INT      NOT NULL,
  data_download  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (id_pulseira, id_musica),
  KEY ix_pulseira_musica_musica (id_musica),
  CONSTRAINT fk_pulseira_musica_pulseira FOREIGN KEY (id_pulseira)
    REFERENCES pulseira (id_pulseira) ON DELETE CASCADE,
  CONSTRAINT fk_pulseira_musica_musica FOREIGN KEY (id_musica)
    REFERENCES musica (id_musica) ON DELETE CASCADE
) ENGINE=InnoDB COMMENT='[pulseira] Músicas que estão na pulseira';

-- Músicas avulsas: estão na pulseira, mas em nenhuma playlist do dono dela
CREATE VIEW musicas_avulsas AS
SELECT pm.id_pulseira, m.id_musica, m.titulo, a.nome AS artista, m.duracao_segundos
FROM pulseira_musica pm
JOIN pulseira p ON p.id_pulseira = pm.id_pulseira
JOIN musica m ON m.id_musica = pm.id_musica
JOIN artista a ON a.id_artista = m.id_artista
WHERE NOT EXISTS (
  SELECT 1
  FROM playlist pl
  JOIN playlist_musica plm ON plm.id_playlist = pl.id_playlist
  WHERE pl.id_usuario = p.id_usuario AND plm.id_musica = pm.id_musica
);

-- =============================================================================
-- Cobrança mensal da assinatura
-- =============================================================================

DELIMITER //

-- Roda uma vez por dia. Gera a cobrança do mês de cada assinatura que chegou à
-- data da próxima cobrança, avança essa data em um mês e marca como atrasado o
-- que venceu há mais de 5 dias sem pagamento.
CREATE PROCEDURE gerar_cobrancas_do_dia()
BEGIN
  START TRANSACTION;

  INSERT INTO pagamento (id_assinatura, mes_referencia, valor, data_vencimento)
  SELECT a.id_assinatura, DATE_FORMAT(a.proxima_cobranca, '%Y-%m-01'), p.valor_mensal, a.proxima_cobranca
  FROM assinatura a
  JOIN plano p ON p.id_plano = a.id_plano
  WHERE a.status <> 'cancelada'
    AND a.proxima_cobranca <= CURDATE()
    AND NOT EXISTS (
      SELECT 1 FROM pagamento pg
      WHERE pg.id_assinatura = a.id_assinatura
        AND pg.mes_referencia = DATE_FORMAT(a.proxima_cobranca, '%Y-%m-01'));

  UPDATE assinatura
  SET proxima_cobranca = DATE_ADD(proxima_cobranca, INTERVAL 1 MONTH)
  WHERE status <> 'cancelada' AND proxima_cobranca <= CURDATE();

  UPDATE pagamento
  SET status = 'atrasado'
  WHERE status = 'pendente' AND data_vencimento < CURDATE() - INTERVAL 5 DAY;

  UPDATE assinatura a
  SET a.status = 'atrasada'
  WHERE a.status = 'ativa'
    AND EXISTS (SELECT 1 FROM pagamento pg WHERE pg.id_assinatura = a.id_assinatura AND pg.status = 'atrasado');

  COMMIT;
END //

-- Chamado quando a loja do celular (App Store ou Google Play) ou o meio de
-- pagamento (cartão, Pix, boleto) confirma a cobrança. Sem nada em atraso,
-- a assinatura volta a ficar ativa.
CREATE PROCEDURE confirmar_pagamento(IN p_id_pagamento INT, IN p_forma VARCHAR(12))
BEGIN
  DECLARE v_assinatura INT;
  START TRANSACTION;

  UPDATE pagamento
  SET status = 'pago', data_pagamento = NOW(), forma_pagamento = p_forma
  WHERE id_pagamento = p_id_pagamento;

  SELECT id_assinatura INTO v_assinatura FROM pagamento WHERE id_pagamento = p_id_pagamento;

  UPDATE assinatura
  SET status = 'ativa'
  WHERE id_assinatura = v_assinatura
    AND status = 'atrasada'
    AND NOT EXISTS (SELECT 1 FROM pagamento WHERE id_assinatura = v_assinatura AND status = 'atrasado');

  COMMIT;
END //

DELIMITER ;

-- O próprio MySQL chama a cobrança todo dia às 3h (o event_scheduler vem ligado no MySQL 8.0)
CREATE EVENT ev_cobranca_diaria
  ON SCHEDULE EVERY 1 DAY
  STARTS (CURRENT_DATE + INTERVAL 1 DAY + INTERVAL 3 HOUR)
  DO CALL gerar_cobrancas_do_dia();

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

INSERT INTO pulseira (id_usuario, numero_serie, nome, armazenamento_gb, bateria_pct, data_ativacao) VALUES
  (1, 'SW-0001-7F2A', 'SoundWatch 7F2A', 32, 78, NOW());

INSERT INTO artista (nome, pais) VALUES
  ('Artista 1', 'BR'),
  ('Artista 2', 'BR'),
  ('Artista 3', 'BR');

INSERT INTO musica (id_artista, titulo, genero, duracao_segundos) VALUES
  (1, 'Música 1', 'Pop',   192),
  (2, 'Música 2', 'Rock',  225),
  (3, 'Música 3', 'MPB',   242),
  (1, 'Música 4', 'Samba', 310);

INSERT INTO playlist (id_usuario, nome, criada_pela_ia) VALUES
  (1, 'Playlist de Recomendados', TRUE),
  (1, 'Playlist 1', FALSE);

INSERT INTO playlist_musica (id_playlist, id_musica, posicao) VALUES
  (1, 1, 1), (1, 2, 2), (2, 3, 1);

-- A Música 4 está na pulseira, mas em nenhuma playlist: aparece em musicas_avulsas
INSERT INTO pulseira_musica (id_pulseira, id_musica) VALUES
  (1, 1), (1, 2), (1, 3), (1, 4);

-- Assinatura: o Usuário 1 treina na Academia 1 (o plano da academia já inclui o app);
-- o Usuário 2 comprou a pulseira direto e assina o app há um mês.
INSERT INTO plano (nome, valor_mensal) VALUES
  ('Mensal', 19.90);                                             -- valor de exemplo

INSERT INTO assinatura (id_usuario, id_plano, data_inicio, proxima_cobranca) VALUES
  (2, 1, CURDATE() - INTERVAL 1 MONTH, CURDATE());

INSERT INTO pagamento (id_assinatura, mes_referencia, valor, data_vencimento, data_pagamento, status, forma_pagamento) VALUES
  (1, DATE_FORMAT(CURDATE() - INTERVAL 1 MONTH, '%Y-%m-01'), 19.90, CURDATE() - INTERVAL 1 MONTH,
   NOW() - INTERVAL 1 MONTH, 'pago', 'pix');

-- Gera a cobrança deste mês, como o evento faz todo dia
CALL gerar_cobrancas_do_dia();
