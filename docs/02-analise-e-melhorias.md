# 02 — Análise crítica e melhorias propostas

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Este é o documento central da revisão: aponta o que precisa mudar para a ideia ficar **viável técnica e legalmente** e o que a torna **mais forte como produto**. Informações sobre APIs, termos de uso e preços mudam com frequência. As fontes estão na [seção 7](#7-fontes-consultadas) e devem ser reconferidas antes de decisões definitivas. **Este texto não é parecer jurídico.**

## 1. Resumo: o que muda

| # | Ideia original | Problema | Proposta |
|---|---|---|---|
| 1 | Baixar as músicas das playlists do Spotify | O Spotify não fornece áudio para terceiros, e os termos proíbem capturar o conteúdo | **Separar "sinal de gosto" de "fonte de áudio".** O áudio vem de provedores que permitem uso offline |
| 2 | IA lê as playlists do Spotify via API | API restrita (5 usuários no modo dev) e termos proíbem alimentar IA com dados da plataforma | Gosto aprendido com **o uso no próprio dispositivo** + importações que não dependem da API (arquivo de dados, Last.fm, ListenBrainz, quiz) |
| 3 | Transferir músicas por Bluetooth (**decisão da equipe, inegociável**) | O BLE é mais lento que Wi-Fi, e o iPhone só permite BLE para apps comuns | **Manter tudo por Bluetooth e tornar isso viável:** o celular vira a ponte com a nuvem, os arquivos ficam menores (Opus), o canal é otimizado (LE 2M PHY + L2CAP) e a transferência acontece à noite |
| 4 | "Parecido com smartwatch" | O chip precisa de Bluetooth Clássico (fones) **e** de BLE rápido (celular). ESP32-S3/C3 não têm Clássico; o ESP32 clássico não tem LE 2M PHY | **Chip Bluetooth dual-mode 5.x** (candidato: Infineon CYW20721), escolhido por **medição** contra o ESP32 clássico |
| 5 | Baixar automaticamente | Transferência limitada pela vazão do Bluetooth e pelo tempo que celular e dispositivo passam juntos | O celular **pré-baixa** o conteúdo e o transfere quando os dois estão perto, com o dispositivo **carregando e sem tocar** |
| 6 | App baixa e remove músicas | Conflitos: a IA pode baixar de novo o que o usuário apagou | **Sincronização declarativa** (estado desejado × real) com regras de prioridade, itens fixados e "lápides" |
| 7 | (não previsto) | Dados de escuta são dados pessoais; produto de rádio precisa de homologação | **LGPD e Anatel** tratadas desde o início |

## 2. O que já é forte na ideia

- **Uso sem celular:** atende uma dor real de quem treina ou se desloca.
- **Curadoria automática:** é o grande diferencial. Hoje, até relógios caros exigem montar playlists offline à mão.
- **microSD:** armazenamento barato, grande e substituível.
- **App como painel de controle:** o dispositivo fica simples, e a complexidade vai para o celular e a nuvem.
- **Escopo claro para um MVP:** tocar, sincronizar, controlar.
- **Tudo por Bluetooth:** sem Wi-Fi no dispositivo, não há rede para configurar, o hardware fica mais simples e barato, a superfície de ataque é menor e o consumo cai.

## 3. Problemas encontrados e melhorias

### 3.1 O Spotify não permite baixar músicas

**Problema.** A Web API do Spotify entrega **metadados** (nomes, playlists, artistas), mas não o áudio. O áudio é protegido por DRM e só toca dentro dos apps e SDKs oficiais. Os termos para desenvolvedores proíbem "ripar" ou capturar o conteúdo transmitido. Download offline existe apenas no app oficial (Premium) e em **parceiros de hardware aprovados**. O programa de hardware comercial (eSDK/Spotify Connect) só aceita organizações e exige certificação do dispositivo e contrato de distribuição. Os SDKs públicos não oferecem modo offline.

**Por que importa.** Era o coração da ideia original. Seguir por esse caminho significa violar termos de uso e direitos autorais (Lei 9.610/98), com risco de bloqueio da conta de desenvolvedor e de ação judicial.

**Proposta.** Separar duas responsabilidades:

1. **Sinal de gosto:** de onde a IA aprende o que o usuário gosta (ver 3.3).
2. **Fonte de áudio:** de onde vêm os arquivos que vão para o cartão (ver 3.4).

O Spotify pode, no máximo, contribuir com o sinal de gosto. A parceria oficial de hardware fica como caminho de longo prazo ([seção 4](#4-três-caminhos-estratégicos-para-o-conteúdo)).

### 3.2 A API do Spotify ficou muito restrita (2024–2026)

**Problema.** Linha do tempo das mudanças relevantes:

| Data | Mudança |
|---|---|
| 27/nov/2024 | Apps novos perderam acesso a *Recommendations*, *Audio Features*, *Audio Analysis*, *Related Artists*, playlists algorítmicas e editoriais e às prévias de 30 s nas respostas em lote |
| 15/mai/2025 | O modo de cota estendida (produção) passou a aceitar **apenas organizações** com serviço lançado e **≥ 250 mil usuários ativos mensais** |
| 11/fev/2026 (apps novos) e 9/mar/2026 (existentes) | Modo de desenvolvimento passou a exigir **Premium do dono do app**. Apps novos ficaram limitados a **1 Client ID por desenvolvedor e 5 usuários por app**. Foram removidos endpoints como top tracks do artista, lançamentos, categorias, perfis e playlists de outros usuários e as consultas em lote (várias faixas ou artistas numa só chamada). Deixaram de vir campos como `popularity`, `followers` e `external_ids` (ISRC) |
| jul/2026 | O limite de Client IDs subiu para 25 por conta, e a cota do modo de desenvolvimento passou a ser compartilhada por conta |

**Por que importa.** Um produto com mais de 5 usuários não consegue usar a API sem uma aprovação que exige 250 mil usuários. Sem ISRC, casar uma faixa do Spotify com outro catálogo fica difícil. Sem *audio features*, não há "energia" ou "dançabilidade" prontas.

**Proposta.**

- Tratar a API do Spotify como **opcional e restrita ao protótipo** (até 5 testadores), apenas para exibir dados ao próprio usuário, e não como insumo da IA (ver 3.3).
- **Calcular as características de áudio por conta própria** a partir dos arquivos do catálogo (BPM, tom, energia, embeddings) com bibliotecas abertas. Ver [09](09-ia-e-recomendacao.md).
- Colocar cada integração atrás de uma interface (`TasteSource`) para que trocar ou remover uma fonte não afete o resto do sistema.

### 3.3 Os termos do Spotify proíbem alimentar IA com dados da plataforma

**Problema.** Os Termos para Desenvolvedores do Spotify proíbem usar a plataforma ou qualquer conteúdo do Spotify para **treinar** um modelo de ML/IA **ou "ingerir" conteúdo do Spotify** num modelo de ML/IA, sem exceção para uso acadêmico.

**Por que importa.** "Uma IA que entende o gosto a partir das playlists do Spotify" se encaixa exatamente nessa proibição quando os dados vêm da API.

**Proposta.** Construir o perfil de gosto com fontes que não passam pela API do Spotify:

| Fonte de gosto | Como funciona | Prós | Contras |
|---|---|---|---|
| **Uso no próprio dispositivo** | Tocou até o fim, pulou, repetiu, curtiu, removeu | Dado de primeira mão, o mais valioso; sem dependência externa | Começa vazio (partida a frio) |
| **Arquivo "Baixar seus dados" do Spotify** (histórico estendido) | O usuário pede o arquivo na página de privacidade da conta Spotify e o envia ao app PISH. É o direito de portabilidade (LGPD, art. 18, V) | Histórico completo; dado pessoal do próprio usuário; não usa a API | Pode levar até 30 dias para chegar; passo manual |
| **Last.fm** (scrobbles) | O usuário conecta o Spotify à Last.fm, e o PISH lê a API da Last.fm | Contínuo; API simples | Uso comercial exige acordo com a Last.fm |
| **ListenBrainz** (MetaBrainz) | O usuário conecta seus serviços ao ListenBrainz, e o PISH lê a API aberta | Dados abertos; dados de similaridade de artistas e gravações | As escutas ficam **públicas** no ListenBrainz |
| **Quiz de onboarding** | O usuário escolhe gêneros, artistas e humores | Imediato; sem terceiros | Sinal raso |

> **Recomendação:** no MVP, usar **quiz + uso no dispositivo** como base e **arquivo de dados + Last.fm/ListenBrainz** como aceleradores opcionais. Validar essa leitura dos termos com assessoria jurídica antes de um lançamento comercial.

### 3.4 De onde vem o áudio? Provedores de conteúdo plugáveis

**Proposta.** O sistema trata cada origem de áudio como um **provedor** com uma interface comum (`ContentProvider`: buscar, obter metadados, obter licença, obter arquivo). Novos provedores entram sem mudar o resto do sistema.

| Provedor | Conteúdo | Uso offline | Custo | Observações |
|---|---|---|---|---|
| **Arquivos do próprio usuário** | Músicas compradas sem DRM (ex.: Bandcamp), CDs próprios | Sim (uso pessoal) | 0 | Faixas com DRM (Apple Music etc.) não podem ser exportadas. No MVP, vão direto do celular para o dispositivo via Bluetooth, sem passar pela nuvem |
| **Jamendo** | Música Creative Commons | Sim, conforme a licença de cada faixa | API grátis para uso **não comercial** (até 35 mil requisições/mês). Uso comercial exige licença paga | Cada faixa tem sua licença CC (algumas NC). Atribuição obrigatória, exibida no app |
| **Podcasts** (RSS + Podcast Index) | Episódios | Sim, é o uso previsto do RSS | API grátis (chave) | O celular baixa direto da URL do publicador (preservando as estatísticas dele) e repassa ao dispositivo |
| **LibriVox / Internet Archive** | Audiolivros em domínio público | Sim | 0 | Domínio público **nos EUA**: é preciso conferir, obra por obra, se também está em domínio público no Brasil (vida do autor + 70 anos). Qualidade de gravação variável |
| **Catálogo licenciado** (futuro) | Música de gravadoras via plataforma B2B (ex.: Tuned Global) | Sim, com DRM e contrato | Taxa por usuário + mínimos garantidos | Exige empresa constituída e negociação |

> Converter o formato de um arquivo (transcodificar) é uma "modificação técnica" permitida pelas licenças Creative Commons 4.0, inclusive nas ND. Licenças **NC** impedem uso comercial, então o catálogo precisa registrar a licença de cada faixa.

```mermaid
flowchart LR
  subgraph provedores["Provedores de conteúdo"]
    p1["Arquivos do usuário"]
    p2["Jamendo (CC)"]
    p3["Podcasts (RSS)"]
    p4["LibriVox"]
    p5["Catálogo licenciado (futuro)"]
  end
  subgraph gosto["Fontes de gosto"]
    g1["Uso no dispositivo"]
    g2["Quiz"]
    g3["Arquivo de dados do Spotify"]
    g4["Last.fm / ListenBrainz"]
  end
  p2 & p4 & p5 --> cat["Catálogo + processamento de mídia"]
  p3 --> cat
  g1 & g2 & g3 & g4 --> ia["IA de recomendação"]
  cat --> ia
  ia --> man["Manifesto do dispositivo"]
  man --> app["App no celular<br/>ponte com a nuvem"]
  p1 -.->|"direto do celular, sem nuvem"| app
  app -->|"Bluetooth"| dev["Dispositivo PISH"]
```

### 3.5 Transferência só por Bluetooth: como tornar viável

**Decisão da equipe (inegociável):** todo o áudio chega ao dispositivo **por Bluetooth**, vindo do celular. O dispositivo **não tem Wi-Fi** ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte)).

**O desafio.** A vazão do Bluetooth depende do celular, do chip e do canal usado:

- **iPhone:** apps comuns só podem usar **BLE**. O Bluetooth Clássico serial (SPP) exige o programa MFi da Apple. Testes publicados chegam a ~300–400 kbps com PHY de 1M e a ~400–700 kbps com **LE 2M PHY**, ou seja, **~40–85 KB/s**.
- **Android:** BLE com 2M PHY pode passar de 1 Mbps em aparelhos bons (varia muito de modelo para modelo). O Android também permite **Bluetooth Clássico (SPP)**, que no ESP32 chega a ~1,4–1,6 Mbps.
- **Chip:** sem LE 2M PHY (caso do ESP32 clássico, que tem BLE 4.2), o teto do BLE cai pela metade.

Estimativa com o perfil padrão proposto (Opus ~96 kbps, **~2,9 MB por música de 4 min**):

| Caminho | Vazão útil (estimativa) | 1 música | 50 músicas (~145 MB) | 1 GB |
|---|---|---|---|---|
| iPhone, BLE 1M PHY | ~37 KB/s | ~1 min 20 s | ~65 min | ~7,5 h |
| iPhone, BLE 2M PHY + L2CAP | ~60 KB/s | ~48 s | ~40 min | ~4,6 h |
| Android, BLE 2M PHY | ~125 KB/s | ~23 s | ~19 min | ~2,2 h |
| Android, Bluetooth Clássico (SPP) | ~175 KB/s | ~17 s | ~14 min | ~1,6 h |

**Proposta para tornar o Bluetooth viável:**

1. **O celular é a ponte:** o app baixa o conteúdo da nuvem (ou pega do próprio celular) **com antecedência**, guarda num cache e transfere quando o dispositivo está perto. O dispositivo nunca acessa a internet.
2. **Chip certo:** Bluetooth dual-mode 5.x com LE 2M PHY, com Clássico para o fone e BLE rápido para o celular (§3.6).
3. **Canal otimizado:** L2CAP CoC (iOS 11+, Android 10+) em vez de GATT quando possível, MTU grande, pacotes de 251 bytes (DLE), 2M PHY e intervalo de conexão curto durante a transferência. No Android, Bluetooth Clássico (SPP) como via rápida opcional.
4. **Arquivos menores:** perfil padrão **Opus ~96 kbps**, ~25% menor que MP3 de 128 kbps e livre de royalties. Podcasts recomprimidos para voz quando possível. O A2DP recodifica tudo em SBC, então bitrates maiores quase não trazem ganho audível.
5. **Transferir na hora certa:** à noite, com o dispositivo **carregando e sem tocar**, e o celular carregando ao lado. Durante a reprodução, pausar ou reduzir a transferência, porque áudio (Clássico) e dados (BLE) dividem o mesmo rádio.
6. **Orçamento de transferência:** a IA escolhe o que entra respeitando quantos MB cabem na janela noturna. Ex.: 60 KB/s × 1 h ≈ 215 MB ≈ 70 músicas ([09 §9](09-ia-e-recomendacao.md#9-seleção-sob-restrição-de-armazenamento-e-de-transferência)).
7. **Primeira carga em etapas:** a biblioteca inicial é preenchida ao longo das primeiras noites, começando pelo que tem mais chance de ser ouvido. O app mostra o progresso.
8. **Retomada e integridade:** transferência em blocos confirmados, retomada do ponto em que parou e SHA-256 por arquivo.

> Medir as taxas reais na Fase 0 ([roadmap](12-roadmap-e-riscos.md)), com iPhone e Android, em cada chip candidato.

### 3.6 O chip precisa de dois Bluetooth: Clássico (fone) e BLE rápido (celular)

**Problema.**

- Todo fone Bluetooth comum recebe áudio pelo perfil **A2DP**, que é **Bluetooth Clássico (BR/EDR)**. **ESP32-S3, C3, C6 e H2 são apenas BLE** e não transmitem para fones comuns. É um erro comum, porque o S3 é o chip mais popular em placas com tela redonda.
- O **ESP32 clássico** tem Clássico + BLE, mas seu BLE é 4.2, **sem LE 2M PHY**: as transferências ficam mais lentas, principalmente no iPhone. O consumo também é alto.
- O ideal é um chip **Bluetooth dual-mode 5.x**: Clássico para o fone e BLE com 2M PHY para o celular.

**Proposta** (detalhes em [05 §3](05-dispositivo.md#3-plataforma-escolha-do-microcontrolador)):

| Candidato | Bluetooth | Prós | Contras |
|---|---|---|---|
| **Infineon AIROC CYW20721** (favorito no papel) | Dual-mode 5.x, com LE 2M PHY | Feito para áudio e baixo consumo; SDK público; app de referência "Watch" com A2DP Source, AVRCP e BLE | Comunidade menor; 448 KB de RAM e Cortex-M4 de 96 MHz (validar decodificação e microSD via SPI) |
| **ESP32 clássico (WROVER)** (base de comparação) | Dual-mode 4.2, sem LE 2M PHY | O mais fácil e barato, com comunidade enorme; SPP rápido no Android | BLE mais lento (sobretudo no iPhone); consumo alto; o Wi-Fi do chip fica desligado |
| **Raspberry Pi Pico 2 W** | Dual-mode 5.2 (CYW43439) | Documentação excelente; licença comercial do BTstack incluída | Há relato de limitação de DLE no CYW43439, que reduz a vazão BLE; medir |
| SoC de áudio dedicado (Qualcomm, Airoha, BES, Realtek) | Dual-mode 5.x | Menor consumo; é o que os fones TWS usam | NDA e volume mínimo; só na fase de produto |

- **Decisão por medição (Fase 0):** comprar placas de avaliação de 2 ou 3 candidatos e medir a vazão com iPhone e Android, a estabilidade do A2DP e o consumo. Fica o que atingir as metas (ex.: ≥ 60 KB/s no iPhone, ≥ 100 KB/s no Android, ≥ 5 h de reprodução).
- **Futuro:** quando a maioria dos fones tiver **LE Audio** (codec LC3), um chip só-BLE (ex.: nRF5340) poderá cuidar do áudio e dos dados.

### 3.7 Bateria e divisão do rádio Bluetooth

**Problema.**

- Com o ESP32 clássico, o streaming A2DP custa algo como **80–130 mA**, o que dá **~3–5 h** com bateria de relógio (300–500 mAh).
- SoCs de áudio dedicados costumam consumir **bem menos**. Isso pode tornar o formato relógio viável, mas precisa ser medido.
- Áudio (Clássico) e transferência (BLE) **dividem o mesmo rádio**. Transferir enquanto toca reduz a vazão e pode causar falhas no áudio.

*Os números de consumo são estimativas e precisam ser medidos.*

**Proposta.**

1. **Transferir principalmente com o dispositivo carregando e sem tocar.**
2. Durante a reprodução, pausar a transferência ou mandar só itens pequenos e urgentes.
3. **Medir consumo e vazão na Fase 0**, antes de fechar o chip e o formato.
4. Se a autonomia medida for baixa, adotar o **formato "clip/pingente"** no MVP (bateria maior) e deixar o relógio para a v2.
5. Tela apagada quase sempre, regulador buck-boost eficiente e carregador com *power-path* (permite transferir durante a carga).

### 3.8 Armazenamento precisa de gestão, não só de espaço

**Proposta.**

- **Cotas:** o usuário define quanto do cartão a IA pode usar (ex.: 70%). O restante fica para downloads manuais e arquivos próprios.
- **Fixar:** itens fixados nunca são removidos automaticamente.
- **Rotação com limite:** a IA troca no máximo X% da cota por dia, respeitando o orçamento de transferência. Isso economiza bateria e tempo e evita que a biblioteca "mude demais".
- **Perfil de arquivo único:** a nuvem converte tudo para **um formato do dispositivo** (padrão: Opus ~96 kbps; alternativa: MP3 128 kbps) e normaliza o volume. Como cada MB custa tempo de transferência, arquivos menores são melhores.
- **Integridade:** transferência para arquivo temporário e renomeação atômica, retomada a partir do último bloco confirmado, SHA-256 por arquivo e nomes de arquivo por ID (evita problemas de caracteres e de nomes longos em FAT32/exFAT).

| Formato (música de 4 min) | Tamanho | Músicas em 32 GB (~29 GB úteis) | Transferência a 60 KB/s |
|---|---|---|---|
| Opus 96 kbps | ~2,9 MB | ~10.000 | ~48 s |
| MP3 128 kbps | ~3,8 MB | ~7.500 | ~1 min 4 s |
| MP3 192 kbps | ~5,8 MB | ~5.000 | ~1 min 36 s |
| MP3 320 kbps | ~9,6 MB | ~3.000 | ~2 min 40 s |

> Com transferência só por Bluetooth, **o limite prático é o tempo de transferência, não o cartão**. Um microSD de 8–16 GB já sobra.

### 3.9 Conflitos entre app, IA e dispositivo

**Problema.** Sem regras, acontecem situações como: o usuário apaga uma música pelo app, a IA a baixa de novo na sincronização seguinte; ou o app offline manda remover um item enquanto a nuvem manda baixá-lo.

**Proposta: sincronização declarativa.** A nuvem mantém o **estado desejado** de cada dispositivo, o dispositivo relata o **estado real**, e um processo de reconciliação calcula a diferença. Regras:

1. **Ação do usuário vence ação da IA.**
2. **Itens fixados nunca saem automaticamente.**
3. **Remoção pelo usuário gera uma "lápide"**: a IA não volta a adicionar aquele item, a não ser que o usuário desfaça.
4. **Comandos offline (via BLE) têm ID idempotente** e são reconciliados depois, sem duplicar efeitos.

Detalhes em [04 §6](04-arquitetura.md#6-modelo-de-sincronização).

### 3.10 Controle e interação sem depender da tela

**Proposta.**

- **Botões físicos:** play/pause, próxima, anterior e volume, que funcionam de olhos fechados, correndo.
- **AVRCP:** os botões do próprio fone controlam o PISH.
- **Vibração** para confirmar ações.
- **Gestos de feedback:** pressão longa = "curtir"; pular nos primeiros segundos = sinal negativo. Isso alimenta a IA sem esforço do usuário.
- A tela é **opcional** e fica apagada quase sempre. Um modelo sem tela (estilo *shuffle*) é uma opção válida para o MVP.

### 3.11 Privacidade e LGPD desde o início

**Problema.** Histórico de escuta é **dado pessoal** e pode revelar **dados sensíveis**: convicção religiosa (música religiosa), saúde (se houver sensor cardíaco no modo treino), além de envolver **crianças** (persona Carla).

**Proposta.** Consentimento granular por finalidade, minimização (ex.: arquivos próprios não vão para a nuvem; o dispositivo não tem Wi-Fi nem acesso direto à internet), retenção definida, exportação e exclusão self-service, criptografia, preferência por região de nuvem no Brasil e um Relatório de Impacto (RIPD). Ver [11](11-seguranca-privacidade-legal.md).

### 3.12 Homologação e segurança do hardware

**Proposta.**

- Produtos com Bluetooth precisam de **homologação da Anatel** para serem comercializados no Brasil (Resolução nº 715/2019). Usar um **módulo de rádio já homologado** permite reaproveitar a homologação do módulo, desde que se respeitem os requisitos de antena e integração.
- Baterias de lítio: circuito de proteção, controle de temperatura na carga e atenção às normas de segurança (ex.: IEC 62133) e de transporte (UN 38.3).

### 3.13 O custo de nuvem é dominado pelo tráfego de áudio

**Problema.** Mesmo com o celular como ponte, o áudio sai da nuvem: cada usuário ativo baixa algo como 1 GB/mês em Opus. Na CDN da AWS, o primeiro 1 TB/mês é gratuito, e o excedente na América do Sul custa ~US$ 0,11/GB:

| Usuários ativos | Tráfego/mês | Custo só de tráfego (CloudFront, América do Sul) |
|---|---|---|
| 1.000 | 1 TB | ~US$ 0 (dentro da cota gratuita) |
| 10.000 | 10 TB | **~US$ 1.000** |

O tráfego cresce linearmente com os usuários e vira o maior custo variável da nuvem.

**Proposta.**

- Usar armazenamento de objetos **sem cobrança de saída** (ex.: Cloudflare R2: ~US$ 0,015/GB-mês de armazenamento e egress gratuito) atrás de uma CDN.
- Evitar re-downloads (hash, retomada, cache no celular) e limitar a rotação diária.
- Podcasts são baixados pelo celular direto do publicador e não passam pela nuvem.
- Por padrão, o app só baixa quando o celular está no Wi-Fi (configurável), para não consumir o plano de dados do usuário.

Estimativas completas em [08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos).

### 3.14 Nuvem: começar simples

**Problema.** É tentador desenhar uma dúzia de microserviços, Kubernetes e filas para tudo, mas uma equipe pequena não consegue operar isso.

**Proposta.** Um **monólito modular** (um serviço de API com módulos bem separados) + **workers** para tarefas pesadas + **PostgreSQL** (com pgvector para a IA) + **armazenamento de objetos/CDN**. As fronteiras entre módulos ficam claras desde já, para que eles possam ser extraídos depois se houver necessidade. Ver [08](08-servicos-de-nuvem.md) e [ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem).

### 3.15 O dispositivo deve funcionar 100% offline

**Proposta.** A IA roda na nuvem, e o dispositivo **executa** o manifesto que o celular entrega. Tudo o que é necessário para tocar fica no cartão: índice local, playlists e pontuações para um "aleatório inteligente". Os eventos de uso são gravados localmente e enviados na próxima sincronização. A nuvem pode ficar fora do ar por dias sem afetar a reprodução.

## 4. Três caminhos estratégicos para o conteúdo

| Caminho | Descrição | Viabilidade | Quando |
|---|---|---|---|
| **A — Sua música + descoberta aberta** | Arquivos próprios, catálogo Creative Commons, podcasts, audiolivros; gosto aprendido pelo uso e por importações | ✅ Alta, custo quase zero | **MVP (recomendado)** |
| **B — Catálogo licenciado** | Plataforma B2B que licencia música de gravadoras com DRM e download offline | ⚠️ Exige empresa, contrato e custo por usuário | Se o piloto provar demanda |
| **C — Parceria oficial com streaming** | Programa de hardware de um serviço (como o Mighty Vibe fez com Spotify e Amazon Music) | ⚠️ Só para organizações com tração; certificação | Longo prazo |

> **Risco de produto a assumir conscientemente:** no Caminho A, quem só ouve grandes sucessos não vai encontrá-los no catálogo aberto. O posicionamento precisa ser **"sua coleção + podcasts + descoberta de artistas independentes parecidos com o que você ama"**. É preciso validar esse posicionamento com usuários reais na Fase 0 ([12](12-roadmap-e-riscos.md)).

## 5. Novas funcionalidades sugeridas

| Funcionalidade | Valor | Esforço | Versão |
|---|---|---|---|
| **Podcasts automáticos** (episódios novos, retomada de onde parou, remoção dos já ouvidos) | Alto: conteúdo novo, legal e gratuito | Baixo | MVP |
| **Explicação "por que esta música?"** | Confiança na IA | Baixo | MVP |
| **Playlists por contexto** (treino, foco, relaxar, descobertas da semana) | Alto | Médio | v2 |
| **Modo treino:** BPM da música ↔ cadência da corrida (acelerômetro) | Diferencial forte para a persona Ana | Médio | v2 |
| **Assistente em linguagem natural** ("2 h de música calma para estudar") | Diferencial, UX moderna | Médio | v2 |
| **Controle parental** (filtro de explícito, limites) | Abre o público infantil | Médio | v2 |
| **Estatísticas de escuta** ("seu mês em música") com dados de primeira mão | Engajamento | Baixo | v2 |
| **Encontrar meu dispositivo** (sinal sonoro via BLE) | Conveniência | Baixo | v2 |
| **Cofre pessoal na nuvem** para os arquivos próprios, permitindo rotação automática deles | Alto para quem tem coleção | Médio (e avaliação jurídica) | Futuro |

## 6. Priorização: impacto × esforço

```mermaid
quadrantChart
  title Melhorias - impacto x esforço
  x-axis Baixo esforço --> Alto esforço
  y-axis Baixo impacto --> Alto impacto
  quadrant-1 Planejar
  quadrant-2 Fazer já
  quadrant-3 Se sobrar tempo
  quadrant-4 Deixar para depois
  Fontes plugáveis: [0.35, 0.93]
  Chip dual-mode BT 5: [0.45, 0.80]
  Canal BLE otimizado: [0.30, 0.86]
  Arquivos Opus: [0.20, 0.64]
  Sync declarativa: [0.50, 0.90]
  Sync na carga: [0.20, 0.72]
  IA com uso real: [0.62, 0.84]
  Transcodificação: [0.32, 0.58]
  LGPD: [0.38, 0.70]
  Storage sem egress: [0.12, 0.62]
  Podcasts: [0.24, 0.66]
  Assistente LLM: [0.58, 0.33]
  Modo treino: [0.66, 0.58]
  Catálogo licenciado: [0.78, 0.92]
  Placa própria: [0.84, 0.66]
```

## 7. Fontes consultadas

Consultadas em set/2026. Reconfira antes de decidir, porque termos e preços mudam.

- Spotify: [Web API Changelog, fevereiro de 2026](https://developer.spotify.com/documentation/web-api/references/changes/february-2026) · [Guia de migração de fev/2026](https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide) · [Resumo das mudanças (issue do rspotify)](https://github.com/ramsayleung/rspotify/issues/550) · [TechCrunch, 06/02/2026](https://techcrunch.com/2026/02/06/spotify-changes-developer-mode-api-to-require-premium-accounts-limits-test-users/)
- Spotify, mudanças de nov/2024: [Music Ally](https://musically.com/2024/11/28/spotify-removes-features-from-web-api-citing-security-issues/)
- Spotify, cota estendida (2025): [Spotify Community](https://community.spotify.com/t5/Spotify-for-Developers/Clarification-on-Extended-Quota-Mode-Eligibility/td-p/7503072)
- Spotify: [Termos para desenvolvedores](https://developer.spotify.com/terms) · [Política para desenvolvedores](https://developer.spotify.com/policy) · [Commercial Hardware](https://developer.spotify.com/documentation/commercial-hardware) · [Privacidade da conta (baixar seus dados)](https://www.spotify.com/account/privacy/)
- Espressif: [ESP-FAQ — Bluetooth Clássico](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/bt/br-edr.html) · [ESP32-A2DP e ESP32-S3 (issue #420)](https://github.com/pschatzmann/ESP32-A2DP/issues/420) · [Medição de consumo de módulos ESP32](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/current-consumption-measurement-modules.html)
- Referência de protótipo: [ESP32MP3](https://github.com/GiacoBot/ESP32MP3)
- Conteúdo: [Termos da API Jamendo](https://devportal.jamendo.com/api_terms_of_use) · [Podcast Index API](https://api.podcastindex.org/developer_docs) · [ListenBrainz](https://listenbrainz.org/add-data/) · [Termos da API Last.fm](https://www.last.fm/api/tos) · [Tuned Global](https://www.tunedglobal.com/streaming-services/white-label-music)
- Precedente de mercado: [Mighty Vibe (Gear Patrol)](https://www.gearpatrol.com/tech/a537347/mighty-vibe-review/)
- Vazão Bluetooth: [ESP-FAQ — BLE](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/bt/ble.html) · [BLE com iPhone (JimmyIoT)](https://jimmywongiot.com/2021/05/28/video-clips-of-ble-high-throughput-demo-on-nrf52-series/) · [nRF52 e iOS com L2CAP (Nordic DevZone)](https://devzone.nordicsemi.com/f/nordic-q-a/40597/maximizing-nrf52-ios-ble-throughput-in-both-directions) · [SPP no iOS exige MFi (Apple Developer Forums)](https://developer.apple.com/forums/thread/734537)
- Chips dual-mode: [CYW20721 (SDK)](https://github.com/Infineon/20721B2) · [App de referência "Watch" (Infineon)](https://github.com/Infineon/mtb-example-btsdk-audio-watch) · [LE 2M PHY no CYW20719/CYW20721 (comunidade Infineon)](https://community.infineon.com/t5/Studio-Bluetooth/LE-2M-PHY-of-perpherial-device-CYW20719/td-p/184414) · [Bluetooth no Pico W e licença do BTstack](https://www.raspberrypi.com/news/new-functionality-bluetooth-for-pico-w/) · [Limitação de DLE no CYW43439 (pico-sdk #1465)](https://github.com/raspberrypi/pico-sdk/issues/1465)
- Transferência em segundo plano: [Android — BLE em segundo plano](https://developer.android.com/develop/connectivity/bluetooth/ble/background) · [Apple — Core Bluetooth em segundo plano](https://developer.apple.com/library/archive/documentation/NetworkingInternetWeb/Conceptual/CoreBluetooth_concepts/CoreBluetoothBackgroundProcessingForIOSApps/PerformingTasksWhileYourAppIsInTheBackground.html)
- Anatel: [Reaproveitamento de homologação de módulos](https://yescert.com.br/blog/anatel/modulos-iot-2026-wifi-bluetooth-zigbee-lora-reaproveitamento/)
- Custos: [Cloudflare R2 — preços](https://developers.cloudflare.com/r2/pricing/) · [Amazon CloudFront — preços](https://aws.amazon.com/cloudfront/pricing/) · [AWS: 1 TB/mês gratuito no CloudFront](https://aws.amazon.com/blogs/aws/aws-free-tier-data-transfer-expansion-100-gb-from-regions-and-1-tb-from-amazon-cloudfront-per-month)
