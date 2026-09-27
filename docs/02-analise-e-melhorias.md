# 02 — Análise crítica e melhorias propostas

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Este é o documento central da revisão: aponta o que precisa mudar para a ideia ficar **viável técnica e legalmente** e o que a torna **mais forte como produto**. Informações sobre APIs, termos de uso e preços mudam com frequência. As fontes estão na [seção 7](#7-fontes-consultadas) e devem ser reconferidas antes de decisões definitivas. **Este texto não é parecer jurídico.**
>
> **Decisões da equipe (aceitas):** (1) o áudio vai para o fone **só por Bluetooth**; se um chip não permitir, troca-se o chip. (2) O dispositivo é **autônomo para guardar e tocar**: toca as músicas **sem o celular**, mesmo muito longe dele ([ADR-012](13-decisoes-de-arquitetura.md#adr-012--dispositivo-autônomo-áudio-para-o-fone-só-por-bluetooth)). (3) As músicas chegam pelo **modo de download**: o dispositivo abre uma porta na rede Wi-Fi e o app, na mesma rede, as envia por requisições HTTP ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)). A [seção 3.16](#316-modo-de-download-como-deixar-sólido) mostra como deixar esse modo sólido.

## 1. Resumo: o que muda

| # | Ideia original | Problema | Proposta |
|---|---|---|---|
| 1 | Baixar as músicas das playlists do Spotify | O Spotify não fornece áudio para terceiros, e os termos proíbem capturar o conteúdo | **Separar "sinal de gosto" de "fonte de áudio".** O áudio vem de provedores que permitem uso offline |
| 2 | IA lê as playlists do Spotify via API | API restrita (5 usuários no modo dev) e termos proíbem alimentar IA com dados da plataforma | Gosto aprendido com **o uso no próprio dispositivo** + importações que não dependem da API (arquivo de dados, Last.fm, ListenBrainz, quiz) |
| 3 | Transmitir as músicas via Bluetooth para o fone | Nenhum: é assim que todo fone recebe áudio (perfil A2DP). Só exige um chip com **Bluetooth Clássico** (linha 4) | **Mantido (decisão da equipe, inegociável):** o áudio sai sempre por Bluetooth para o fone |
| 4 | "Parecido com smartwatch" | Chips populares (ESP32-S3/C3) **não têm Bluetooth Clássico**, e o áudio para o fone depende dele | Protótipo com **ESP32 clássico (WROVER)**, que tem Bluetooth Clássico e Wi-Fi. Se for preciso trocar, há alternativas ([05 §3](05-dispositivo.md#3-componentes-sugeridos-para-o-protótipo)) |
| 5 | Baixar músicas automaticamente | O dispositivo precisa de um caminho rápido para receber arquivos. Por BLE seria lento (dezenas de kB/s); baixar direto da internet exigiria TLS, credenciais e mais firmware no dispositivo | **Modo de download (decisão da equipe):** o dispositivo abre uma porta na rede Wi-Fi e o app, na mesma rede, envia os arquivos por HTTP, com sessão autenticada, envio retomável e hash. O pré-carregamento no celular e o modo automático na carga mantêm a experiência automática ([3.16](#316-modo-de-download-como-deixar-sólido)) |
| 6 | App controla o dispositivo (baixar, ver, remover) | O dispositivo pode estar longe do celular; a IA pode baixar de novo o que o usuário apagou | **Controle de perto** (BLE ou modo de download, na hora) e **de longe** (a ação fica na fila até o próximo modo de download), com **sincronização declarativa** (estado desejado × real), itens fixados e "lápides" |
| 7 | (não previsto) | Dados de escuta são dados pessoais; produto de rádio precisa de homologação | **LGPD e Anatel** tratadas desde o início |

## 2. O que já é forte na ideia

- **Uso sem celular:** o dispositivo guarda e toca sozinho, a qualquer distância do celular. Atende uma dor real de quem treina ou se desloca.
- **Modo de download pela rede local:** o celular, que já tem internet, armazenamento e processamento, faz o trabalho pesado; o dispositivo não precisa falar com a internet, e o firmware fica mais simples e mais seguro.
- **Áudio por Bluetooth:** é o padrão de todos os fones; a ideia original já acertou aqui.
- **Curadoria automática:** é o grande diferencial. Hoje, até relógios caros exigem montar playlists offline à mão.
- **microSD:** armazenamento barato, grande e substituível.
- **App como painel de controle:** o dispositivo fica simples, e a complexidade vai para o celular e a nuvem.
- **Escopo claro para um MVP:** tocar, abastecer, controlar.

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
| **Arquivos do próprio usuário** | Músicas compradas sem DRM (ex.: Bandcamp), CDs próprios | Sim (uso pessoal) | 0 | Faixas com DRM (Apple Music etc.) não podem ser exportadas. No MVP, vão direto do celular para o dispositivo, sem passar pela nuvem |
| **Jamendo** | Música Creative Commons | Sim, conforme a licença de cada faixa | API grátis para uso **não comercial** (até 35 mil requisições/mês). Uso comercial exige licença paga | Cada faixa tem sua licença CC (algumas NC). Atribuição obrigatória, exibida no app |
| **Podcasts** (RSS + Podcast Index) | Episódios | Sim, é o uso previsto do RSS | API grátis (chave) | Baixar direto da URL do publicador para preservar as estatísticas de download dele |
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
  man --> app["App no celular<br/>modo de download"]
  p1 -.->|"sem passar pela nuvem"| app
  app -->|"Wi-Fi local"| dev["Dispositivo PISH"]
```

### 3.5 Três rádios, três papéis: Bluetooth para o fone, Wi-Fi para receber as músicas, BLE para o app

**Decisões da equipe:** o áudio para o fone é **só por Bluetooth** (inegociável), o dispositivo **guarda e toca sozinho**, e as músicas chegam pelo **modo de download**.

| Rádio | Para quê | Quando |
|---|---|---|
| **Bluetooth Clássico** (A2DP + AVRCP) | Levar o **áudio** do dispositivo ao fone e receber os botões do fone | Sempre que estiver tocando, em qualquer lugar |
| **Wi-Fi** | **Modo de download:** o dispositivo abre uma porta na rede e o app, na mesma rede, envia as músicas para o cartão | Quando o usuário pede (app ou botão) ou, se ativado, quando o dispositivo carrega numa rede conhecida. Fora disso, fica desligado |
| **BLE** | O app **controlar** o dispositivo quando está perto: configuração, comandos instantâneos, status e início do modo de download | Opcional. De longe, as ações ficam na fila até o próximo modo de download |

```mermaid
flowchart LR
  nuvem["Nuvem PISH<br/>a IA escolhe a remessa"] -->|"internet: o app baixa"| app["App no celular<br/>cache da próxima remessa"]
  app -->|"Wi-Fi local: modo de download"| dev["Dispositivo PISH<br/>guarda no microSD"]
  dev -->|"Bluetooth Clássico: áudio"| fone["Fone Bluetooth"]
  app -.->|"BLE: controle, quando perto"| dev
```

**Por que não copiar as músicas do celular por Bluetooth?** Tocar música no fone por Bluetooth funciona muito bem: é o que todo fone faz. O lento seria **copiar arquivos** do celular para o dispositivo por BLE, a algumas dezenas de kB/s. Pela rede Wi-Fi local, no modo de download, o envio é de 6 a 20 vezes mais rápido:

| Copiar arquivos (estimativa) | BLE a ~50 kB/s | Wi-Fi local a 0,3–1 MB/s |
|---|---|---|
| 1 música (~5 MB) | ~1 min 40 s | ~5–17 s |
| 200 músicas (~1 GB) | ~5 h 30 min | ~17–55 min |

**Proposta.**

- **Modo de download (decisão da equipe):** detalhado na [seção 3.16](#316-modo-de-download-como-deixar-sólido), com o protocolo em [10 §5](10-interfaces-e-protocolos.md#5-api-local-do-dispositivo-modo-de-download).
- **Bluetooth Clássico para o áudio:** sempre, para qualquer fone comum.
- **BLE para o app:** configurar o Wi-Fi, parear o fone, dar comandos instantâneos e iniciar o modo de download quando o celular está perto.
- **Longe do celular:** o dispositivo continua tocando tudo o que já está no cartão. Para receber músicas novas, precisa encontrar o celular na mesma rede.
- Medir as taxas reais no protótipo (Fase 0 do [roadmap](12-roadmap-e-riscos.md)).

### 3.6 Escolha do chip: A2DP exige Bluetooth Clássico

**Problema.** Todo fone Bluetooth comum recebe áudio pelo perfil **A2DP**, que é **Bluetooth Clássico (BR/EDR)**. Na família Espressif, **só o ESP32 "clássico"** tem BR/EDR. **ESP32-S3, C3, C6 e H2 são apenas BLE** e não conseguem transmitir para fones comuns. Esse é um erro comum, porque o S3 é o chip mais popular em placas com tela redonda.

**Proposta.**

- **Protótipo:** ESP32-WROVER-E (ESP32 clássico, Wi-Fi + BT Clássico + BLE, com PSRAM). Ele atende a decisão de áudio só por Bluetooth: existem projetos abertos de player que leem MP3 do microSD e tocam em fones Bluetooth com ESP32 (ex.: [ESP32MP3](https://github.com/GiacoBot/ESP32MP3), com a biblioteca ESP32-A2DP).
- **Se for preciso trocar o chip** (ex.: por consumo), a alternativa também precisa de Bluetooth Clássico: **Raspberry Pi Pico 2 W** (Wi-Fi + Bluetooth 5.2 dual-mode, com a pilha BTstack e licença comercial incluída) ou **dois chips**, um com Wi-Fi e um SoC de áudio Bluetooth de baixo consumo (ex.: Infineon CYW20721).
- **Evolução:** avaliar **LE Audio** (codec LC3, ex.: nRF5340), mais eficiente mas ainda não suportado por todos os fones, ou SoCs de áudio Bluetooth dedicados, na fase de produto.
- Detalhes em [05 — Dispositivo](05-dispositivo.md).

### 3.7 Bateria e coexistência Wi-Fi + Bluetooth

**Problema.**

- Transmitindo Bluetooth, o ESP32 consome algo como **~130 mA (TX a 0 dBm) e ~95–100 mA (RX)**. Em streaming A2DP contínuo, a estimativa é de **80–130 mA** em média. Com baterias de relógio (300–500 mAh), isso dá **~3–5 h** de reprodução. *É uma estimativa: precisa ser medida.*
- O ESP32 tem **um único rádio 2,4 GHz** compartilhado entre Wi-Fi e Bluetooth (coexistência por divisão de tempo). Receber arquivos enquanto toca pode causar **falhas no áudio**.

**Proposta.**

1. **Modo de download principalmente com o dispositivo carregando**, como os relógios com música já fazem ao sincronizar.
2. **Pausar ou desacelerar os envios** durante a reprodução.
3. **Medir o consumo real na Fase 0**, antes de fechar o formato do produto.
4. Considerar um **formato "clip/pingente"** no MVP, com bateria maior e sem pulseira, deixando o relógio como v2.
5. Tela desligada na maior parte do tempo, regulador buck-boost eficiente e carregador com *power-path* (permite ficar no modo de download durante a carga).

### 3.8 Armazenamento precisa de gestão, não só de espaço

**Proposta.**

- **Cotas:** o usuário define quanto do cartão a IA pode usar (ex.: 70%). O restante fica para downloads manuais e arquivos próprios.
- **Fixar:** itens fixados nunca são removidos automaticamente.
- **Rotação com limite:** a IA troca no máximo X% da cota por remessa, o que economiza bateria, banda e tempo de envio e evita que a biblioteca "mude demais".
- **Perfil de arquivo único:** a nuvem transcodifica tudo para **um formato do dispositivo** (ex.: MP3 ou AAC-LC, 44,1 kHz, estéreo, ~160–192 kbps) e normaliza o volume. O A2DP recodifica em SBC de qualquer forma, então bitrates maiores quase não trazem ganho audível.
- **Integridade:** SHA-256 por arquivo, conferido pelo dispositivo; recepção em arquivo temporário e renomeação atômica; envio em blocos retomável pelo *offset*; nomes de arquivo por ID (evita problemas de caracteres e de nomes longos em FAT32/exFAT).

| Bitrate (música de 4 min) | Tamanho | Músicas em 32 GB (~29 GB úteis) |
|---|---|---|
| 128 kbps | ~3,8 MB | ~7.500 |
| 192 kbps | ~5,8 MB | ~5.000 |
| 320 kbps | ~9,6 MB | ~3.000 |

### 3.9 Conflitos entre app, IA e dispositivo

**Problema.** Sem regras, acontecem situações como: o usuário apaga uma música pelo app, a IA a baixa de novo na sincronização seguinte; ou o app offline manda remover um item enquanto a nuvem manda baixá-lo.

**Proposta: sincronização declarativa.** A nuvem mantém o **estado desejado** de cada dispositivo, o dispositivo relata o **estado real** (por meio do app, no modo de download), e um processo de reconciliação calcula a diferença. Regras:

1. **Ação do usuário vence ação da IA.**
2. **Itens fixados nunca saem automaticamente.**
3. **Remoção pelo usuário gera uma "lápide"**: a IA não volta a adicionar aquele item, a não ser que o usuário desfaça.
4. **Comandos offline (via BLE ou modo de download) têm ID idempotente** e são reconciliados depois, sem duplicar efeitos.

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

**Proposta.** Consentimento granular por finalidade, minimização (ex.: credenciais de Wi-Fi ficam só no dispositivo), retenção definida, exportação e exclusão self-service, criptografia, preferência por região de nuvem no Brasil e um Relatório de Impacto (RIPD). Ver [11](11-seguranca-privacidade-legal.md).

### 3.12 Homologação e segurança do hardware

**Proposta.**

- Produtos com Wi-Fi/Bluetooth precisam de **homologação da Anatel** para serem comercializados no Brasil (Resolução nº 715/2019). Usar um **módulo de rádio já homologado** permite reaproveitar a homologação do módulo, desde que se respeitem os requisitos de antena e integração.
- Baterias de lítio: circuito de proteção, controle de temperatura na carga e atenção às normas de segurança (ex.: IEC 62133) e de transporte (UN 38.3).

### 3.13 O custo de nuvem é dominado pelo tráfego de áudio

**Problema.** Cada usuário ativo recebe algo como 1,5 GB/mês de áudio, que o app baixa da CDN para enviar ao dispositivo. Na CDN da AWS, o primeiro 1 TB/mês é gratuito, e o excedente na América do Sul custa ~US$ 0,11/GB:

| Usuários ativos | Tráfego/mês | Custo só de tráfego (CloudFront, América do Sul) |
|---|---|---|
| 1.000 | 1,5 TB | ~US$ 55 |
| 10.000 | 15 TB | **~US$ 1.500** |

O tráfego cresce linearmente com os usuários e vira o maior custo variável da nuvem.

**Proposta.**

- Usar armazenamento de objetos **sem cobrança de saída** (ex.: Cloudflare R2: ~US$ 0,015/GB-mês de armazenamento e egress gratuito) atrás de uma CDN.
- Evitar downloads repetidos (hash, retomada, cache no celular) e limitar a rotação por remessa.
- Podcasts são baixados pelo app direto do publicador e não passam pela nuvem.

Estimativas completas em [08 §8](08-servicos-de-nuvem.md#8-estimativa-de-custos).

### 3.14 Nuvem: começar simples

**Problema.** É tentador desenhar uma dúzia de microserviços, Kubernetes e filas para tudo, mas uma equipe pequena não consegue operar isso.

**Proposta.** Um **monólito modular** (um serviço de API com módulos bem separados) + **workers** para tarefas pesadas + **PostgreSQL** (com pgvector para a IA) + **armazenamento de objetos/CDN**. As fronteiras entre módulos ficam claras desde já, para que eles possam ser extraídos depois se houver necessidade. Ver [08](08-servicos-de-nuvem.md) e [ADR-005](13-decisoes-de-arquitetura.md#adr-005--monólito-modular-na-nuvem).

### 3.15 O dispositivo é autônomo: toca a qualquer distância do celular

**Decisão da equipe.** O dispositivo guarda (microSD) e toca (Bluetooth para o fone) **sozinho**. O celular pode estar em outra cidade. Ele entra para abastecer (modo de download, na mesma rede) e para controlar.

**Proposta.** A IA roda na nuvem, o app entrega a remessa, e o dispositivo a **guarda**. Tudo o que é necessário para tocar fica no cartão: índice local, playlists e pontuações para um "aleatório inteligente". Os eventos de uso são gravados localmente e entregues ao app no próximo modo de download. A nuvem e o celular podem ficar fora de alcance por dias sem afetar a reprodução.

### 3.16 Modo de download: como deixar sólido

**Decisão da equipe.** No modo de download, o dispositivo abre uma porta na rede Wi-Fi e o app, na mesma rede, envia as músicas por requisições HTTP ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)). A ideia é boa: o celular já tem internet, armazenamento e processamento, e o dispositivo não precisa falar com a internet. Para ela funcionar bem no dia a dia, a proposta acrescenta:

| # | Melhoria | Problema que resolve |
|---|---|---|
| 1 | **Descoberta automática:** o dispositivo se anuncia por mDNS (`_pish._tcp`) e também informa IP e porta pelo BLE | O usuário não digita IP, e o endereço muda a cada rede |
| 2 | **Porta aberta só no modo**, com tempo de inatividade; Wi-Fi desligado fora dele | Economiza bateria e reduz o tempo de exposição na rede |
| 3 | **Sessão autenticada:** chave criada no pareamento BLE, desafio-resposta mútuo, token por sessão, um cliente por vez; HTTPS com certificado fixado antes do piloto ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)) | Outros aparelhos da rede não conseguem apagar, enviar nem ler arquivos |
| 4 | **Envio retomável e verificado:** blocos com *offset*, retomada depois de uma queda, SHA-256 de ponta a ponta, gravação atômica | Nada de arquivo corrompido nem de envio recomeçando do zero |
| 5 | **Pré-carregamento no celular:** o app baixa a próxima remessa antes, no Wi-Fi e em segundo plano quando o sistema permite | O envio não espera a internet e funciona até sem internet em casa |
| 6 | **Modo automático na carga:** carregando numa rede conhecida, dentro de uma janela, o PISH abre o modo sozinho; o Android envia em segundo plano, e o iOS avisa o usuário | Abastecer vira hábito, sem esforço |
| 7 | **Rede alternativa:** hotspot do celular (MVP) ou rede própria do PISH (v2) | Redes de convidados, de faculdade ou de hotel bloqueiam a conversa entre aparelhos |
| 8 | **Remessas que cabem no tempo:** a IA limita cada remessa pela vazão medida (ex.: 0,5 MB/s × 30 min ≈ 900 MB), com remoções primeiro e prioridade para fixados e manuais | Sessões previsíveis, sem envios pela metade |
| 9 | **Um canal para tudo:** arquivos, remoções, playlists, eventos de uso (com confirmação), firmware assinado e acerto do relógio | Menos protocolos para manter; o dispositivo não precisa de internet para nada |
| 10 | **Permissões explicadas:** rede local no iOS e no Android 17+; serviço em primeiro plano e notificação no Android | Evita que o usuário negue a permissão sem entender e o envio falhe |

**Limites a aceitar conscientemente:**

- **O celular precisa estar na mesma rede** para o dispositivo receber músicas novas. Longe de casa, o PISH toca o que já tem.
- **iOS:** o envio acontece com o app aberto, porque em segundo plano o sistema suspende o app. Remessas pequenas e pré-carregadas contornam isso ([06 §7.3](06-app-mobile.md#73-primeiro-e-segundo-plano)).
- **Vazão do ESP32:** algo entre 0,3 e 1 MB/s. Encher um cartão de 8 GB leva horas; a primeira carga de arquivos próprios pode ser feita com um leitor de cartão ([05 §6](05-dispositivo.md#6-organização-do-microsd)).

**Comparação com a alternativa anterior (o dispositivo baixa sozinho da nuvem):**

| Critério | Modo de download (escolhido) | Dispositivo baixa sozinho |
|---|---|---|
| Precisa do celular para abastecer | Sim, na mesma rede | Não |
| Firmware | Mais simples: servidor HTTP local, sem TLS de cliente nem credenciais de nuvem | Mais complexo: TLS, credenciais, renovação de tokens |
| Bateria do dispositivo | Wi-Fi ligado só durante o modo | Wi-Fi periódico para consultar a nuvem |
| Depende do sistema do celular | Sim (segundo plano, permissões) | Não |
| Funciona sem internet em casa | Sim, com o que já está no celular | Não |
| Segurança | Uma porta local controlada ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)) | Credenciais do dispositivo na nuvem |
| Custo de nuvem | Igual | Igual |

> O download direto pelo dispositivo continua possível como **evolução opcional** (ex.: num modelo com mais recursos), usando o mesmo manifesto.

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
| **Pré-carregamento e modo automático na carga** (remessa pronta no celular; o PISH abre o modo sozinho) | Abastecer sem esforço | Médio | MVP |
| **Rede própria do PISH** (SoftAP) para redes que isolam aparelhos | Funciona em hotel e faculdade | Baixo | v2 |
| **Dispositivo baixa sozinho da nuvem** (caminho opcional) | Abastecer sem o celular | Alto | Futuro |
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
  ESP32 clássico: [0.15, 0.80]
  Modo de download: [0.30, 0.85]
  Sync declarativa: [0.50, 0.90]
  Pré-carregamento: [0.20, 0.72]
  Modo automático: [0.54, 0.72]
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
- Modo de download: [Apple — NSLocalNetworkUsageDescription](https://developer.apple.com/documentation/bundleresources/information-property-list/nslocalnetworkusagedescription) · [Apple TN3179 — privacidade da rede local](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy) · [Android — permissão de rede local](https://developer.android.com/privacy-and-security/local-network-permission) · [Android — limite de tempo dos serviços em primeiro plano](https://developer.android.com/develop/background-work/services/fgs/timeout) · [ESP-IDF — servidor HTTP](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_http_server.html) · [ESP-IDF — mDNS](https://docs.espressif.com/projects/esp-protocols/mdns/docs/latest/en/index.html) · [Protocolo tus (envio retomável)](https://tus.io/protocols/resumable-upload) · vazão de envio no ESP32: [fórum ESP32 (1)](https://esp32.com/viewtopic.php?t=10555), [fórum ESP32 (2)](https://esp32.com/viewtopic.php?t=11068), [arduino-esp32 #4529](https://github.com/espressif/arduino-esp32/issues/4529)
- Alternativas de chip: [Bluetooth no Pico W e licença do BTstack](https://www.raspberrypi.com/news/new-functionality-bluetooth-for-pico-w/) · [App de referência "Watch" da Infineon (CYW20721)](https://github.com/Infineon/mtb-example-btsdk-audio-watch)
- Conteúdo: [Termos da API Jamendo](https://devportal.jamendo.com/api_terms_of_use) · [Podcast Index API](https://api.podcastindex.org/developer_docs) · [ListenBrainz](https://listenbrainz.org/add-data/) · [Termos da API Last.fm](https://www.last.fm/api/tos) · [Tuned Global](https://www.tunedglobal.com/streaming-services/white-label-music)
- Precedente de mercado: [Mighty Vibe (Gear Patrol)](https://www.gearpatrol.com/tech/a537347/mighty-vibe-review/)
- Anatel: [Reaproveitamento de homologação de módulos](https://yescert.com.br/blog/anatel/modulos-iot-2026-wifi-bluetooth-zigbee-lora-reaproveitamento/)
- Custos: [Cloudflare R2 — preços](https://developers.cloudflare.com/r2/pricing/) · [Amazon CloudFront — preços](https://aws.amazon.com/cloudfront/pricing/) · [AWS: 1 TB/mês gratuito no CloudFront](https://aws.amazon.com/blogs/aws/aws-free-tier-data-transfer-expansion-100-gb-from-regions-and-1-tb-from-amazon-cloudfront-per-month)
