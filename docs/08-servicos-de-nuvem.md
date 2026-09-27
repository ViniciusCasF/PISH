# 08 — Serviços de nuvem

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Preços citados foram consultados em set/2026 e servem como **ordem de grandeza**. Confira as páginas oficiais antes de decidir.

## 1. Princípios

1. **Monólito modular + workers:** um único serviço de API, dividido em módulos com fronteiras claras (cada um com seu *schema* no banco), e workers para tarefas pesadas ou agendadas. Um módulo só vira microserviço quando houver motivo concreto (escala, equipe, isolamento) ([ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem)).
2. **Serviços gerenciados:** banco, fila, armazenamento e identidade gerenciados. A equipe cuida do produto, não de servidores.
3. **Portabilidade:** contêineres + PostgreSQL + armazenamento compatível com S3 funcionam em qualquer nuvem, o que permite começar barato e migrar depois.
4. **Custo guiado pelo tráfego de áudio:** o maior custo variável é o *egress* ([02 §3.13](02-analise-e-melhorias.md#313-o-custo-de-nuvem-é-dominado-pelo-tráfego-de-áudio)).
5. **Tudo como código:** infraestrutura (Terraform/OpenTofu), migrações de banco e pipelines (GitHub Actions).
6. **Observabilidade desde o dia 1:** logs estruturados, métricas, rastreamento e alertas.
7. **Região Brasil quando possível** (latência e LGPD), com transferências internacionais documentadas.

## 2. Visão lógica

```mermaid
flowchart TB
  subgraph borda["Borda"]
    gw["API Gateway / BFF<br/>TLS, autenticação, limites de taxa"]
  end
  subgraph api["API - monólito modular"]
    idm["Identidade e privacidade"]
    devm["Dispositivos e OTA"]
    libm["Biblioteca e sincronização"]
    catm["Catálogo"]
    tasm["Fontes de gosto"]
    recm["Recomendação"]
    asm["Assistente"]
    telm["Telemetria"]
  end
  subgraph workers["Workers"]
    ing["Ingestão de catálogo e podcasts"]
    med["Processamento de mídia<br/>FFmpeg, Essentia, CLAP"]
    imp["Importação de gosto"]
    rec["Recomendação em lote"]
    agg["Agregação de telemetria"]
    ntf["Notificações"]
    prv["Exportação e exclusão LGPD"]
  end
  subgraph infra["Infraestrutura gerenciada"]
    pg[("PostgreSQL + pgvector")]
    q[["Fila + agendador"]]
    obj[("Armazenamento de objetos")]
    cdn["CDN"]
  end
  gw --> api
  api --> pg
  api -->|"outbox"| q
  q --> workers
  workers --> pg
  med --> obj
  prv --> obj
  obj --> cdn
```

## 3. Catálogo de serviços (módulos)

### 3.1 Borda (API Gateway / BFF)

| Item | Descrição |
|---|---|
| **Responsabilidade** | Terminar TLS; validar tokens (JWT do app, token do dispositivo); limitar taxa por usuário e por dispositivo; versionar a API (`/v1`); gerar ID de requisição para rastreamento; WAF básico |
| **Tecnologia** | Proxy do provedor (Cloudflare/ALB) + middleware no FastAPI |
| **Observação** | **Só o app fala com a nuvem**: o dispositivo não tem internet. O que é do dispositivo (relatórios, inventário, eventos) chega **assinado por ele** e repassado pelo app, e a nuvem verifica a assinatura antes de aceitar |

### 3.2 Identidade e privacidade

| Item | Descrição |
|---|---|
| **Responsabilidade** | Perfil do usuário; consentimentos por finalidade; tokens de push; contas infantis com responsável; pedidos da LGPD (acesso, exportação, correção, exclusão) |
| **Endpoints** | `GET/PATCH /v1/me`, `GET/PUT /v1/me/consents`, `POST /v1/me/exports`, `DELETE /v1/me`, `POST /v1/push-tokens` |
| **Dados** | `identity.*`, `ops.audit_log` |
| **Eventos** | Publica `user.registered`, `consent.changed`, `privacy.export_requested`, `privacy.deletion_requested` |
| **Jobs** | Montar o arquivo de exportação (JSON + CSV, link válido por 7 dias); executar a exclusão (cascata no banco, arquivos, contas vinculadas, pseudonimização da auditoria) |
| **Externo** | Provedor de identidade gerenciado (login com e-mail/senha e social). Senhas nunca passam pela API do PISH |

### 3.3 Dispositivos e OTA

| Item | Descrição |
|---|---|
| **Responsabilidade** | Registro de fábrica (serial + chave pública); *claim* com prova de posse; **verificação das assinaturas** dos relatórios (com contador contra repetição); assinatura dos vínculos e manifestos com a chave da nuvem (guardada em KMS); configurações; status e saúde; versões de firmware e liberação gradual |
| **Endpoints** | `POST /v1/devices/claim`, `GET/PATCH/DELETE /v1/devices/{id}`, `GET /v1/devices/{id}/firmware/latest` (o app baixa a imagem assinada e a transfere via Bluetooth) |
| **Dados** | `device.*` |
| **Eventos** | Publica `device.claimed`, `device.unclaimed`, `device.settings_changed`, `firmware.released` |
| **Jobs** | Avaliador de *rollout* (a cada hora): aumenta o percentual se a taxa de falha de instalação ficar abaixo do limite, ou pausa a liberação |

### 3.4 Fontes de gosto (integrações)

| Item | Descrição |
|---|---|
| **Responsabilidade** | Conectores `TasteSource`: quiz, arquivo de dados do Spotify, Last.fm, ListenBrainz (e Spotify via API só para exibição no protótipo); renovação de tokens; importação inicial e incremental; **resolução de entidades** (casar "artista/faixa" com MusicBrainz e com o catálogo) |
| **Endpoints** | `GET /v1/taste/sources`, `POST /v1/taste/sources/{provider}/connect`, `GET /v1/taste/sources/{provider}/callback`, `DELETE /v1/taste/sources/{provider}`, `POST /v1/taste/imports`, `POST /v1/taste/quiz`, `GET /v1/taste/profile`, `PUT /v1/taste/preferences` |
| **Dados** | `taste.linked_accounts`, `taste.import_jobs`, `taste.signals`, `taste.user_preferences` |
| **Eventos** | Consome `taste.import_requested`. Publica `taste.import_completed` |
| **Regras** | Desconectar uma fonte apaga os sinais dela (RN-08); o arquivo enviado é apagado após o processamento; dados da API do Spotify nunca são persistidos como sinais |

### 3.5 Catálogo e ingestão

| Item | Descrição |
|---|---|
| **Responsabilidade** | Conectores `ContentProvider` (Jamendo, podcasts via Podcast Index + RSS, LibriVox); aplicar as regras de licença (RN-06); deduplicar (MusicBrainz, AcoustID); busca textual; assinaturas de podcasts |
| **Endpoints** | `GET /v1/catalog/search`, `GET /v1/catalog/items/{id}`, `GET /v1/catalog/artists/{id}`, `GET /v1/podcasts/search`, `POST/DELETE /v1/podcasts/subscriptions` |
| **Dados** | `catalog.*`, `library.podcast_subscriptions` |
| **Eventos** | Publica `catalog.item_ingested`, `podcast.new_episode` |
| **Jobs** | Consulta de feeds a cada hora (GET condicional com ETag e Last-Modified); ingestão semanal de catálogo aberto |
| **Evolução** | Busca com trigramas no PostgreSQL no MVP; migrar para um motor de busca dedicado só se o catálogo e a latência exigirem |

### 3.6 Processamento de mídia

| Item | Descrição |
|---|---|
| **Responsabilidade** | Baixar o original do provedor; **transcodificar** para os perfis dos dispositivos (padrão: **Opus 96 kbps, 48 kHz**, pequeno porque tudo chega por Bluetooth; alternativa: MP3 128 kbps); medir loudness (EBU R128) e calcular o ganho; gerar a impressão digital acústica (Chromaprint); extrair **features** (BPM, tom, energia, humor com Essentia) e **embeddings** (CLAP); publicar no armazenamento de objetos |
| **Dados** | `catalog.media_files`, `catalog.audio_features`, `catalog.media_embeddings` |
| **Eventos** | Consome `catalog.item_ingested`. Publica `media.processed` |
| **Computação** | Workers de CPU (FFmpeg, Essentia). GPU opcional para embeddings em grande volume. Processa uma vez por item e reprocessa só quando um modelo muda |
| **Observação** | Episódios de podcast **não** passam por aqui no MVP: o celular baixa direto do publicador e pode recomprimi-los para voz antes de transferir |

### 3.7 Recomendação (IA)

| Item | Descrição |
|---|---|
| **Responsabilidade** | Construir o perfil de gosto (centróides, "modos", afinidades); gerar candidatos (similaridade vetorial, artistas relacionados); ranquear; **selecionar sob restrição de armazenamento**; montar playlists de contexto; registrar as explicações |
| **Endpoints** | `GET /v1/recommendations/preview?device_id=`, `POST /v1/feedback` |
| **Dados** | `taste.profiles`, `taste.profile_clusters`, `taste.item_stats`, `taste.recommendation_runs`, `taste.recommendation_items` |
| **Fronteira** | **Não escreve direto no estado desejado.** Propõe itens ao módulo de Biblioteca, que aplica as regras (fixados, lápides, cotas, rotação) |
| **Jobs** | Execução diária por dispositivo, **antes da janela de sincronização** no fuso do usuário |
| **Detalhes** | [09 — IA e recomendação](09-ia-e-recomendacao.md) |

### 3.8 Assistente (LLM)

*(v2)*

| Item | Descrição |
|---|---|
| **Responsabilidade** | Traduzir pedidos em linguagem natural numa **intenção estruturada** (JSON validado por esquema); acionar a Recomendação; devolver uma prévia; aplicar só após a confirmação do usuário |
| **Endpoints** | `POST /v1/assistant/requests`, `POST /v1/assistant/requests/{id}/confirm` |
| **Dados** | `taste.assistant_requests` (retenção de 90 dias) |
| **Proteções** | Limite de pedidos por usuário/dia; limite de tokens; o LLM **não** escolhe faixas nem executa ações, apenas produz filtros; registro de custo por pedido |
| **Externo** | Provedor de LLM atrás de uma interface própria (`AssistantModel`), que permite trocar de modelo ou de provedor |

### 3.9 Biblioteca e sincronização

| Item | Descrição |
|---|---|
| **Responsabilidade** | Manter o **estado desejado** (regras RN-01 a RN-12); receber ações idempotentes (`change_id`); materializar assinaturas de podcasts; gerar o **manifesto delta** por versão; assinar URLs; receber relatórios e o inventário; reconciliar |
| **Endpoints (app)** | `GET /v1/devices/{id}/items`, `POST /v1/devices/{id}/items`, `PATCH/DELETE /v1/devices/{id}/items/{item_id}`, `GET /v1/devices/{id}/storage`, `POST /v1/devices/{id}/sync-requests`, `GET /v1/devices/{id}/sync-sessions`, `/v1/playlists/...` |
| **Endpoints (app, em nome do dispositivo)** | `POST /v1/devices/{id}/sync`, `POST /v1/devices/{id}/sync/{session_id}/report`, `POST /v1/devices/{id}/inventory` |
| **Assinatura e orçamento** | Assina o manifesto para o dispositivo, gera URLs de download para o celular e calcula o **orçamento de transferência** a partir da vazão medida nas sessões anteriores ([04 §6.5](04-arquitetura.md#65-orçamento-de-transferência)) |
| **Dados** | `library.*` |
| **Eventos** | Publica `library.item_added`, `library.item_removed`, `sync.manifest_changed`, `sync.session_completed` |
| **Detalhes** | Algoritmo em [04 §6](04-arquitetura.md#6-modelo-de-sincronização); contratos em [10 §4](10-interfaces-e-protocolos.md#4-protocolo-de-sincronização-dispositivo--nuvem) |

### 3.10 Telemetria

| Item | Descrição |
|---|---|
| **Responsabilidade** | Receber lotes de eventos do dispositivo (validar, deduplicar, gravar nas partições); agregar em `taste.item_stats`; calcular métricas de produto (acerto da sincronização, pulos, conclusão) e de saúde da frota |
| **Endpoints** | `POST /v1/devices/{id}/events` (lote assinado pelo dispositivo, repassado pelo app) |
| **Dados** | `telemetry.*`, `taste.item_stats` |
| **Eventos** | Publica `telemetry.batch_received` |
| **Jobs** | Agregação a cada hora; manutenção das partições (diária) |
| **Privacidade** | Só coleta com o consentimento `telemetry`. Sem ele, o dispositivo guarda os sinais **localmente** para o aleatório inteligente e não os envia |

### 3.11 Notificações

| Item | Descrição |
|---|---|
| **Responsabilidade** | Enviar push (FCM, que também entrega no iOS via APNs) com modelos em pt-BR, agrupamento, horário de silêncio e preferências do usuário |
| **Eventos** | Consome `sync.session_completed`, `podcast.new_episode`, `firmware.released`, `taste.import_completed` |
| **Dados** | `identity.push_tokens` |

### 3.12 Observabilidade e operação

| Item | Descrição |
|---|---|
| **Logs** | JSON estruturado, com ID de requisição, de usuário (pseudonimizado) e de dispositivo |
| **Métricas** | Latência e erros da API; taxa de sucesso das sincronizações; **vazão Bluetooth medida por plataforma (iOS/Android) e por canal (L2CAP, GATT, SPP)**; dias sem sincronizar; bytes por sincronização; falhas de hash e de assinatura; fila (tamanho e idade); custo de LLM por dia |
| **Rastreamento** | OpenTelemetry da borda até os workers |
| **Alertas** | Taxa de sucesso das sincronizações < 95%; fila parada há mais de 15 min; aumento de falhas de OTA; erros 5xx > 1% |
| **Operação** | Painel administrativo (suporte: status de um dispositivo, reenvio de manifesto, liberação de firmware); *feature flags* |

## 4. Comunicação assíncrona (eventos)

**Padrão:** a mudança e o evento são gravados na **mesma transação** (`ops.outbox_events`). Um publicador lê a outbox e envia para a fila. Os consumidores são **idempotentes** (guardam o ID do evento já processado), fazem novas tentativas com recuo exponencial e mandam para uma **fila de mensagens mortas** (DLQ) depois de N falhas.

| Evento | Produtor | Consumidores | Conteúdo principal |
|---|---|---|---|
| `user.registered` | Identidade | Notificações | `user_id` |
| `privacy.deletion_requested` | Identidade | Worker LGPD | `user_id`, prazo |
| `device.claimed` | Dispositivos | Biblioteca, Notificações | `device_id`, `user_id` |
| `taste.import_requested` | Fontes de gosto | Worker de importação | `job_id`, fonte |
| `taste.import_completed` | Worker de importação | Recomendação, Notificações | `user_id`, estatísticas |
| `catalog.item_ingested` | Catálogo | Processamento de mídia | `media_item_id`, provedor |
| `media.processed` | Processamento de mídia | Recomendação | `media_item_id`, perfis gerados |
| `podcast.new_episode` | Catálogo | Biblioteca, Notificações | `podcast_id`, `media_item_id` |
| `library.item_removed` | Biblioteca | Recomendação | `device_id`, `media_item_id`, ator |
| `sync.manifest_changed` | Biblioteca | Notificações (push silencioso para o app pré-baixar) | `device_id`, versão |
| `sync.session_completed` | Biblioteca | Notificações, Telemetria | resumo da sessão |
| `telemetry.batch_received` | Telemetria | Recomendação | `device_id`, período |
| `firmware.released` | Dispositivos | Notificações | versão, canal |

## 5. Jobs agendados

| Job | Frequência | Módulo | O que faz |
|---|---|---|---|
| `podcast_poll` | A cada 1 h | Catálogo | Busca episódios novos (GET condicional) |
| `catalog_ingest` | Semanal | Catálogo | Importa novidades dos catálogos abertos |
| `taste_import_incremental` | Diário | Fontes de gosto | Novas escutas do Last.fm e do ListenBrainz |
| `token_refresh` | A cada 30 min | Fontes de gosto | Renova tokens perto de expirar |
| `telemetry_aggregate` | A cada 1 h | Telemetria | Atualiza `item_stats` e as métricas |
| `recommendation_daily` | Diário, por fuso | Recomendação | Recalcula o estado desejado ~2 h antes da janela de sincronização |
| `firmware_rollout` | A cada 1 h | Dispositivos | Avança ou pausa a liberação gradual |
| `partitions_maintenance` | Diário | Telemetria | Cria as partições futuras e descarta as vencidas |
| `retention_purge` | Diário | Todos | Apaga dados expirados ([07 §8](07-banco-de-dados.md#8-retenção-de-dados)) |
| `privacy_requests` | Contínuo (fila) | Identidade | Exportações e exclusões (prazo ≤ 15 dias) |
| `restore_test` | Mensal | Operação | Restaura um backup em ambiente isolado e confere a integridade |

## 6. Mapeamento para provedores

| Capacidade | **Enxuta (MVP, recomendada)** | AWS | Google Cloud | Azure |
|---|---|---|---|---|
| Contêineres (API e workers) | Fly.io, Render ou Railway | ECS Fargate | Cloud Run | Container Apps |
| PostgreSQL + pgvector | Supabase ou Neon | RDS/Aurora PostgreSQL | Cloud SQL para PostgreSQL / AlloyDB | Azure Database for PostgreSQL |
| Armazenamento de objetos | **Cloudflare R2** (sem custo de saída) | S3 | Cloud Storage | Blob Storage |
| CDN | Cloudflare | CloudFront | Cloud CDN | Front Door |
| Fila | Redis gerenciado (ex.: Upstash) | SQS + DLQ | Pub/Sub ou Cloud Tasks | Service Bus |
| Agendador | Cron da plataforma de contêineres | EventBridge Scheduler | Cloud Scheduler | Container Apps Jobs |
| Identidade | Supabase Auth ou Firebase Auth | Cognito | Identity Platform | Entra External ID |
| Segredos e chaves | Cofre da plataforma (ex.: Doppler, Infisical) | Secrets Manager + KMS | Secret Manager + Cloud KMS | Key Vault |
| Chave que assina os manifestos (ECDSA P-256) | KMS de um provedor (ex.: AWS KMS) | AWS KMS | Cloud KMS | Key Vault |
| Push | FCM | FCM | FCM | FCM |
| Observabilidade | Sentry + Grafana Cloud | CloudWatch + X-Ray | Cloud Logging, Monitoring e Trace | Azure Monitor + Application Insights |
| LLM (v2) | API da Anthropic (Claude) | Amazon Bedrock (Claude) | Vertex AI (Claude) | Microsoft Foundry (Claude) |
| Região Brasil | Conferir a disponibilidade de São Paulo em cada serviço | sa-east-1 (São Paulo) | southamerica-east1 (São Paulo) | Brazil South |

> **Recomendação:** começar pela coluna **Enxuta**, que tem custo quase zero no piloto e pouca operação, e manter tudo portátil (contêineres, PostgreSQL padrão, API S3). Se o produto crescer ou precisar de contratos corporativos, migrar para AWS ou Google Cloud mantendo o **armazenamento de áudio num provedor sem custo de saída**.

## 7. Implantação

### 7.1 MVP (stack enxuta)

```mermaid
flowchart LR
  subgraph clientes["Celular"]
    app["App mobile<br/>ponte do dispositivo"]
  end
  dev["Dispositivo PISH<br/>só Bluetooth"]
  subgraph cf["Cloudflare"]
    dns["DNS + WAF"]
    cdn["CDN"]
    r2[("R2<br/>áudio e firmware")]
  end
  subgraph run["Plataforma de contêineres"]
    api["API FastAPI<br/>2 ou mais instâncias"]
    wk["Workers"]
    cron["Cron"]
  end
  subgraph dados["Dados gerenciados"]
    pg[("PostgreSQL + pgvector")]
    redis[("Redis - fila")]
  end
  subgraph terceiros["Terceiros"]
    auth["Provedor de identidade"]
    fcm["FCM"]
    llm["LLM"]
    obs["Sentry e Grafana Cloud"]
  end
  app --> dns
  dns --> api
  app -->|"URL assinada"| cdn
  cdn --> r2
  app <-->|"Bluetooth"| dev
  api --> pg
  api --> redis
  cron --> redis
  redis --> wk
  wk --> pg
  wk --> r2
  wk --> fcm
  api --> llm
  app --> auth
  api -.-> obs
  wk -.-> obs
```

### 7.2 Referência em escala (AWS)

```mermaid
flowchart TB
  cli["App no celular<br/>ponte dos dispositivos"] --> r53["Route 53"]
  r53 --> waf["WAF"]
  cli -->|"download de áudio"| cfr["CloudFront"]
  subgraph aws["AWS sa-east-1 - São Paulo"]
    waf --> alb["Application Load Balancer"]
    subgraph vpc["VPC - sub-redes privadas em 2 zonas"]
      api["ECS Fargate<br/>API"]
      wk["ECS Fargate<br/>workers"]
      rds[("RDS PostgreSQL<br/>Multi-AZ + pgvector")]
    end
    alb --> api
    api --> rds
    api --> sqs[["SQS + DLQ"]]
    sch["EventBridge Scheduler"] --> sqs
    sqs --> wk
    wk --> rds
    wk --> s3[("S3<br/>áudio, firmware, exportações")]
    cfr --> s3
    sm["Secrets Manager + KMS"] -.-> api
    sm -.-> wk
    api -.-> cw["CloudWatch + X-Ray"]
    wk -.-> cw
    api --> cog["Cognito"]
    wk --> bed["Bedrock"]
  end
```

### 7.3 Ambientes e entrega

| Ambiente | Uso | Dados |
|---|---|---|
| `dev` | Desenvolvimento local (Docker Compose: API, worker, PostgreSQL com pgvector, Redis, MinIO) | Fictícios |
| `staging` | Testes integrados, dispositivos de teste, canal de firmware `beta` | Fictícios ou anonimizados |
| `prod` | Usuários reais | Reais (LGPD) |

- **CI/CD:** GitHub Actions: lint, testes, migrações em banco efêmero, build de imagem, deploy em `staging` e promoção manual para `prod`.
- **Firmware:** build reproduzível, assinatura em ambiente protegido (a chave de assinatura nunca vai para o CI comum) e publicação no canal `beta` antes do `stable`.

## 8. Estimativa de custos

**Premissas:** cada usuário ativo recebe ~1 GB/mês de áudio em Opus (~10 músicas novas por dia; podcasts vêm direto dos publicadores); catálogo de 10 mil faixas no piloto, 50 mil depois e 200 mil em escala; ~40 eventos/usuário/dia; stack enxuta ([§6](#6-mapeamento-para-provedores)).

| Item (US$/mês) | 50 usuários (piloto) | 1.000 usuários | 10.000 usuários |
|---|---|---|---|
| Contêineres (API + workers) | 10–30 | 50–150 | 300–800 |
| PostgreSQL gerenciado | 0–25 | 25–100 | 200–600 |
| Fila (Redis) | 0–10 | 10–30 | 50–150 |
| Armazenamento de áudio (R2, US$ 0,015/GB) | < 1 (~30 GB) | ~2 (~145 GB) | ~9 (~580 GB) |
| Tráfego de saída (R2) | 0 | 0 | 0 |
| Observabilidade | 0 (planos gratuitos) | 0–50 | 100–300 |
| Push (FCM) | 0 | 0 | 0 |
| **Total sem LLM** | **~10–70** | **~90–330** | **~660–1.860** |
| **Por usuário** | — | **~0,09–0,33** | **~0,07–0,19** |

**Se o áudio saísse pela CDN da AWS:** +~US$ 0 no piloto e com 1.000 usuários (dentro do 1 TB gratuito) e +~US$ 1.000 por mês com 10.000 usuários. É por isso que o armazenamento sem custo de saída importa na escala. Os arquivos Opus, menores, também reduzem esse custo.

### Custo do assistente (LLM, v2)

Premissa: ~1.500 tokens de entrada (instruções + esquema + pedido) e ~300 de saída por pedido. Tokens de raciocínio contam como saída; para essa tarefa simples, use esforço baixo. Faixas de preço da API da Anthropic (Claude) em set/2026; os modelos e preços atuais estão na documentação do provedor.

| Faixa de modelo | Preço (entrada / saída por milhão de tokens) | Custo por pedido | 1.000 usuários × 10 pedidos/mês |
|---|---|---|---|
| Topo de linha | US$ 5 / US$ 25 | ~US$ 0,015 | ~US$ 150 |
| Intermediário | US$ 2 / US$ 10 | ~US$ 0,006 | ~US$ 60 |
| Econômico | US$ 1 / US$ 5 | ~US$ 0,003 | ~US$ 30 |

- **Ponto de partida:** o modelo topo de linha, pela qualidade. Antes de escalar, montar um **conjunto de avaliação** (pedidos reais em pt-BR com a intenção esperada) e medir se um modelo mais barato mantém a qualidade. Essa troca é uma decisão de custo da equipe, baseada na medição.
- **Reduções sem perder qualidade:** *prompt caching* para a parte fixa (instruções + esquema JSON), que faz a maior parte da entrada ser cobrada a uma fração do preço normal; **API de lotes** (50% mais barata) para tarefas sem pressa, como nomes e descrições das playlists semanais.
- **Explicações "por que esta música?"** usam **modelos de texto** (templates) preenchidos com as razões estruturadas. Custo zero e sem risco de o modelo inventar motivos.

> Resumo: no piloto, a nuvem cabe em **dezenas de dólares por mês**. Os custos que crescem com o uso são tráfego de áudio (resolvido com R2), banco e, na v2, LLM (controlado por limites e pela escolha medida do modelo).
