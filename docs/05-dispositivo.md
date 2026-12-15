# 05 — Dispositivo: hardware e firmware

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Os valores de consumo e desempenho abaixo são **estimativas** para orientar o projeto e precisam ser medidos no protótipo (Fase 0 do [roadmap](12-roadmap-e-riscos.md)).
>
> **Hardware atual:** as peças compradas, os pinos e o plano de desenvolvimento estão na [documentação oficial do hardware](hardware/README.md), que vale sobre este documento em caso de conflito.

## 1. Objetivos do hardware

| Objetivo | Meta | Requisito |
|---|---|---|
| Tocar em fones Bluetooth comuns (**áudio só por Bluetooth**, decisão da equipe) | Bluetooth Clássico: A2DP (SBC) + AVRCP | RF-20, RF-21, RF-28 |
| Tocar sem o celular, a qualquer distância dele | Tudo no microSD; nada da reprodução depende do celular | RF-27, RNF-18 |
| Receber músicas pelo **modo de download** (decisão da equipe) | Wi-Fi 2,4 GHz; porta HTTP aberta só durante o modo; o app, na mesma rede, envia os arquivos | RF-40, RF-41, RF-48 |
| Ser controlado pelo celular quando está perto | BLE (GATT); de longe, as ações ficam na fila até o próximo modo de download | RF-15, RF-33, RF-45 |
| Autonomia | ≥ 5 h tocando (mínimo de 3 h no protótipo) | RNF-01 |
| Armazenamento | microSD de até 32 GB (FAT32) no MVP | RNF-11 |
| Segurança | *Secure boot*, criptografia de flash, firmware assinado, API local com sessão autenticada | RNF-08, RNF-20 |

## 2. Diagrama de blocos

```mermaid
flowchart LR
  usb["USB-C<br/>carga e depuração"] --> chg["Carregador com power-path<br/>ex.: BQ24074"]
  bat["Bateria LiPo<br/>com proteção"] <--> chg
  chg --> pwr["Regulador buck-boost 3,3 V"]
  bat --- fg["Medidor de bateria<br/>ex.: MAX17048"]
  pwr --> soc
  subgraph soc["Módulo ESP32-WROVER-E"]
    cpu["2 núcleos Xtensa<br/>até 240 MHz"]
    radio["Rádio 2,4 GHz<br/>Wi-Fi + BT Clássico + BLE"]
    psram["PSRAM"]
    flash["Flash<br/>firmware, OTA, NVS"]
  end
  soc <-->|"SDMMC"| sd[("microSD")]
  soc <-->|"SPI"| lcd["Tela 1,3 a 1,7 pol.<br/>opcional"]
  soc <-->|"I2C"| fg
  soc <-->|"I2C"| imu["Acelerômetro<br/>v2, modo treino"]
  btn["Botões físicos"] --> soc
  soc --> vib["Motor de vibração"]
  radio -.->|"A2DP e AVRCP"| fone["Fone Bluetooth"]
  radio -.->|"BLE"| cel["Celular"]
  radio -.->|"Wi-Fi: modo de download"| ap["Rede local<br/>roteador ou hotspot do celular"]
  cel -.->|"mesma rede: envia os arquivos"| ap
```

## 3. Componentes sugeridos para o protótipo

| Bloco | Sugestão | Por quê |
|---|---|---|
| SoC/módulo | **ESP32-WROVER-E** (8–16 MB de flash, 8 MB de PSRAM) | Usa o ESP32 clássico, o único da família com **Bluetooth Clássico** (A2DP/AVRCP), além de BLE e Wi-Fi. A PSRAM dá folga para buffers de áudio, de recepção e TLS (HTTPS da API local). Módulo pré-certificado (confirmar a homologação Anatel da variante escolhida) |
| Armazenamento | Slot microSD, barramento **SDMMC** (4 bits; SPI no início do protótipo) | Barato e substituível; SDMMC é bem mais rápido que SPI |
| Bateria | LiPo com circuito de proteção. **Relógio:** 300–500 mAh. **Clip:** 800–1200 mAh | A bateria define o formato (ver §5) |
| Carregador | CI com **power-path** (ex.: BQ24074/BQ24075) | Alimenta o sistema durante a carga, permitindo ficar no modo de download carregando sem estressar a bateria |
| Regulador | **Buck-boost** de 3,3 V com baixa corrente quiescente | Aproveita toda a faixa da bateria (3,0–4,2 V); um LDO desperdiça a parte final da carga |
| Medidor de bateria | MAX17048 (I2C) | Percentual confiável sem resistor de medição |
| Tela (opcional) | TFT IPS 1,3–1,69" (ST7789) ou redonda 1,28" (GC9A01); alternativa de baixíssimo consumo: *memory LCD* | Fica apagada quase sempre. Um modelo sem tela também é viável |
| Entrada | 4 botões: central, "+", "−" e lateral | Uso às cegas, correndo |
| Feedback | Motor de vibração (ERM) com transistor de acionamento | Confirma ações sem tela |
| Sensor (v2) | Acelerômetro com contador de passos (ex.: BMA423, BMI270) | Cadência para o modo treino |
| Relógio | Cristal de 32,768 kHz | Hora precisa durante o sono (carimbo dos eventos); o app acerta a hora a cada sessão |
| Conectores | USB-C (carga) + pads de programação UART | Depuração e gravação |

### Alternativas de plataforma

**Regra da equipe:** qualquer chip escolhido precisa transmitir áudio por **Bluetooth Clássico** (A2DP Source) e ter **Wi-Fi** para o modo de download. O ESP32 clássico atende. Se for preciso trocar (ex.: por consumo de bateria), as alternativas marcadas com ✅ nas duas colunas também atendem.

| Plataforma | A2DP (fones comuns) | Wi-Fi | Consumo | Facilidade | Observação |
|---|:---:|:---:|---|---|---|
| **ESP32 (clássico)** | ✅ | ✅ | Médio | Alta, ecossistema enorme | **Recomendado para o protótipo** |
| ESP32-S3 / C3 / C6 | ❌ só BLE | ✅ | Médio | Alta | **Não transmite para fones comuns** |
| nRF5340 + nRF7002 | ❌ BT Clássico; ✅ LE Audio (LC3) | ✅ (nRF7002) | Baixo | Média | Só funciona com fones LE Audio |
| **Raspberry Pi Pico 2 W** (RP2350 + CYW43439) | ✅ | ✅ | Médio | Alta (documentação excelente) | **Alternativa direta ao ESP32 clássico:** Wi-Fi + Bluetooth 5.2 dual-mode; a pilha BTstack tem A2DP Source, e a licença comercial vem incluída |
| **Dois chips:** chip Wi-Fi (ex.: ESP32-C3/C6) + SoC de áudio Bluetooth (ex.: Infineon CYW20721) | ✅ | ✅ | Baixo no áudio | Média (dois firmwares) | **Para mais autonomia:** o SoC de áudio cuida do Bluetooth (A2DP) com pouco consumo; o CYW20721 tem um app de referência "Watch" com A2DP Source |
| Raspberry Pi Zero 2 W | ✅ | ✅ | Alto (centenas de mW) | Alta (Linux) | Bom para prova de conceito de software, ruim para vestível |
| SoC de áudio Bluetooth dedicado (usado em fones TWS) | ✅ | ❌ em geral | Muito baixo | Baixa (NDA, volume mínimo) | Opção de produto em escala; exige Wi-Fi à parte |
| ESP32-E22 (lançado em 2026) | ✅ | ✅ (Wi-Fi 6E) | Alto | Baixa (coprocessador, amostras) | Exagero para um vestível |

## 4. Armadilhas conhecidas

- **ESP32-S3 não tem Bluetooth Clássico.** É o chip de muitas placas com tela redonda. Confira antes de comprar.
- **Pinos de *strapping*:** usar SDMMC de 4 bits no ESP32 envolve o GPIO2 e o GPIO12, que definem o modo de boot e a tensão da flash. No módulo WROVER, o GPIO16 e o GPIO17 são usados pela PSRAM. Siga o guia de *pull-ups* do SD da Espressif.
- **Coexistência Wi-Fi + Bluetooth:** o rádio é compartilhado. Evite receber arquivos pelo Wi-Fi durante o streaming A2DP: por padrão, o modo de download pausa os envios enquanto a música toca (ver [02 §3.7](02-analise-e-melhorias.md#37-bateria-e-coexistência-wi-fi--bluetooth)).
- **Vazão do envio:** um servidor HTTP no ESP32 gravando no microSD rende, na prática, de ~0,25 a ~1 MB/s, conforme os buffers, o barramento (SPI × SDMMC) e o cartão. Receba em buffers de 16–32 KB, grave em blocos grandes e alinhados, use SDMMC de 4 bits e **meça já na Fase 0**.
- **Só 2,4 GHz:** o ESP32 não conecta em redes de 5 GHz. Roteadores que separam as bandas em redes isoladas, ou redes de convidados, podem impedir que o celular alcance o dispositivo; a saída é o hotspot do celular.
- **Memória interna:** Bluetooth em modo duplo (Clássico + BLE) + Wi-Fi + servidor HTTP com TLS consomem muita RAM interna. Use PSRAM para buffers e ajuste a configuração do Bluedroid.
- **Taxa de amostragem:** a fonte A2DP do ESP32 trabalha tipicamente a 44,1 kHz. A nuvem deve converter os arquivos para 44,1 kHz para evitar reamostragem no dispositivo.
- **Muitos arquivos numa pasta FAT:** as buscas ficam lentas. Distribua os arquivos em subpastas (ver §6).
- **Compatibilidade de fones:** teste com várias marcas, incluindo o volume absoluto via AVRCP.

## 5. Orçamento de energia

| Estado | O que está ativo | Corrente estimada | Observação |
|---|---|---|---|
| Tocando, tela apagada | CPU decodificando + A2DP + leituras do SD | **80–130 mA** | Principal consumo. **Medir** |
| Tocando, tela acesa | + retroiluminação | +10–30 mA | A tela acende só sob demanda |
| Modo de download | Wi-Fi recebendo + escrita no SD | 120–250 mA | Normalmente durante a carga. Fora do modo, o Wi-Fi fica desligado |
| Ocioso, conectável | *Light sleep* + anúncio BLE espaçado | 1–5 mA | |
| Desligado lógico | *Deep sleep*, só o RTC | < 0,1 mA | Acorda pelo botão |

**Autonomia ≈ capacidade × 0,85 ÷ corrente média**

| Formato | Bateria | Corrente média tocando | Autonomia estimada |
|---|---|---|---|
| Relógio | 400 mAh | 100 mA | **~3,4 h** |
| Relógio (otimizado) | 500 mAh | 80 mA | ~5,3 h |
| Clip/pingente | 1000 mAh | 100 mA | ~8,5 h |

**Como reduzir o consumo:** baixar o clock da CPU (80–160 MHz bastam para MP3/AAC), ajustar a potência de TX do Bluetooth, usar buffers de leitura grandes (menos acessos ao SD), deixar a tela apagada e entrar em *deep sleep* após inatividade.

> **Decisão em aberto:** relógio × clip. Se a autonomia medida no protótipo ficar abaixo de 3 h, o MVP deve adotar o formato clip e deixar o relógio para a v2 ([12 §4](12-roadmap-e-riscos.md#4-perguntas-em-aberto)).

## 6. Organização do microSD

```text
/pish/
  db/library.db            índice SQLite (+ arquivo de journal)
  db/library.bak           cópia de segurança do índice
  media/3f/3f9a…c2.mp3     arquivos de catálogo: nome = ID do item, pasta = 2 primeiros caracteres
  podcasts/a1/a1b2…9e.mp3  episódios (mesmo esquema)
  user/7c/7c41…0d.mp3      arquivos próprios do usuário (nome = hash SHA-256)
  tmp/                     envios parciais (*.part), mantidos para retomar; órfãos apagados após 7 dias
  fw/                      imagem de firmware recebida, antes da verificação e da instalação
  import/                  opcional: arquivos copiados por um leitor de cartão, indexados no boot como arquivos próprios
  events/000123.log        eventos pendentes de entrega ao app (append-only, criptografados)
  manifest/current.json    cópia do estado aplicado, gravada ao fim de cada sessão (usada na recuperação)
```

- Nomes por **ID** evitam caracteres inválidos e nomes longos, e não expõem títulos a quem ler o cartão.
- **Gravação atômica:** receber em `tmp/` → conferir SHA-256 → renomear para o destino → gravar no índice.
- **Retomada:** o *offset* de cada envio fica na tabela `uploads` do índice. Um envio interrompido continua do mesmo ponto na sessão seguinte.
- **Carga inicial grande (opcional):** encher o cartão pelo Wi-Fi leva horas (8 GB a 0,5 MB/s ≈ 4 h 30 min). Para a primeira carga de arquivos próprios, o usuário pode copiar os arquivos para `import/` com um leitor de cartão; o dispositivo os indexa no boot.
- **Recuperação:** se o índice corromper, o firmware o reconstrói a partir de `manifest/current.json` + varredura dos arquivos.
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
    bt["Gerenciador Bluetooth<br/>GAP, A2DP, AVRCP"]
    ble["Servidor BLE GATT"]
    dlm["Modo de download<br/>Wi-Fi, mDNS e sessão"]
    lib["Índice da biblioteca<br/>SQLite"]
    log["Registro de eventos"]
    pwr["Gerenciador de energia"]
    ota["Atualizador OTA"]
    http["API local HTTP<br/>envios, remoções, eventos"]
  end
  subgraph plat["Plataforma ESP-IDF"]
    rtos["FreeRTOS e esp_event"]
    stack["Bluedroid, esp_wifi, mDNS,<br/>esp_http_server, mbedTLS"]
    fs["FATFS, NVS criptografado"]
  end
  subgraph drv["Drivers"]
    d1["SDMMC"]
    d2["SPI da tela"]
    d3["I2C: bateria e sensor"]
    d4["GPIO: botões e vibração"]
  end
  app --> svc
  svc --> plat
  plat --> drv
```

Os módulos se comunicam por um **barramento de eventos** (`esp_event`) e filas do FreeRTOS. Nenhum serviço chama o outro diretamente de forma bloqueante.

### 7.2 Tarefas (FreeRTOS)

| Tarefa | Núcleo | Prioridade | Responsabilidade |
|---|:---:|---|---|
| `audio_decode` | 1 | Alta | Lê o SD, decodifica e preenche o buffer circular de PCM |
| Callback A2DP (Bluedroid) | 0 | Alta | Consome o PCM; o Bluedroid codifica em SBC e transmite |
| `input_ui` | 1 | Média | Botões, tela, vibração |
| `ble_gatt` | 0 | Média | Comandos e notificações para o app |
| `power` | 1 | Média | Bateria, carga, políticas de sono |
| `download_mode` | 1 | Baixa | Liga e desliga o Wi-Fi, anuncia por mDNS, controla a sessão, a inatividade e a energia |
| `event_logger` | 1 | Baixa | Grava eventos em lote no SD |
| `httpd` (servidor HTTP) | 1 | Baixa | Atende a API local: recebe os blocos, grava no SD, confere o hash e indexa (só no modo de download) |

As pilhas de rádio ficam no núcleo 0. A decodificação fica no núcleo 1 para não competir com elas. O servidor HTTP tem prioridade menor que o áudio: se o usuário tocar música durante o modo de download, a reprodução não falha, e o envio fica mais lento ou pausa.

### 7.3 Pipeline de áudio

```mermaid
flowchart LR
  sd[("microSD")] --> rd["Leitor com buffer<br/>na PSRAM"]
  rd --> dec["Decodificador<br/>MP3 ou AAC"]
  dec --> pcm["PCM 44,1 kHz<br/>16 bits estéreo"]
  pcm --> gain["Ganho<br/>volume + normalização"]
  gain --> ring["Buffer circular"]
  ring --> sbc["Codificador SBC<br/>Bluedroid"]
  sbc --> a2dp["A2DP"]
  a2dp -.-> fone["Fone"]
```

- **Formatos no dispositivo:** MP3 (obrigatório) e AAC-LC (desejável, comum em podcasts). O restante é convertido na nuvem.
- **Normalização de volume:** a nuvem calcula o ganho de cada faixa (loudness, EBU R128) e o envia no manifesto; o app o repassa junto com o arquivo, e o dispositivo aplica o ganho sem precisar analisar o áudio.
- **Bibliotecas de referência:** ESP-IDF (A2DP), ESP32-A2DP e arduino-audio-tools para o protótipo rápido.

### 7.4 Máquina de estados do dispositivo

```mermaid
stateDiagram-v2
  state "Inicializando" as Init
  state "Não configurado" as Unclaimed
  state "Provisionando" as Prov
  state "Ocioso" as Idle
  state "Tocando" as Play
  state "Pausado" as Pause
  state "Modo de download" as Dl
  state "Atualizando firmware" as Ota
  state "Sono profundo" as Sleep
  [*] --> Init
  Init --> Unclaimed: sem dono
  Init --> Idle: já configurado
  Unclaimed --> Prov: app conecta via BLE
  Prov --> Idle: claim, chave da rede local e Wi-Fi concluídos
  Idle --> Play: play
  Play --> Pause: pause ou fone desconectou
  Pause --> Play: play
  Pause --> Idle: 10 min sem uso
  Idle --> Dl: pedido do app, botão ou carga em rede conhecida
  Dl --> Idle: sessão encerrada, inatividade ou bateria baixa
  Dl --> Play: play, envios pausam
  Dl --> Ota: firmware recebido e verificado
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
| Abrir ou fechar o modo de download | Central + lateral (2 s) | — |
| Ligar / desligar | Lateral, pressão longa (5 s) | — |

## 8. Atualização de firmware (OTA)

**Tabela de partições (flash de 8 MB, sugestão):**

| Partição | Tamanho | Uso |
|---|---|---|
| `nvs` (criptografada) | 64 KB | Chaves de pareamento dos celulares, chave do certificado da API local, redes Wi-Fi, configurações |
| `otadata` | 8 KB | Qual partição está ativa |
| `phy_init` | 4 KB | Calibração de RF |
| `ota_0` | 3 MB | Firmware A |
| `ota_1` | 3 MB | Firmware B |
| `coredump` | 64 KB | Diagnóstico de falhas |
| `storage` | restante | Dados auxiliares (LittleFS) |

**Fluxo:**

O dispositivo não acessa a internet, então **o app entrega o firmware** no modo de download:

1. A nuvem libera a versão para o dispositivo (canal e percentual) e a inclui no manifesto; o app baixa a imagem da CDN para o cache.
2. No modo de download, se o dispositivo estiver **carregando** e acima de 50%, o app envia a imagem (envio retomável para `fw/`) e pede a instalação (`POST /api/v1/firmware/install`).
3. O dispositivo verifica a assinatura (*Secure Boot V2*) e a versão mínima (contra *downgrade*) **antes** de gravar na partição inativa. O caminho não importa: uma imagem sem assinatura válida é recusada.
4. Ao fim da sessão, reinicia e roda um **autoteste** (SD monta, Bluetooth inicia, BLE anuncia, Wi-Fi conecta).
5. Se passar, marca a imagem como válida. Se falhar ou travar, o bootloader **volta para a versão anterior**.
6. O resultado aparece no estado do dispositivo, e o app o relata à nuvem na sessão seguinte. A nuvem controla a **liberação gradual** (percentual de dispositivos, canais estável e beta).

## 9. Segurança do dispositivo

| Ameaça | Medida |
|---|---|
| Firmware malicioso | *Secure Boot V2* + imagem assinada verificada pelo próprio dispositivo, com proteção contra *downgrade*; JTAG desabilitado em produção |
| Roubo de segredos da flash (chaves de pareamento, senha do Wi-Fi) | Criptografia de flash + NVS criptografado |
| Comandos BLE de um intruso | Pareamento **LE Secure Connections** com confirmação (código na tela ou botão); pareamento só quando o usuário ativa; comandos sensíveis exigem vínculo (*bond*) |
| Cartão lido num computador | Arquivos nomeados por ID; log de eventos criptografado e apagado após o envio; nenhum token ou senha no cartão |
| Acesso indevido à API local (outro aparelho na mesma rede) | Porta aberta só no modo de download; sessão por desafio-resposta com a chave de pareamento; um cliente por vez; só IPv4 privado; limites de tamanho e formato; HTTPS com certificado fixado a partir do piloto ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)) |
| Arquivo adulterado na rede local | SHA-256 de ponta a ponta, conferido antes de indexar |
| Conteúdo licenciado (futuro) | Criptografia por arquivo com chave vinculada ao dispositivo (DRM), exigida pelas gravadoras |

## 10. Caminho de prototipagem

| Etapa | Objetivo | Hardware | Critério de saída |
|---|---|---|---|
| 0. Prova de conceito | Tocar MP3 do microSD num fone Bluetooth e medir o envio HTTP → microSD | Placa de desenvolvimento ESP32 (WROVER) + módulo microSD + fone | 1 h tocando sem falhas; corrente medida; vazão de envio medida (meta ≥ 0,5 MB/s) |
| 1. Controles e índice | Botões, playlists, SQLite, eventos | + botões e tela | Navegar e registrar eventos |
| 2. BLE + app mínimo | Parear, listar, remover, configurar Wi-Fi | + app | Comandos em ≤ 300 ms |
| 3. Modo de download | Receber arquivos pela API local, primeiro de um script (curl/Python) e depois do app | + roteador doméstico, celulares Android e iOS | 100 itens sem corrupção; retomada após queda; descoberta por mDNS; vazão medida |
| 4. Energia real | Bateria, carregador, buck-boost, medidor | Placa perfurada | Autonomia medida dentro da meta |
| 5. Placa própria | PCB (KiCad) + case impresso em 3D | PCB | Cabe no formato-alvo |

> **Dica:** para as etapas 0–1, Arduino/PlatformIO com as bibliotecas ESP32-A2DP e arduino-audio-tools é o caminho mais rápido (o projeto aberto [ESP32MP3](https://github.com/GiacoBot/ESP32MP3) faz algo muito parecido). A partir da etapa 2, o recomendado é o **ESP-IDF**, pelo controle fino de memória, segurança e OTA.
