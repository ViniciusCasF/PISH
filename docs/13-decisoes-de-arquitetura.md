# 13 — Registro de decisões de arquitetura (ADRs)

> **Status:** a ADR-003, a ADR-012, a ADR-014 e a ADR-015 foram **aceitas** (decisões da equipe). As demais estão **propostas**: a equipe deve aprová-las, ajustá-las ou rejeitá-las e atualizar o status.
>
> Formato: contexto → decisão → consequências → alternativas. Uma decisão nova que substitua outra deve referenciar a anterior ("substitui ADR-00X") em vez de apagá-la.

| ADR | Decisão | Status |
|---|---|---|
| [ADR-001](#adr-001--spotify-como-fonte-opcional-de-gosto-nunca-de-áudio) | Spotify como fonte opcional de gosto, nunca de áudio | Proposta; **substituída no protótipo pela ADR-014** |
| [ADR-002](#adr-002--provedores-de-conteúdo-e-fontes-de-gosto-plugáveis) | Provedores de conteúdo e fontes de gosto plugáveis | Proposta |
| [ADR-003](#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local) | Modo de download: o app envia as músicas pela rede Wi-Fi local | **Aceita** |
| [ADR-004](#adr-004--sincronização-declarativa) | Sincronização declarativa | Proposta |
| [ADR-005](#adr-005--monólito-modular-na-nuvem) | Monólito modular na nuvem | Proposta |
| [ADR-006](#adr-006--postgresql--pgvector-como-banco-principal) | PostgreSQL + pgvector como banco principal | Proposta |
| [ADR-007](#adr-007--esp32-clássico-no-protótipo) | ESP32 clássico no protótipo | Proposta |
| [ADR-008](#adr-008--transcodificação-na-nuvem-para-um-perfil-por-dispositivo) | Transcodificação na nuvem para um perfil por dispositivo | Proposta |
| [ADR-009](#adr-009--llm-como-interface-não-como-motor-de-recomendação) | LLM como interface, não como motor de recomendação | Proposta |
| [ADR-010](#adr-010--arquivos-próprios-não-passam-pela-nuvem-no-mvp) | Arquivos próprios não passam pela nuvem no MVP | Proposta |
| [ADR-011](#adr-011--áudio-em-armazenamento-sem-custo-de-saída) | Áudio em armazenamento sem custo de saída | Proposta |
| [ADR-012](#adr-012--dispositivo-autônomo-áudio-para-o-fone-só-por-bluetooth) | Dispositivo autônomo; áudio para o fone só por Bluetooth | **Aceita** |
| [ADR-013](#adr-013--segurança-da-api-local-do-modo-de-download) | Segurança da API local do modo de download | Proposta |
| [ADR-014](#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável) | Protótipo: áudio baixado com o spotDL, atrás de um provedor trocável (substitui a ADR-001 no protótipo) | **Aceita** |
| [ADR-015](#adr-015--app-em-react-native-com-expo) | App em React Native com Expo | **Aceita** |

---

## ADR-001 — Spotify como fonte opcional de gosto, nunca de áudio

> **No protótipo, substituída pela [ADR-014](#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável)** (07/12/2026). Continua valendo para o produto: se o dispositivo for vendido, o áudio volta a vir de fontes com licença.

- **Contexto:** a ideia original baixava músicas das playlists do Spotify. O Spotify não fornece áudio a terceiros, proíbe capturar o conteúdo e proíbe usar dados da plataforma para treinar ou alimentar modelos de IA. A API ficou restrita a 5 usuários por app em modo de desenvolvimento (apps novos), e a produção exige 250 mil usuários ativos mensais.
- **Decisão:** nenhum áudio vem do Spotify. O gosto vem do uso no dispositivo, do quiz, do arquivo "Baixar seus dados" enviado pelo usuário e do Last.fm/ListenBrainz. A API do Spotify, se usada, fica restrita ao protótipo e serve apenas para **exibir** sugestões no quiz, sem persistir dados.
- **Consequências:** (+) projeto viável e sem risco jurídico com o Spotify; (+) dados de primeira mão como ativo principal. (−) o catálogo de áudio fica limitado a fontes abertas no MVP (risco R-01); (−) a importação por arquivo é manual e lenta.
- **Alternativas:** baixar/ripar do Spotify (ilegal); usar a API para alimentar a IA (viola os termos e não escala); parceria oficial de hardware (só para empresas com tração: Caminho C).

## ADR-002 — Provedores de conteúdo e fontes de gosto plugáveis

- **Contexto:** as fontes de áudio e de gosto têm termos, custos e disponibilidade que mudam.
- **Decisão:** interfaces `ContentProvider` (buscar, metadados, licença, arquivo) e `TasteSource` (conectar, importar, desconectar), com cada integração implementada como um adaptador isolado. A licença é registrada por item.
- **Consequências:** (+) trocar ou adicionar fontes sem mexer no núcleo; (+) conformidade auditável por item. (−) um pouco mais de código de abstração no início.
- **Alternativas:** integrar cada fonte diretamente no fluxo principal (acoplamento e risco).

## ADR-003 — Modo de download: o app envia as músicas pela rede Wi-Fi local

- **Status:** **Aceita** (decisão da equipe). Substitui a versão anterior desta ADR, na qual o próprio dispositivo baixava as músicas da nuvem; essa opção ficou como evolução futura (ver alternativas).
- **Contexto:** o dispositivo precisa de um jeito rápido de receber músicas. Copiar arquivos por BLE renderia dezenas de kB/s, e uma biblioteca levaria horas. Baixar direto da internet exigiria que o dispositivo tivesse TLS de cliente, credenciais próprias na nuvem e mais firmware para manter. O celular já tem internet, armazenamento, processamento e o app.
- **Decisão:**
  1. O dispositivo tem um **modo de download**: liga o Wi-Fi, entra numa rede conhecida, **abre uma porta** (servidor HTTP) e se anuncia na rede (mDNS, serviço `_pish._tcp`).
  2. O app, **na mesma rede**, descobre o dispositivo, abre uma sessão autenticada e envia os arquivos **por requisições HTTP**, em blocos retomáveis e conferidos por SHA-256. Pelo mesmo canal, aplica remoções, fixações e playlists, lê os eventos de uso e envia o firmware.
  3. O modo começa por pedido do app (via BLE), pelo botão do dispositivo ou, se o usuário ativar, sozinho quando o dispositivo está carregando numa rede conhecida. Termina quando o app encerra a sessão, por inatividade ou por bateria baixa, e então o Wi-Fi é desligado.
  4. O app baixa o conteúdo da nuvem (CDN) e dos publicadores de podcast para um **cache no celular**, antes ou durante a sessão (pré-carregamento), e repassa à nuvem o estado real e os eventos do dispositivo.
  5. O **BLE** continua servindo para comandos, status e configuração quando o celular está perto, e para iniciar o modo de download. O **áudio para o fone é sempre Bluetooth Clássico** (ADR-012).
- **Consequências:** (+) firmware mais simples: o dispositivo não fala com a internet, não guarda credenciais de nuvem e não precisa de TLS de cliente; (+) o Wi-Fi fica ligado só durante o modo, o que economiza bateria e reduz a exposição; (+) funciona mesmo sem internet em casa para o que já está no celular (arquivos próprios e remessas pré-carregadas); (+) envio de 6 a 20 vezes mais rápido que por BLE. (−) para receber músicas novas, dispositivo e celular precisam estar **na mesma rede ao mesmo tempo**; (−) o sistema do celular limita o trabalho em segundo plano (principalmente o iOS), então parte dos envios acontece com o app aberto; (−) redes com isolamento de clientes (convidados, faculdade, hotel) bloqueiam a conversa entre aparelhos e exigem o hotspot do celular ou a rede própria do PISH; (−) uma porta aberta na rede local precisa de proteção (ADR-013); (−) a vazão depende do ESP32 gravando no cartão (estimativa de 0,3–1 MB/s, a medir).
- **Alternativas:** o **dispositivo baixa sozinho da nuvem** (versão anterior desta ADR): abastece sem o celular, mas exige TLS, credenciais por dispositivo e mais firmware; fica como **evolução opcional**. Tudo via BLE com o celular como ponte (lento demais). Wi-Fi Direct (suporte irregular entre Android e iOS). Cabo USB (o ESP32 clássico não tem USB nativo para funcionar como armazenamento em massa). Rede móvel no dispositivo (custo e bateria).

## ADR-004 — Sincronização declarativa

- **Contexto:** app (online e offline), IA e o próprio dispositivo alteram a biblioteca, e comandos podem chegar repetidos ou fora de ordem.
- **Decisão:** a nuvem mantém o **estado desejado** versionado; o dispositivo relata o **estado real** por meio do app; a reconciliação gera um manifesto delta, que o app aplica no modo de download. Ações têm `change_id` idempotente. Regras: usuário > IA, fixados nunca saem, remoções geram lápides.
- **Consequências:** (+) convergência garantida e fácil de testar; (+) tolerância a falhas, a reenvios e a sessões interrompidas no meio. (−) mais conceitos para a equipe aprender; (−) exige inventário completo quando há divergência.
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

- **Contexto:** a ADR-012 exige áudio por Bluetooth, e o A2DP (fones comuns) exige Bluetooth Clássico, que só o ESP32 clássico tem na família Espressif. Também são necessários Wi-Fi (para o modo de download) e BLE (para o app).
- **Decisão:** módulo ESP32-WROVER-E (com PSRAM), ESP-IDF no firmware (Arduino/PlatformIO só na prova de conceito).
- **Consequências:** (+) um único chip resolve áudio, Wi-Fi e BLE; (+) ecossistema grande e barato; (+) módulos pré-certificados. (−) consumo alto para um relógio; (−) rádio compartilhado; (−) chip de geração mais antiga.
- **Alternativas:** ESP32-S3 (sem Bluetooth Clássico, então não serve); **Raspberry Pi Pico 2 W** (Wi-Fi + Bluetooth 5.2 dual-mode, BTstack com A2DP Source e licença comercial incluída: troca direta se o ESP32 não atender); **dois chips**, um com Wi-Fi e um SoC de áudio Bluetooth de baixo consumo (ex.: Infineon CYW20721), se a autonomia exigir; nRF5340 com LE Audio (só fones compatíveis; candidato para a v2); Linux embarcado (consumo alto demais).

## ADR-008 — Transcodificação na nuvem para um perfil por dispositivo

- **Contexto:** as fontes chegam em formatos, taxas de amostragem e volumes variados; decodificar e reamostrar tudo no ESP32 custa CPU e bateria.
- **Decisão:** a nuvem converte cada item para o perfil do dispositivo (ex.: MP3 192 kbps, 44,1 kHz, estéreo), calcula a normalização de volume (EBU R128) e envia o ganho no manifesto.
- **Consequências:** (+) firmware mais simples e eficiente; (+) volume consistente; (+) tamanho previsível para a seleção por armazenamento e para o tempo de envio. (−) custo de processamento e armazenamento na nuvem; (−) podcasts baixados direto da origem ficam fora dessa padronização (o dispositivo precisa aceitar MP3 e AAC).
- **Alternativas:** tocar o arquivo original (firmware complexo e consumo maior).

## ADR-009 — LLM como interface, não como motor de recomendação

- **Contexto:** LLMs entendem bem pedidos em linguagem natural, mas podem inventar faixas, não conhecem o catálogo licenciado e têm custo por uso.
- **Decisão:** o LLM converte o pedido numa intenção estruturada (JSON validado por esquema); o motor de recomendação escolhe as faixas no catálogo permitido; o usuário confirma antes de aplicar. As explicações usam modelos de texto, não LLM.
- **Consequências:** (+) sem alucinação de faixas; (+) custo e latência previsíveis; (+) fácil trocar de modelo. (−) pedidos muito criativos ficam limitados ao vocabulário de filtros.
- **Alternativas:** o LLM escolhe as faixas diretamente (inventa itens e ignora licenças); nenhum LLM (perde uma interface natural e diferenciada).

## ADR-010 — Arquivos próprios não passam pela nuvem no MVP

- **Contexto:** guardar os arquivos do usuário na nuvem traz custo, dúvidas jurídicas (cópia privada) e mais responsabilidade de segurança.
- **Decisão:** os arquivos vão do celular direto ao dispositivo no modo de download (ADR-003). A nuvem recebe, no máximo, metadados mínimos, e só com consentimento.
- **Consequências:** (+) menos custo, risco e responsabilidade; (+) privacidade; (+) funciona sem internet, basta celular e dispositivo na mesma rede. (−) a IA não consegue fazer rodízio automático dos arquivos próprios (só sugerir).
- **Alternativas:** cofre pessoal na nuvem (avaliar no futuro, com análise jurídica).

## ADR-011 — Áudio em armazenamento sem custo de saída

- **Contexto:** o tráfego de download de áudio (da CDN para o app, que depois o envia ao dispositivo) cresce linearmente com os usuários e é o maior custo variável ([08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos)).
- **Decisão:** guardar e servir o áudio a partir de um armazenamento compatível com S3 **sem cobrança de egress** (ex.: Cloudflare R2), atrás de CDN, com URLs assinadas.
- **Consequências:** (+) custo de tráfego perto de zero; (+) API S3 portátil. (−) mais um fornecedor além da nuvem principal, caso o restante fique em AWS, GCP ou Azure.
- **Alternativas:** S3 + CloudFront (1 TB/mês gratuito, depois ~US$ 0,11/GB na América do Sul); CDN com plano de preço fixo (avaliar quando houver volume).

## ADR-012 — Dispositivo autônomo; áudio para o fone só por Bluetooth

- **Status:** **Aceita** (decisões da equipe).
- **Contexto:** o PISH é um player vestível para ouvir música longe do celular: correndo, treinando ou se deslocando.
- **Decisão:**
  1. O áudio vai para o fone **sempre por Bluetooth** (A2DP). É inegociável: se um chip não permitir, troca-se o chip.
  2. O dispositivo é **autônomo para guardar e tocar**: as músicas ficam no microSD e tocam **sem o celular, a qualquer distância dele**. O celular **abastece** o dispositivo no modo de download (rede Wi-Fi local, ADR-003) e é o controle remoto: BLE de perto; de longe, as ações ficam na fila até o próximo modo de download.
- **Consequências:** (+) experiência realmente sem celular na hora de ouvir; (+) o celular pode ficar em casa, sem bateria ou desligado sem afetar a reprodução. (−) para receber conteúdo novo, o dispositivo precisa encontrar o celular na mesma rede Wi-Fi (ADR-003); (−) comandos feitos de longe só valem no próximo modo de download; (−) o chip precisa de Bluetooth Clássico, o que restringe as opções (ESP32 clássico, Pico 2 W ou dois chips; ver ADR-007).
- **Alternativas descartadas:** tocar a partir do celular, com o dispositivo só repassando o áudio (exigiria o celular por perto); fone com fio (fora da visão do produto).

## ADR-013 — Segurança da API local do modo de download

- **Contexto:** no modo de download, o dispositivo abre uma porta numa rede que pode ter outros aparelhos (visitas, república, hotel). Sem proteção, qualquer um na rede poderia apagar ou enviar arquivos, ler a biblioteca ou tentar instalar um firmware.
- **Decisão:**
  1. **Porta aberta só no modo de download**, com tempo de inatividade (padrão: 10 min sem sessão). Fora dele, o Wi-Fi fica desligado.
  2. **Chave de pareamento por celular** (256 bits), criada no pareamento BLE (LE Secure Connections + confirmação física) e guardada na NVS criptografada do dispositivo e no Keychain/Keystore do celular. No máximo 3 celulares.
  3. **Sessão por desafio-resposta mútuo** (HMAC-SHA256 com a chave de pareamento): o app prova que é pareado, e o dispositivo prova que é o PISH verdadeiro. O resultado é um token de sessão aleatório de 128 bits, vinculado ao IP do app, que expira com a sessão.
  4. **Um cliente por vez**, com espera progressiva após tentativas inválidas; só endereços IPv4 privados (a porta não é aberta em IPv6); limites de tamanho por bloco e por arquivo; formatos conferidos pelos primeiros bytes.
  5. **Integridade de ponta a ponta:** o SHA-256 de cada arquivo vem da nuvem (ou é calculado pelo app, para podcasts e arquivos próprios) e é conferido pelo dispositivo antes de indexar. O firmware é **verificado pelo próprio dispositivo** (assinatura do *Secure Boot V2* e versão mínima, contra *downgrade*), qualquer que seja o caminho.
  6. **Transporte:** HTTP simples só no protótipo. Antes do piloto, **HTTPS com certificado autoassinado do dispositivo**, cuja impressão digital o app recebe pelo BLE no pareamento e fixa (*pinning*).
- **Consequências:** (+) nada é aceito sem pareamento; (+) um firmware falso é recusado mesmo numa rede hostil; (+) com HTTPS, outros aparelhos da rede não leem o tráfego nem sequestram a sessão. (−) o HTTPS custa memória e CPU no ESP32 (usar a PSRAM e medir o impacto na vazão); (−) trocar de celular exige parear de novo, com confirmação física no dispositivo.
- **Alternativas:** porta aberta sem autenticação (inaceitável); senha digitada pelo usuário (fraca e trabalhosa); assinatura HMAC por requisição sem TLS (garante integridade, mas não sigilo; plano B se o HTTPS pesar demais); TLS com chave pré-compartilhada (TLS-PSK), com suporte irregular nas bibliotecas HTTP dos apps.

## ADR-014 — Protótipo: áudio baixado com o spotDL, atrás de um provedor trocável

> Decisão da equipe em 07/12/2026. **Substitui a [ADR-001](#adr-001--spotify-como-fonte-opcional-de-gosto-nunca-de-áudio) só no protótipo.**

- **Contexto:** para a apresentação, a equipe quer escolher as músicas no próprio Spotify (curtidas, playlists e busca) e ouvi-las na pulseira. O Spotify não entrega áudio a terceiros ([02 §3.1](02-analise-e-melhorias.md#31-o-spotify-não-permite-baixar-músicas)). O [spotDL](https://github.com/spotDL/spotify-downloader) (versão 4.6.0, de 26/10/2026) lê os dados da faixa no Spotify e baixa o áudio correspondente do YouTube Music com o yt-dlp, convertendo para MP3 com o ffmpeg. Ele é um programa de linha de comando em Python e não roda dentro do app.
- **Decisão:**
  1. No protótipo, o áudio vem do spotDL, rodando num **servidor de áudio** pequeno (Python, FastAPI) no computador da equipe, na mesma rede Wi-Fi do celular ([`server/`](../server/README.md), contrato em [10 §9](10-interfaces-e-protocolos.md#9-servidor-de-áudio-do-protótipo)). O app pede a faixa, o servidor baixa e o app busca o MP3 e envia à pulseira.
  2. O download fica isolado num **provedor de áudio trocável** ([ADR-002](#adr-002--provedores-de-conteúdo-e-fontes-de-gosto-plugáveis)): no servidor, a interface `AudioProvider` (`spotdl` ou `fake`, escolhidos pela variável `AUDIO_PROVIDER`); no app, a interface `AudioProvider` em `app/src/audio/provider.ts`. O resto do app não conhece o spotDL.
  3. **Se o dispositivo for vendido, a fonte troca para o Jamendo** (ou outra fonte com licença para uso offline), escrevendo outro provedor. Nada do protótipo baseado no spotDL vai para o produto.
  4. Uso **restrito aos testadores da equipe**: o app no Spotify fica no modo de desenvolvimento (até 5 usuários na lista), o servidor só roda no computador da equipe e pode exigir um token.
- **Riscos aceitos pela equipe:**
  - **Direitos autorais** (Lei 9.610/98): baixar músicas sem licença, mesmo para teste.
  - **Termos de uso** do Spotify (proíbem capturar conteúdo e usar a API para baixar) e do YouTube (proíbem baixar fora dos recursos oficiais).
  - **Bloqueio da chave da API do Spotify** ou da conta de desenvolvedor, e bloqueios do YouTube ao yt-dlp. O spotDL já quebrou com mudanças da API (fev/2026) e do YouTube; quando quebrar, o protótipo fica sem áudio novo até sair uma correção.
- **Consequências:** (+) a demonstração usa as músicas que a equipe conhece; (+) o app, o servidor e a pulseira já ficam prontos para outra fonte; (+) o provedor `fake` testa tudo sem internet. (−) risco jurídico e de bloqueio enquanto durar o protótipo; (−) depende de um computador ligado na mesma rede; (−) qualidade limitada a 128 kbps (o spotDL não baixa acima disso do YouTube).
- **Alternativas:** Jamendo já no protótipo (sem risco, mas sem as músicas da equipe); só arquivos próprios copiados pelo computador (já funciona, sem app); rodar o spotDL no celular (inviável: Python, yt-dlp e ffmpeg); servidor na nuvem (mais trabalho e expõe o download na internet).

## ADR-015 — App em React Native com Expo

> Decisão da equipe em 07/12/2026. Substitui a escolha padrão do [06 §2](06-app-mobile.md#2-tecnologia-sugerida) (Flutter).

- **Contexto:** o 06 sugeria Flutter, com a ressalva de trocar para React Native se a equipe preferisse TypeScript. Ao começar o app, a equipe pediu React Native.
- **Decisão:** React Native com **Expo** (SDK 58, React Native 0.88, TypeScript), código em [`app/`](../app/README.md), navegação pelo Expo Router. Login com o Spotify pelo `expo-auth-session` (PKCE), segredos no `expo-secure-store`, arquivos pelo `expo-file-system`, HMAC e SHA-256 pelo `@noble/hashes`. O protocolo da pulseira e o provedor de áudio ficam em módulos sem dependência do Expo, testados no Node contra o dispositivo simulado e o servidor de áudio.
- **Consequências:** (+) roda no Expo Go para testes rápidos e numa build de desenvolvimento para o login definitivo; (+) a mesma linguagem do Node, que a equipe já tem; (+) os módulos de protocolo têm testes automáticos. (−) o BLE (`react-native-ble-plx`) e o mDNS exigem build de desenvolvimento, sem Expo Go; (−) o Expo muda APIs a cada versão do SDK (conferir a versão antes de atualizar).
- **Alternativas:** Flutter (sugestão original do 06, descartada pela equipe); React Native sem Expo (mais configuração nativa no Windows).

