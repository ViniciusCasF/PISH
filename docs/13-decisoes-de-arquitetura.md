# 13 — Registro de decisões de arquitetura (ADRs)

> **Status:** a ADR-003 foi **aceita** pela equipe (decisão inegociável). As demais estão **propostas**: a equipe deve aprová-las, ajustá-las ou rejeitá-las e atualizar o status.
>
> Formato: contexto → decisão → consequências → alternativas. Uma decisão nova que substitua outra deve referenciar a anterior ("substitui ADR-00X") em vez de apagá-la.

| ADR | Decisão | Status |
|---|---|---|
| [ADR-001](#adr-001--spotify-como-fonte-opcional-de-gosto-nunca-de-áudio) | Spotify como fonte opcional de gosto, nunca de áudio | Proposta |
| [ADR-002](#adr-002--provedores-de-conteúdo-e-fontes-de-gosto-plugáveis) | Provedores de conteúdo e fontes de gosto plugáveis | Proposta |
| [ADR-003](#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte) | Tudo por Bluetooth: o celular é a ponte | **Aceita** |
| [ADR-004](#adr-004--sincronização-declarativa) | Sincronização declarativa | Proposta |
| [ADR-005](#adr-005--monólito-modular-na-nuvem) | Monólito modular na nuvem | Proposta |
| [ADR-006](#adr-006--postgresql--pgvector-como-banco-principal) | PostgreSQL + pgvector como banco principal | Proposta |
| [ADR-007](#adr-007--microcontrolador-bluetooth-dual-mode-escolhido-por-medição) | Microcontrolador Bluetooth dual-mode, escolhido por medição | Proposta |
| [ADR-008](#adr-008--transcodificação-na-nuvem-para-um-perfil-compacto) | Transcodificação na nuvem para um perfil compacto | Proposta |
| [ADR-009](#adr-009--llm-como-interface-não-como-motor-de-recomendação) | LLM como interface, não como motor de recomendação | Proposta |
| [ADR-010](#adr-010--arquivos-próprios-não-passam-pela-nuvem-no-mvp) | Arquivos próprios não passam pela nuvem no MVP | Proposta |
| [ADR-011](#adr-011--áudio-em-armazenamento-sem-custo-de-saída) | Áudio em armazenamento sem custo de saída | Proposta |
| [ADR-012](#adr-012--manifestos-e-relatórios-assinados-ponta-a-ponta) | Manifestos e relatórios assinados ponta a ponta | Proposta |

---

## ADR-001 — Spotify como fonte opcional de gosto, nunca de áudio

- **Contexto:** a ideia original baixava músicas das playlists do Spotify. O Spotify não fornece áudio a terceiros, proíbe capturar o conteúdo e proíbe usar dados da plataforma para treinar ou alimentar modelos de IA. A API ficou restrita a 5 usuários por app em modo de desenvolvimento (apps novos), e a produção exige 250 mil usuários ativos mensais.
- **Decisão:** nenhum áudio vem do Spotify. O gosto vem do uso no dispositivo, do quiz, do arquivo "Baixar seus dados" enviado pelo usuário e do Last.fm/ListenBrainz. A API do Spotify, se usada, fica restrita ao protótipo e serve apenas para **exibir** sugestões no quiz, sem persistir dados.
- **Consequências:** (+) projeto viável e sem risco jurídico com o Spotify; (+) dados de primeira mão como ativo principal. (−) o catálogo de áudio fica limitado a fontes abertas no MVP (risco R-01); (−) a importação por arquivo é manual e lenta.
- **Alternativas:** baixar/ripar do Spotify (ilegal); usar a API para alimentar a IA (viola os termos e não escala); parceria oficial de hardware (só para empresas com tração: Caminho C).

## ADR-002 — Provedores de conteúdo e fontes de gosto plugáveis

- **Contexto:** as fontes de áudio e de gosto têm termos, custos e disponibilidade que mudam.
- **Decisão:** interfaces `ContentProvider` (buscar, metadados, licença, arquivo) e `TasteSource` (conectar, importar, desconectar), com cada integração implementada como um adaptador isolado. A licença é registrada por item.
- **Consequências:** (+) trocar ou adicionar fontes sem mexer no núcleo; (+) conformidade auditável por item. (−) um pouco mais de código de abstração no início.
- **Alternativas:** integrar cada fonte diretamente no fluxo principal (acoplamento e risco).

## ADR-003 — Tudo por Bluetooth: o celular é a ponte

- **Status:** **Aceita.** Decisão da equipe, inegociável: o áudio passa só por Bluetooth. Se o microcontrolador não permitir, troca-se o microcontrolador (ADR-007).
- **Contexto:** a proposta anterior usava Wi-Fi no dispositivo para baixar as músicas direto da nuvem. A equipe decidiu que todo o áudio chega ao dispositivo por Bluetooth.
- **Decisão:**
  - O dispositivo tem **só Bluetooth**: Clássico (A2DP/AVRCP) para o fone e BLE para o celular. **Sem Wi-Fi.**
  - O **app é a ponte**: consulta a nuvem em nome do dispositivo, pré-baixa o conteúdo num cache do celular e o transfere por BLE (L2CAP CoC; GATT como alternativa; SPP opcional no Android).
  - Firmware, relatórios e eventos também passam pelo app.
  - As transferências acontecem de preferência à noite, com o dispositivo carregando e sem tocar.
- **Consequências:** (+) hardware mais simples, barato e econômico; (+) nenhuma rede para configurar; (+) sem acesso direto à internet, menor superfície de ataque; (+) uma tecnologia de rádio a menos para homologar. (−) vazão de ~40–175 KB/s conforme o celular e o chip, com a primeira carga levando algumas noites; (−) o celular precisa ficar perto do dispositivo; (−) o iOS pode suspender o app em segundo plano; (−) o app fica mais complexo (cache, fila, segundo plano).
- **Mitigações:** chip com LE 2M PHY (ADR-007), arquivos Opus (ADR-008), orçamento de transferência na IA, retomada por blocos e assinaturas ponta a ponta (ADR-012).
- **Alternativas consideradas:** Wi-Fi no dispositivo (proposta anterior, descartada pela equipe); USB ou troca manual do cartão (fora da visão do produto).

## ADR-004 — Sincronização declarativa

- **Contexto:** app (online e offline), IA e o próprio dispositivo alteram a biblioteca, e comandos podem chegar repetidos ou fora de ordem, agora sempre através do app.
- **Decisão:** a nuvem mantém o **estado desejado** versionado; o dispositivo relata o **estado real**; a reconciliação gera um manifesto delta. Ações têm `change_id` idempotente. Regras: usuário > IA, fixados nunca saem, remoções geram lápides.
- **Consequências:** (+) convergência garantida e fácil de testar; (+) tolerância a falhas, reenvios e transferências interrompidas. (−) mais conceitos para a equipe aprender; (−) exige inventário completo quando há divergência.
- **Alternativas:** comandos imperativos ("baixe X", "apague Y") sem estado. É mais simples no começo, mas frágil com falhas e conflitos.

## ADR-005 — Monólito modular na nuvem

- **Contexto:** equipe pequena, produto em validação, orçamento curto.
- **Decisão:** um serviço de API (Python/FastAPI) dividido em módulos com *schemas* próprios no banco, mais workers para tarefas assíncronas, comunicação por eventos via outbox e contêineres portáteis.
- **Consequências:** (+) simples de desenvolver, implantar e depurar; (+) baixo custo; (+) fronteiras claras permitem extrair serviços depois. (−) exige disciplina para não acoplar módulos; (−) escala por instância inteira (suficiente para dezenas de milhares de usuários).
- **Alternativas:** microserviços desde o início (custo operacional alto); *serverless* puro (bom para partes pontuais, mas complica os jobs de mídia e ML).

## ADR-006 — PostgreSQL + pgvector como banco principal

- **Contexto:** o sistema precisa de dados relacionais consistentes (estado desejado, contas), JSON (motivos, regras) e busca por similaridade vetorial (IA).
- **Decisão:** PostgreSQL 16 gerenciado com a extensão pgvector (índice HNSW), um *schema* por módulo e telemetria particionada por mês ([schema de referência](banco-de-dados/schema.sql)).
- **Consequências:** (+) um só banco para operar; (+) transações entre estado desejado e outbox; (+) disponível em todos os grandes provedores. (−) a busca vetorial em escala muito grande pode exigir um motor dedicado no futuro.
- **Alternativas:** banco vetorial separado (mais uma peça no MVP); banco NoSQL (perde integridade relacional, que é central aqui).

## ADR-007 — Microcontrolador Bluetooth dual-mode, escolhido por medição

- **Contexto:** com a ADR-003, o chip precisa de Bluetooth Clássico (A2DP para fones comuns) **e** de BLE rápido (LE 2M PHY, DLE, L2CAP) para receber arquivos, principalmente do iPhone, que só permite BLE. O ESP32 clássico tem os dois, mas seu BLE é 4.2 (sem 2M PHY) e o consumo é alto. ESP32-S3/C3/C6 não têm Bluetooth Clássico.
- **Decisão:** usar um **SoC Bluetooth dual-mode 5.x com LE 2M PHY**. O favorito no papel é o **Infineon AIROC CYW20721** (SoC de áudio de baixo consumo, com app de referência "Watch" com A2DP Source). A escolha final vem de uma **comparação medida na Fase 0** contra o ESP32 clássico (e opcionalmente o Pico 2 W): vazão com iPhone e Android, A2DP e consumo. Se nenhum atingir as metas, avaliar dois chips (nRF5340 para BLE + transmissor Clássico).
- **Consequências:** (+) melhor vazão e autonomia (pode viabilizar o formato relógio); (+) decisão baseada em dados. (−) SDKs menos populares que o do ESP32; (−) uma rodada de avaliação antes de começar o firmware definitivo.
- **Alternativas:** ESP32 clássico direto (mais fácil, mais lento e mais gastador); LE Audio só-BLE (exige fones LE Audio, que ainda não são maioria); SoCs de áudio sob NDA (para a fase de produto).

## ADR-008 — Transcodificação na nuvem para um perfil compacto

- **Contexto:** as fontes chegam em formatos, taxas de amostragem e volumes variados. Com a ADR-003, **cada MB custa tempo de Bluetooth**, e decodificar formatos variados no microcontrolador custa CPU e bateria.
- **Decisão:** a nuvem converte cada item para o perfil do dispositivo: **Opus ~96 kbps, 48 kHz, estéreo** (padrão, livre de royalties, ~25% menor que MP3 de 128 kbps), com **MP3 128 kbps** como alternativa de compatibilidade. Ela também calcula a normalização de volume (EBU R128) e envia o ganho no manifesto. O app recomprime podcasts para voz quando possível.
- **Consequências:** (+) transferências mais curtas; (+) firmware com só dois decodificadores; (+) volume consistente. (−) custo de processamento na nuvem; (−) decodificar Opus precisa caber na CPU do chip escolhido (validar na Fase 0).
- **Alternativas:** tocar o arquivo original (arquivos maiores e firmware complexo); AAC (exige licenciamento de patentes em produto comercial).

## ADR-009 — LLM como interface, não como motor de recomendação

- **Contexto:** LLMs entendem bem pedidos em linguagem natural, mas podem inventar faixas, não conhecem o catálogo licenciado e têm custo por uso.
- **Decisão:** o LLM converte o pedido numa intenção estruturada (JSON validado por esquema); o motor de recomendação escolhe as faixas no catálogo permitido; o usuário confirma antes de aplicar. As explicações usam modelos de texto, não LLM.
- **Consequências:** (+) sem alucinação de faixas; (+) custo e latência previsíveis; (+) fácil trocar de modelo. (−) pedidos muito criativos ficam limitados ao vocabulário de filtros.
- **Alternativas:** o LLM escolhe as faixas diretamente (inventa itens e ignora licenças); nenhum LLM (perde uma interface natural e diferenciada).

## ADR-010 — Arquivos próprios não passam pela nuvem no MVP

- **Contexto:** guardar os arquivos do usuário na nuvem traz custo, dúvidas jurídicas (cópia privada) e mais responsabilidade de segurança.
- **Decisão:** os arquivos vão do celular direto ao dispositivo **por Bluetooth**, pela mesma transferência em blocos. A nuvem recebe, no máximo, metadados mínimos, e só com consentimento.
- **Consequências:** (+) menos custo, risco e responsabilidade; (+) privacidade. (−) a IA não consegue fazer rodízio automático dos arquivos próprios (só sugerir); (−) arquivos grandes demoram a transferir (o app pode converter para Opus antes).
- **Alternativas:** cofre pessoal na nuvem (avaliar no futuro, com análise jurídica).

## ADR-011 — Áudio em armazenamento sem custo de saída

- **Contexto:** mesmo com o celular como ponte, o áudio sai da nuvem para os celulares, e esse tráfego cresce linearmente com os usuários ([08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos)).
- **Decisão:** guardar e servir o áudio a partir de um armazenamento compatível com S3 **sem cobrança de egress** (ex.: Cloudflare R2), atrás de CDN, com URLs assinadas.
- **Consequências:** (+) custo de tráfego perto de zero em qualquer escala; (+) API S3 portátil. (−) mais um fornecedor além da nuvem principal, caso o restante fique em AWS, GCP ou Azure.
- **Alternativas:** S3 + CloudFront (1 TB/mês gratuito, depois ~US$ 0,11/GB na América do Sul); CDN com plano de preço fixo (avaliar quando houver volume).

## ADR-012 — Manifestos e relatórios assinados ponta a ponta

- **Contexto:** com a ADR-003, tudo entre a nuvem e o dispositivo passa pelo celular. Um app adulterado ou um celular comprometido poderia injetar conteúdo ou forjar o estado do dispositivo.
- **Decisão:** a nuvem **assina os manifestos** (ECDSA P-256, chave em KMS), e o dispositivo só aplica o que verificar com a chave pública gravada no firmware. O dispositivo **assina relatórios, inventário e eventos** com a chave de fábrica, incluindo um contador crescente, e a nuvem verifica e rejeita repetições. Formato: CBOR em envelope COSE_Sign1 (RFC 9052). O app transporta os blobs sem alterá-los.
- **Consequências:** (+) o app deixa de ser um ponto de confiança; (+) auditoria confiável do que o dispositivo realmente fez. (−) gestão de chaves (rotação da chave da nuvem via OTA); (−) custo de verificar assinaturas no microcontrolador (uma vez por sessão, aceitável).
- **Alternativas:** confiar no app autenticado (mais simples, porém frágil); canal cifrado dispositivo↔nuvem através do app (mais complexo, sem ganho relevante sobre assinaturas).
