# 05 — Dispositivo: hardware e firmware

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **Decisão da equipe:** o dispositivo só tem **Bluetooth**. Todo o áudio chega pelo celular via Bluetooth, e o microcontrolador é escolhido para tornar isso viável ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte), [ADR-007](13-decisoes-de-arquitetura.md#adr-007--microcontrolador-bluetooth-dual-mode-escolhido-por-medição)).
>
> Os valores de consumo e vazão abaixo são **estimativas** e precisam ser medidos no protótipo (Fase 0 do [roadmap](12-roadmap-e-riscos.md)).

## 1. Objetivos do hardware

| Objetivo | Meta | Requisito |
|---|---|---|
| Tocar em fones Bluetooth comuns | Bluetooth Clássico: A2DP (SBC) + AVRCP | RF-20, RF-21 |
| Receber tudo do celular por Bluetooth | BLE 5 com LE 2M PHY, pacotes longos (DLE) e L2CAP CoC; vazão ≥ 60 KB/s com iPhone e ≥ 100 KB/s com Android | RF-12, RNF-02 |
| Ser controlado pelo celular | BLE (GATT) | RF-15, RF-33 |
| Autonomia | ≥ 5 h tocando (mínimo de 3 h no protótipo) | RNF-01 |
| Armazenamento | microSD de 8–32 GB (FAT32) | RNF-11 |
| Segurança | Boot seguro, flash protegida, firmware assinado, manifestos assinados | RNF-08 |
| Sem Wi-Fi | Nenhuma rede além do Bluetooth | P-02 |

## 2. Diagrama de blocos

```mermaid
flowchart LR
  usb["USB-C<br/>carga e depuração"] --> chg["Carregador com power-path"]
  bat["Bateria LiPo<br/>com proteção"] <--> chg
  chg --> pwr["Regulador 3,3 V"]
  bat --- fg["Medidor de bateria<br/>ex.: MAX17048"]
  pwr --> soc
  subgraph soc["SoC Bluetooth dual-mode"]
    cpu["CPU<br/>decodifica o áudio"]
    radio["Rádio Bluetooth<br/>Clássico + BLE"]
    mem["RAM e flash<br/>firmware A/B"]
  end
  soc <-->|"SPI ou SDIO"| sd[("microSD")]
  soc <-->|"SPI"| lcd["Tela pequena<br/>opcional"]
  soc <-->|"I2C"| fg
  soc <-->|"I2C"| imu["Acelerômetro<br/>v2, modo treino"]
  btn["Botões físicos"] --> soc
  soc --> vib["Motor de vibração"]
  radio -.->|"Clássico: A2DP e AVRCP"| fone["Fone Bluetooth"]
  radio -.->|"BLE: controle e arquivos"| cel["Celular"]
```

## 3. Plataforma: escolha do microcontrolador

### 3.1 O que o chip precisa ter

1. **Bluetooth dual-mode:** Clássico (BR/EDR) para A2DP Source + AVRCP (fones comuns) **e** BLE no mesmo rádio.
2. **BLE rápido:** LE 2M PHY, *Data Length Extension* (pacotes de 251 bytes), MTU grande, L2CAP CoC e LE Secure Connections. É isso que define a velocidade de transferência, principalmente no iPhone, que só permite BLE para apps comuns.
3. **CPU e RAM** para decodificar Opus/MP3 e manter buffers de áudio e de transferência.
4. **Interface para microSD** (SPI ou SDIO).
5. **Baixo consumo**, SDK acessível, placas de avaliação e módulos pré-certificados (Anatel).

### 3.2 Candidatos

| Plataforma | Bluetooth | LE 2M PHY | Prós | Contras |
|---|---|:---:|---|---|
| **Infineon AIROC CYW20721** (favorito no papel) | Dual-mode 5.x | ✅ | SoC feito para áudio e baixo consumo (Cortex-M4 96 MHz, 448 KB de RAM, 1 MB de flash); SDK público (ModusToolbox/BTSDK); app de referência **"Watch"** com A2DP Source, AVRCP e BLE, tocando MP3; módulos prontos | Comunidade menor; RAM e CPU justas (validar Opus e microSD via SPI); espaço para firmware A/B limitado |
| **ESP32 clássico (WROVER-E)** (base de comparação) | Dual-mode 4.2 | ❌ | O mais fácil e barato; comunidade enorme; bibliotecas prontas (ESP32-A2DP); SPP rápido no Android (~1,4–1,6 Mbps) | BLE mais lento, sobretudo no iPhone; consumo alto (80–130 mA tocando); o Wi-Fi do chip fica desligado |
| **Raspberry Pi Pico 2 W** (RP2350 + CYW43439) | Dual-mode 5.2 | A confirmar | Documentação excelente; licença comercial do BTstack incluída (A2DP, AVRCP, SPP, BLE) | Relato de limitação de DLE no CYW43439, que derruba a vazão BLE; medir antes de adotar |
| Dois chips: nRF5340 + transmissor Bluetooth Clássico | BLE 5.x (nRF) + Clássico (módulo) | ✅ | Melhor vazão e consumo no BLE; caminho para LE Audio | Dois rádios e dois firmwares; mais complexo e caro |
| SoC de áudio dedicado (Qualcomm, Airoha, BES, Realtek, Actions) | Dual-mode 5.x | ✅ | Menor consumo; é o que os fones TWS usam | NDA e volume mínimo; só na fase de produto |

**Descartados:** ESP32-S3, C3, C6 e H2 (sem Bluetooth Clássico, não transmitem para fones comuns); ESP32-E22 (coprocessador com Wi-Fi 6E lançado em 2026: consumo e complexidade incompatíveis com um vestível).

### 3.3 Recomendação: decidir por medição

Na **Fase 0**, montar o mesmo teste nas placas de avaliação do **ESP32 clássico** (base) e do **CYW20721** (favorito), e opcionalmente no Pico 2 W:

| Medida | Como | Meta |
|---|---|---|
| Vazão BLE celular → dispositivo | Enviar 20 MB por L2CAP CoC e por GATT, com iPhone e com Android | ≥ 60 KB/s (iPhone), ≥ 100 KB/s (Android) |
| A2DP | 1 h tocando Opus/MP3 do microSD num fone comum | Sem falhas audíveis |
| A2DP + BLE ao mesmo tempo | Transferir enquanto toca | Medir a queda de vazão e verificar se há falhas |
| Consumo | Medidor de corrente (ex.: INA219) tocando, transferindo e ocioso | Autonomia ≥ 5 h com a bateria do formato escolhido |
| Folga de CPU | Uso de CPU decodificando Opus + codificando SBC | ≤ 60% |

**Regra de decisão:** fica o chip que atingir as metas. Se nenhum atingir a de vazão no iPhone, a alternativa de dois chips (nRF5340 + transmissor Clássico) entra na avaliação. Isso segue a diretriz da equipe: **troca-se o microcontrolador, não a decisão de usar só Bluetooth.**

**Por que o CYW20721 é o favorito no papel:** é o único candidato acessível a estudantes que junta Bluetooth dual-mode 5.x, LE 2M PHY, consumo de SoC de áudio e um app de referência de relógio com A2DP.

**Futuro:** quando a maioria dos fones tiver **LE Audio** (codec LC3), um chip só-BLE (ex.: nRF5340/nRF54) poderá cuidar do áudio e dos dados sozinho.

## 4. Armadilhas conhecidas

- **ESP32-S3 não tem Bluetooth Clássico.** É o chip de muitas placas com tela redonda. Confira antes de comprar.
- **iPhone não permite Bluetooth Clássico serial (SPP)** para apps comuns (exige o programa MFi). O caminho universal é o **BLE otimizado**; o SPP fica como via rápida só no Android.
- **Rádio compartilhado:** A2DP (Clássico) e transferência (BLE) dividem o tempo de rádio. Transferir durante a reprodução derruba a vazão e pode causar falhas. Por isso, transfira com o dispositivo carregando e sem tocar.
- **L2CAP CoC** precisa de suporte no SDK do chip **e** no app. Bibliotecas multiplataforma nem sempre expõem essa API, e pode ser necessário um plugin nativo (Kotlin/Swift). O GATT com escrita sem resposta funciona em todas e é o ponto de partida.
- **Parâmetros de conexão:** durante a transferência, pedir 2M PHY, DLE, MTU máximo e intervalo curto (o iOS aceita no mínimo 15 ms; no Android, prioridade de conexão alta). Depois, voltar a parâmetros econômicos.
- **Taxa de amostragem:** Opus é nativo em 48 kHz, e os fones A2DP aceitam SBC em 48 kHz. Padronizar o catálogo em 48 kHz evita reamostragem. Arquivos próprios em 44,1 kHz exigem reconfigurar o *stream* A2DP ou reamostrar, o que o app pode resolver convertendo antes de enviar.
- **Muitos arquivos numa pasta FAT:** as buscas ficam lentas. Distribua os arquivos em subpastas (ver §6).
- **Compatibilidade de fones:** teste com várias marcas, incluindo o volume absoluto via AVRCP.

## 5. Orçamento de energia

| Estado | ESP32 clássico | SoC de áudio dual-mode | Observação |
|---|---|---|---|
| Tocando (A2DP), tela apagada | **80–130 mA** | Muito menor (hipótese: ~25 mA) | Principal consumo. **Medir** |
| Tela acesa | +10–30 mA | +10–30 mA | Acende só sob demanda |
| Recebendo arquivos (BLE) | ~100 mA | Baixo | Normalmente durante a carga |
| Ocioso, conectável | 1–5 mA | < 1 mA | Anúncio BLE espaçado |
| Desligado lógico | < 0,1 mA | < 0,1 mA | Acorda pelo botão |

**Autonomia ≈ capacidade × 0,85 ÷ corrente média**

| Cenário | Bateria | Corrente média tocando | Autonomia estimada |
|---|---|---|---|
| Relógio com ESP32 | 400 mAh | 100 mA | ~3,4 h |
| Clip com ESP32 | 1000 mAh | 100 mA | ~8,5 h |
| Relógio com SoC de áudio (hipótese) | 400 mAh | 25 mA | **~13 h** |

Se a hipótese do SoC de áudio se confirmar na medição, o **formato relógio fica viável com folga**, o que é mais um motivo para testá-lo na Fase 0.

**Como reduzir o consumo:** baixar o clock da CPU, ajustar a potência de transmissão, usar buffers de leitura grandes (menos acessos ao SD), deixar a tela apagada e entrar em sono profundo após inatividade.

> **Decisão em aberto:** relógio × clip, a partir da autonomia medida ([12 §4](12-roadmap-e-riscos.md#4-perguntas-em-aberto)).

## 6. Organização do microSD

```text
/pish/
  db/library.db            índice SQLite (+ arquivo de journal)
  db/library.bak           cópia de segurança do índice
  media/3f/3f9a…c2.opus    arquivos de catálogo: nome = ID do item, pasta = 2 primeiros caracteres
  podcasts/a1/a1b2…9e.opus episódios (mesmo esquema)
  user/7c/7c41…0d.mp3      arquivos próprios do usuário (nome = hash SHA-256)
  tmp/                     transferências parciais (*.part), com o último bloco confirmado
  events/000123.log        eventos pendentes de envio (append-only, criptografados)
  manifest/current.cbor    último manifesto assinado aplicado (usado na recuperação)
```

- Nomes por **ID** evitam caracteres inválidos e nomes longos, e não expõem títulos a quem ler o cartão.
- **Gravação atômica:** receber em `tmp/` → conferir o SHA-256 → renomear para o destino → gravar no índice.
- **Recuperação:** se o índice corromper, o firmware o reconstrói a partir de `manifest/current.cbor` + varredura dos arquivos.
- **Tamanho do cartão:** com transferência só por Bluetooth, o limite prático é o tempo de transferência. Um cartão de **8–16 GB** já sobra (~2.700 a 5.400 músicas em Opus 96 kbps).
- O esquema do índice local está em [07 §6](07-banco-de-dados.md#6-banco-local-do-dispositivo-sqlite).

## 7. Arquitetura do firmware

### 7.1 Camadas

```mermaid
flowchart TB
  subgraph app["Aplicação"]
    sm["Máquina de estados do dispositivo"]
    player["Controlador do player<br/>filas, aleatório inteligente"]
    cmd["Despachante de comandos<br/>botões, AVRCP, BLE"]
    ui["Interface<br/>tela e vibração"]
  end
  subgraph svc["Serviços"]
    audio["Pipeline de áudio"]
    bt["Gerenciador Bluetooth Clássico<br/>GAP, A2DP, AVRCP"]
    ble["Servidor BLE<br/>GATT e L2CAP"]
    xfer["Receptor de transferências<br/>blocos, retomada, hash"]
    sync["Aplicador de manifestos<br/>verifica assinatura, remove, indexa"]
    lib["Índice da biblioteca<br/>SQLite"]
    log["Registro de eventos"]
    pwr["Gerenciador de energia"]
    ota["Atualizador de firmware"]
  end
  subgraph plat["Plataforma do chip"]
    rtos["RTOS e fila de eventos"]
    stack["Pilha Bluetooth dual-mode"]
    fs["FatFs, criptografia, armazenamento seguro"]
  end
  subgraph drv["Drivers"]
    d1["microSD"]
    d2["SPI da tela"]
    d3["I2C: bateria e sensor"]
    d4["GPIO: botões e vibração"]
  end
  app --> svc
  svc --> plat
  plat --> drv
```

Os módulos se comunicam por um **barramento de eventos** e filas. Nenhum serviço chama o outro diretamente de forma bloqueante.

### 7.2 Tarefas

| Tarefa | Prioridade | Responsabilidade |
|---|---|---|
| `audio_decode` | Alta | Lê o SD, decodifica e preenche o buffer circular de PCM |
| Callback A2DP (pilha Bluetooth) | Alta | Consome o PCM; a pilha codifica em SBC e transmite |
| `input_ui` | Média | Botões, tela, vibração |
| `ble_link` | Média | Comandos, notificações e canal de dados com o app |
| `xfer_writer` | Média | Grava os blocos recebidos no SD em lotes (ex.: 16–32 KB), confirma e calcula o hash |
| `power` | Média | Bateria, carga, políticas de sono |
| `manifest_apply` | Baixa | Verifica assinaturas, aplica remoções e atualiza o índice e as playlists |
| `event_logger` | Baixa | Grava eventos em lote no SD |

Em chips com dois núcleos (ESP32), a pilha de rádio fica num núcleo e a decodificação no outro.

### 7.3 Pipeline de áudio

```mermaid
flowchart LR
  sd[("microSD")] --> rd["Leitor com buffer"]
  rd --> dec["Decodificador<br/>Opus ou MP3"]
  dec --> pcm["PCM 48 kHz<br/>16 bits estéreo"]
  pcm --> gain["Ganho<br/>volume + normalização"]
  gain --> ring["Buffer circular"]
  ring --> sbc["Codificador SBC<br/>pilha Bluetooth"]
  sbc --> a2dp["A2DP"]
  a2dp -.-> fone["Fone"]
```

- **Formatos no dispositivo:** **Opus** (padrão do catálogo e dos podcasts recomprimidos) e **MP3** (compatibilidade com arquivos próprios). O restante o app ou a nuvem converte antes de enviar.
- **Normalização de volume:** a nuvem calcula o ganho de cada faixa (loudness, EBU R128) e o envia no manifesto; o dispositivo só aplica.
- **Referências:** ESP32-A2DP + arduino-audio-tools (ESP32); app de referência "Watch" do BTSDK (CYW20721).

### 7.4 Máquina de estados do dispositivo

```mermaid
stateDiagram-v2
  state "Inicializando" as Init
  state "Não configurado" as Unclaimed
  state "Vinculando" as Prov
  state "Ocioso" as Idle
  state "Tocando" as Play
  state "Pausado" as Pause
  state "Recebendo do celular" as Sync
  state "Atualizando firmware" as Ota
  state "Sono profundo" as Sleep
  [*] --> Init
  Init --> Unclaimed: sem dono
  Init --> Idle: já configurado
  Unclaimed --> Prov: app conecta via BLE
  Prov --> Idle: vínculo concluído
  Idle --> Play: play
  Play --> Pause: pause ou fone desconectou
  Pause --> Play: play
  Pause --> Idle: 10 min sem uso
  Idle --> Sync: celular conectado com manifesto novo
  Sync --> Idle: concluído, orçamento esgotado ou celular desconectou
  Sync --> Play: play, transferência pausa
  Idle --> Ota: imagem recebida e verificada, carregando
  Ota --> Init: reinicia
  Idle --> Sleep: 30 min sem uso
  Sleep --> Init: botão
  note right of Sleep
    Bateria crítica em qualquer estado:
    salva o estado e vai para o sono profundo
  end note
```

### 7.5 Controles

| Ação | Botão | Pelo fone (AVRCP) |
|---|---|---|
| Tocar / pausar | Central, clique | Play/Pause |
| Próxima faixa | Central, clique duplo | Next |
| Faixa anterior | Central, clique triplo | Previous |
| Volume | "+" / "−" | Volume (absoluto, se suportado) |
| **Curtir** (sinal para a IA) | Central, pressão longa (1 s) → vibração dupla | — |
| Trocar playlist ou modo | Lateral, clique (Todas → Favoritas → Descobertas → Podcasts) | — |
| Parear fone | Lateral, pressão longa (3 s) | — |
| Sincronizar agora (com o celular conectado) | Central + lateral (2 s) | — |
| Ligar / desligar | Lateral, pressão longa (5 s) | — |

## 8. Atualização de firmware (OTA)

A atualização também passa **pelo celular, via Bluetooth**:

1. O app consulta a nuvem, baixa a imagem **assinada** e a guarda no cache.
2. Com o dispositivo **carregando** e a bateria acima de 50%, o app transfere a imagem pelo mesmo protocolo de blocos das músicas (tipo `firmware`). Uma imagem de ~1 MB leva poucos minutos.
3. O dispositivo grava a imagem na **área inativa** (esquema A/B) e verifica a assinatura com o mecanismo de boot seguro do chip.
4. Reinicia e roda um **autoteste** (SD monta, Bluetooth Clássico e BLE iniciam).
5. Se passar, marca a imagem como válida. Se falhar ou travar, o bootloader **volta para a versão anterior**.
6. A nuvem controla a **liberação gradual** (percentual de dispositivos, canais estável e beta) e recebe o resultado no relatório.

> **Espaço para A/B:** o ESP32 usa duas partições na flash externa (ex.: 2 × 3 MB). Num SoC com 1 MB de flash interna (CYW20721), é preciso verificar se o esquema de OTA do SDK comporta duas imagens ou se será necessária uma flash externa.

## 9. Segurança do dispositivo

| Ameaça | Medida |
|---|---|
| Firmware malicioso | Boot seguro do chip (ex.: *Secure Boot V2* no ESP32) + imagens assinadas; depuração (JTAG/SWD) desabilitada em produção |
| Conteúdo injetado por um app ou celular comprometido | Só aceita itens listados num **manifesto assinado pela nuvem** (com hash de cada arquivo) ou arquivos próprios enviados numa sessão autenticada pelo usuário |
| Relatórios forjados ou repetidos | Relatórios e eventos **assinados pelo dispositivo** (chave de fábrica), com contador crescente contra repetição |
| Roubo de chaves da flash | Criptografia/proteção da flash e armazenamento seguro de chaves |
| Comandos BLE de um intruso | Pareamento **LE Secure Connections** com confirmação (código na tela ou botão); pareamento só no modo de pareamento; comandos sensíveis exigem vínculo e confirmação física |
| Cartão lido num computador | Arquivos nomeados por ID; log de eventos criptografado e apagado após o envio; nenhuma chave no cartão |
| Conteúdo licenciado (futuro) | Criptografia por arquivo com chave vinculada ao dispositivo (DRM), exigida pelas gravadoras |

Sem Wi-Fi, o dispositivo **não tem acesso direto à internet**, o que elimina toda uma classe de ataques remotos.

## 10. Caminho de prototipagem

| Etapa | Objetivo | Hardware | Critério de saída |
|---|---|---|---|
| 0. Comparação de plataformas | Medir vazão BLE (iPhone e Android), A2DP e consumo ([§3.3](#33-recomendação-decidir-por-medição)) | Placas de avaliação: ESP32 (WROVER) e CYW20721 (ex.: CYW920721M2EVK-02); Pico 2 W opcional; módulo microSD; fone; medidor de corrente | Chip escolhido pelas metas |
| 1. Player autônomo | Tocar do microSD, botões, índice SQLite, eventos | + botões e tela | Um dia inteiro de uso sem celular |
| 2. BLE + app mínimo | Parear, listar, remover, transferir um arquivo com retomada | + app | Vazão dentro da meta; retomada funcionando |
| 3. Sincronização completa | Manifesto assinado, fila de transferência, relatório assinado | + servidor de teste | 50 itens sem corrupção; interrupções retomadas |
| 4. Energia real | Bateria, carregador, regulador, medidor | Placa perfurada | Autonomia medida dentro da meta |
| 5. Placa própria | PCB (KiCad) + case impresso em 3D | PCB | Cabe no formato-alvo |

> **Dica:** no ESP32, o projeto aberto [ESP32MP3](https://github.com/GiacoBot/ESP32MP3) (MP3 do microSD para fone via A2DP) é uma boa base. No CYW20721, comece pelo app de referência ["Watch"](https://github.com/Infineon/mtb-example-btsdk-audio-watch) da Infineon, que já faz A2DP Source + AVRCP + BLE.
