# 13 — Registro de decisões de arquitetura (ADRs)

> **Status:** a ADR-012 foi **aceita** (decisões da equipe). As demais estão **propostas**: a equipe deve aprová-las, ajustá-las ou rejeitá-las e atualizar o status.
>
> Formato: contexto → decisão → consequências → alternativas. Uma decisão nova que substitua outra deve referenciar a anterior ("substitui ADR-00X") em vez de apagá-la.

| ADR | Decisão | Status |
|---|---|---|
| [ADR-001](#adr-001--spotify-como-fonte-opcional-de-gosto-nunca-de-áudio) | Spotify como fonte opcional de gosto, nunca de áudio | Proposta |
| [ADR-002](#adr-002--provedores-de-conteúdo-e-fontes-de-gosto-plugáveis) | Provedores de conteúdo e fontes de gosto plugáveis | Proposta |
| [ADR-003](#adr-003--wi-fi-para-baixar-ble-para-controlar) | Wi-Fi para baixar, BLE para controlar | Proposta |
| [ADR-004](#adr-004--sincronização-declarativa) | Sincronização declarativa | Proposta |
| [ADR-005](#adr-005--monólito-modular-na-nuvem) | Monólito modular na nuvem | Proposta |
| [ADR-006](#adr-006--postgresql--pgvector-como-banco-principal) | PostgreSQL + pgvector como banco principal | Proposta |
| [ADR-007](#adr-007--esp32-clássico-no-protótipo) | ESP32 clássico no protótipo | Proposta |
| [ADR-008](#adr-008--transcodificação-na-nuvem-para-um-perfil-por-dispositivo) | Transcodificação na nuvem para um perfil por dispositivo | Proposta |
| [ADR-009](#adr-009--llm-como-interface-não-como-motor-de-recomendação) | LLM como interface, não como motor de recomendação | Proposta |
| [ADR-010](#adr-010--arquivos-próprios-não-passam-pela-nuvem-no-mvp) | Arquivos próprios não passam pela nuvem no MVP | Proposta |
| [ADR-011](#adr-011--áudio-em-armazenamento-sem-custo-de-saída) | Áudio em armazenamento sem custo de saída | Proposta |
| [ADR-012](#adr-012--dispositivo-autônomo-áudio-para-o-fone-só-por-bluetooth) | Dispositivo autônomo; áudio para o fone só por Bluetooth | **Aceita** |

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

## ADR-003 — Wi-Fi para baixar, BLE para controlar

- **Contexto:** o dispositivo precisa baixar as músicas sozinho, sem o celular (ADR-012). Copiar arquivos do celular por BLE renderia dezenas de kB/s: uma biblioteca levaria horas e exigiria o celular por perto.
- **Decisão:** o dispositivo baixa os arquivos da CDN via **Wi-Fi**, com URLs assinadas. O **BLE** fica para comandos, status e configuração quando o celular está perto. Os arquivos próprios vão por Wi-Fi local (HTTP autenticado por token entregue via BLE). O **áudio para o fone é sempre Bluetooth Clássico** (ADR-012).
- **Consequências:** (+) sincronizações de minutos em vez de horas; (+) o celular não precisa ficar perto, nem para baixar nem para tocar. (−) exige configurar o Wi-Fi no dispositivo; (−) coexistência de rádio (mitigada sincronizando na carga); (−) fora de um Wi-Fi conhecido, o dispositivo só toca o que já tem.
- **Alternativas:** tudo via BLE com o celular como ponte (lento e dependente do celular por perto, o que contraria a ADR-012); rede móvel (4G) no dispositivo (baixa em qualquer lugar, mas encarece e gasta bateria; opção futura).

## ADR-004 — Sincronização declarativa

- **Contexto:** app (online e offline), IA e o próprio dispositivo alteram a biblioteca, e comandos podem chegar repetidos ou fora de ordem.
- **Decisão:** a nuvem mantém o **estado desejado** versionado; o dispositivo relata o **estado real**; a reconciliação gera um manifesto delta. Ações têm `change_id` idempotente. Regras: usuário > IA, fixados nunca saem, remoções geram lápides.
- **Consequências:** (+) convergência garantida e fácil de testar; (+) tolerância a falhas e a reenvios. (−) mais conceitos para a equipe aprender; (−) exige inventário completo quando há divergência.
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

## ADR-007 — ESP32 clássico no protótipo

- **Contexto:** a ADR-012 exige áudio por Bluetooth, e o A2DP (fones comuns) exige Bluetooth Clássico, que só o ESP32 clássico tem na família Espressif. Também são necessários Wi-Fi (para baixar sozinho) e BLE (para o app).
- **Decisão:** módulo ESP32-WROVER-E (com PSRAM), ESP-IDF no firmware (Arduino/PlatformIO só na prova de conceito).
- **Consequências:** (+) um único chip resolve áudio, Wi-Fi e BLE; (+) ecossistema grande e barato; (+) módulos pré-certificados. (−) consumo alto para um relógio; (−) rádio compartilhado; (−) chip de geração mais antiga.
- **Alternativas:** ESP32-S3 (sem Bluetooth Clássico, então não serve); **Raspberry Pi Pico 2 W** (Wi-Fi + Bluetooth 5.2 dual-mode, BTstack com A2DP Source e licença comercial incluída: troca direta se o ESP32 não atender); **dois chips**, um com Wi-Fi e um SoC de áudio Bluetooth de baixo consumo (ex.: Infineon CYW20721), se a autonomia exigir; nRF5340 com LE Audio (só fones compatíveis; candidato para a v2); Linux embarcado (consumo alto demais).

## ADR-008 — Transcodificação na nuvem para um perfil por dispositivo

- **Contexto:** as fontes chegam em formatos, taxas de amostragem e volumes variados; decodificar e reamostrar tudo no ESP32 custa CPU e bateria.
- **Decisão:** a nuvem converte cada item para o perfil do dispositivo (ex.: MP3 192 kbps, 44,1 kHz, estéreo), calcula a normalização de volume (EBU R128) e envia o ganho no manifesto.
- **Consequências:** (+) firmware mais simples e eficiente; (+) volume consistente; (+) tamanho previsível para a seleção por armazenamento. (−) custo de processamento e armazenamento na nuvem; (−) podcasts baixados direto da origem ficam fora dessa padronização (o dispositivo precisa aceitar MP3 e AAC).
- **Alternativas:** tocar o arquivo original (firmware complexo e consumo maior).

## ADR-009 — LLM como interface, não como motor de recomendação

- **Contexto:** LLMs entendem bem pedidos em linguagem natural, mas podem inventar faixas, não conhecem o catálogo licenciado e têm custo por uso.
- **Decisão:** o LLM converte o pedido numa intenção estruturada (JSON validado por esquema); o motor de recomendação escolhe as faixas no catálogo permitido; o usuário confirma antes de aplicar. As explicações usam modelos de texto, não LLM.
- **Consequências:** (+) sem alucinação de faixas; (+) custo e latência previsíveis; (+) fácil trocar de modelo. (−) pedidos muito criativos ficam limitados ao vocabulário de filtros.
- **Alternativas:** o LLM escolhe as faixas diretamente (inventa itens e ignora licenças); nenhum LLM (perde uma interface natural e diferenciada).

## ADR-010 — Arquivos próprios não passam pela nuvem no MVP

- **Contexto:** guardar os arquivos do usuário na nuvem traz custo, dúvidas jurídicas (cópia privada) e mais responsabilidade de segurança.
- **Decisão:** os arquivos vão do celular direto ao dispositivo via Wi-Fi local. A nuvem recebe, no máximo, metadados mínimos, e só com consentimento.
- **Consequências:** (+) menos custo, risco e responsabilidade; (+) privacidade. (−) a IA não consegue fazer rodízio automático dos arquivos próprios (só sugerir); (−) a transferência exige celular e dispositivo na mesma rede.
- **Alternativas:** cofre pessoal na nuvem (avaliar no futuro, com análise jurídica).

## ADR-011 — Áudio em armazenamento sem custo de saída

- **Contexto:** o tráfego de download de áudio cresce linearmente com os usuários e é o maior custo variável ([08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos)).
- **Decisão:** guardar e servir o áudio a partir de um armazenamento compatível com S3 **sem cobrança de egress** (ex.: Cloudflare R2), atrás de CDN, com URLs assinadas.
- **Consequências:** (+) custo de tráfego perto de zero; (+) API S3 portátil. (−) mais um fornecedor além da nuvem principal, caso o restante fique em AWS, GCP ou Azure.
- **Alternativas:** S3 + CloudFront (1 TB/mês gratuito, depois ~US$ 0,11/GB na América do Sul); CDN com plano de preço fixo (avaliar quando houver volume).

## ADR-012 — Dispositivo autônomo; áudio para o fone só por Bluetooth

- **Status:** **Aceita** (decisões da equipe).
- **Contexto:** o PISH é um player vestível para ouvir música longe do celular: correndo, treinando ou se deslocando.
- **Decisão:**
  1. O áudio vai para o fone **sempre por Bluetooth** (A2DP). É inegociável: se um chip não permitir, troca-se o chip.
  2. O dispositivo é **autônomo**: baixa as músicas sozinho (Wi-Fi, ADR-003), guarda no microSD e toca **sem o celular, a qualquer distância dele**. O celular é só o controle remoto: BLE de perto, nuvem de longe.
- **Consequências:** (+) experiência realmente sem celular; (+) o celular pode ficar em casa, sem bateria ou desligado sem afetar a reprodução nem a sincronização. (−) o dispositivo precisa de Wi-Fi próprio e de energia para baixar; (−) comandos feitos de longe só valem na próxima conexão Wi-Fi do dispositivo; (−) o chip precisa de Bluetooth Clássico, o que restringe as opções (ESP32 clássico, Pico 2 W ou dois chips; ver ADR-007).
- **Alternativas descartadas:** celular como ponte de dados (depende do celular por perto); fone com fio (fora da visão do produto).
