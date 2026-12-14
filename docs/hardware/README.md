# Hardware e firmware · documentação oficial

> **Fonte de verdade do hardware e do firmware da pulseira SoundWatch.** Consulte este documento antes de desenvolver qualquer coisa. Em caso de conflito com o [05 — Dispositivo](../05-dispositivo.md), que é a proposta inicial, vale este documento.
>
> **Última atualização:** 08/12/2026 · **Fase atual:** Partes 4 e 5 com código pronto, falta testar na placa

## 1. Regras de uso

1. Antes de desenvolver qualquer parte, leia este documento: os requisitos, as decisões, os pinos e o critério de "pronto" da parte.
2. Todo requisito novo entra na [tabela de requisitos](#7-requisitos) com o próximo ID (RH-xx), a data, a parte e a origem.
3. Toda decisão nova entra na [tabela de decisões](#8-decisões), com o motivo.
4. Use só os pinos da [tabela de pinos](#42-pinos). Para mudar um pino, atualize a tabela antes do código.
5. Até a Parte 6, tudo funciona pelo cabo USB. A bateria, o TP4056 e o TPS63020 ficam desconectados.
6. Uma parte só está concluída quando cumpre o "pronto quando". Marque a data no [quadro de status](#6-plano-de-desenvolvimento).
7. Toda mudança neste documento entra no [histórico](#10-histórico).

## 2. Marcos

| Marco | Quando | O que vale |
|---|---|---|
| Apresentação do hardware | Semana de 9/11/2026 | Alimentação pelo cabo USB, sem baterias. O que será mostrado ainda está em aberto ([P-06](#9-pendências)). |

## 3. Componentes

| Componente | Modelo | Função | Ligação | Situação |
|---|---|---|---|---|
| Microcontrolador | ESP32 DevKit V1 de 30 pinos (micro-USB, CP2102), módulo ESP32-WROOM-32 (confirmado em 07/12/2026) | Bluetooth Clássico para o fone, Wi-Fi e controle de tudo | USB do computador nas Partes 0 a 5 | Comprado |
| Tela | LCD TFT redonda 1,28", 240 × 240, controlador GC9A01 (confirmado). Pinos: RST, CS, DC, SDA, SCL, GND e VCC. Sem pino BLK: a luz de fundo fica acesa enquanto houver VCC | Interface | SPI (HSPI), 3,3 V | Comprado |
| Cartão | Breakout microSD 3V (Adafruit 4682 ou compatível) | Guardar as músicas | SPI (VSPI), 3,3 V | Comprado |
| Botões | 4 push buttons de silicone, toque suave, em cruz com o botão giratório no meio | Direita: próxima; esquerda: anterior; cima: confirmar; baixo: voltar e volume (ver "Mapa de controles", na Parte 5) | GPIO com pull-up interno | Comprado |
| Botão giratório | Encoder EC11 com clique: 3 pinos de um lado (A, comum, B), 2 do outro (clique) e 2 abas de metal só para fixar | Navegar nas listas e mudar o volume (girar). Segurar o clique 5 s abre o Bluetooth (seção "Mapa de controles", na Parte 5) | GPIO com pull-up interno | Comprado |
| Regulador | TPS63020, saída de 3,3 V (buck-boost), módulo de 27 × 19 mm com saída escolhida por jumper de solda (5V, 4V2, 3V3): **conferir que está em 3V3** antes de ligar | Bateria para 3,3 V | Pino 3V3 do DevKit | Comprado · só na Parte 6 |
| Carregador | TP4056 com proteção, USB-C | Carregar e proteger a bateria | B+/B− na bateria, OUT+/OUT− na carga | Comprado · só na Parte 6 |
| Bateria | 2 × 18650 iguais, em paralelo | Energia | TP4056 | Planejado · Parte 6 |

**Para ter à mão durante o desenvolvimento**

- Cartão microSD de 16 a 32 GB, em FAT32.
- Um fone Bluetooth qualquer.
- Cabo USB de dados (cabo só de carga não grava o código).
- Protoboard e jumpers macho-fêmea.
- Ferro de solda e estanho.
- Para a Parte 6: suporte de 2 × 18650 ligado em paralelo, capacitor eletrolítico de 220 µF (10 V), 2 resistores de 100 kΩ e multímetro.
- Para desligar a tela na Parte 6: um transistor PNP (BC327) ou um MOSFET canal P (AO3401), um resistor de 1 kΩ e um de 10 kΩ.
- Opcional, para a vibração: motor de vibração tipo moeda, transistor NPN (BC337 ou 2N2222), diodo 1N4148 e resistor de 1 kΩ.

## 4. Alimentação e pinos

### 4.1 Alimentação

**Partes 0 a 5 (fase atual):** o USB do computador alimenta o DevKit, e o regulador da própria placa gera os 3,3 V da tela e do cartão.

```mermaid
flowchart LR
  pc["Computador (USB)"] --> esp["ESP32 DevKit<br/>regulador 3,3 V da placa"]
  esp -->|"SPI (VSPI)"| sd["Breakout microSD 3V"]
  esp -->|"SPI (HSPI)"| tela["Tela redonda 1,28 pol."]
  bot["Botões de silicone"] --> esp
  enc["Botão giratório"] --> esp
  esp -.->|"Bluetooth Clássico (A2DP)"| fone["Fone Bluetooth"]
```

**Parte 6 (por último):** a bateria entra no lugar do USB.

```mermaid
flowchart LR
  bat["2 × 18650 em paralelo"] -->|"B+ / B−"| tp["TP4056 com proteção"]
  tp -->|"OUT+ / OUT−"| tps["TPS63020 3,3 V"]
  tps -->|"3,3 V e capacitor de 220 µF"| esp["Pino 3V3 do DevKit"]
  bat -.->|"divisor 100k / 100k"| adc["GPIO 35 (ADC)"]
```

- As duas pilhas precisam ser iguais e estar com a mesma tensão antes de ligar (diferença de até 0,1 V).
- Confira o suporte com o multímetro: precisa dar uns 3,7 V. Se der 7,4 V, ele está em série.
- Ligue a carga no OUT+/OUT− do TP4056, para a proteção cortar a energia quando a bateria esvaziar.
- Meça a saída do TPS63020 antes de ligar na placa: precisa dar 3,3 V.
- Enquanto o USB estiver ligado, deixe a bateria desconectada (tire o fio do OUT+). A ligação das duas fontes juntas fica para a placa final.

### 4.2 Pinos

Proposta, a confirmar na montagem.

| Função | Sinal | GPIO | Observação |
|---|---|---|---|
| Cartão SD (VSPI) | SCK | 18 | No módulo: CLK |
| | MISO (DO) | 5 | No módulo: DO, DAT0 ou D0. Trocado com o CS em 12/12/2026, para seguir a placa montada |
| | MOSI (DI) | 23 | No módulo: DI ou CMD |
| | CS | 19 | No módulo: CS, DAT3 ou D3. Trocado com o MISO em 12/12/2026. D1 e D2 (DAT1 e DAT2) ficam soltos: só servem no modo SDIO |
| | DET | 39 | Opcional; só entrada, o módulo já tem o resistor |
| Tela (HSPI) | SCL | 14 | |
| | SDA | 13 | |
| | CS | 15 | |
| | DC | 27 | |
| | RST | 26 | |
| | VCC | 3V3 | Sempre direto no 3V3 (JP1 fechado). Sem o transistor do GPIO 25: decisão de 09/12/2026 |
| Botão giratório | A | 32 | Pull-up interno |
| | B | 33 | Pull-up interno |
| | Comum (pino do meio) | GND | |
| | Clique | 4 | O outro pino do clique vai no GND. Segurar 5 s abre a tela do Bluetooth, e nela o clique conecta o fone escolhido (RH-20). O 4 é um pino RTC (acorda o ESP32 do sono profundo): no projeto oficial, fica reservado para o botão de liga/desliga (RH-19). Com o anel giratório da caixa 3D (RH-22), o clique do EC11 não é ligado, e o GPIO 4 passa para o botão lateral de liga/desliga (RH-24): até o firmware mudar, esse botão faz o papel do clique |
| Botões (em cruz, com o giratório no meio) | Direita: próxima | 21 | Pull-up interno. O outro pino do botão vai no GND |
| | Esquerda: anterior | 22 | Pull-up interno |
| | Cima: confirmar | 16 | Pull-up interno |
| | Baixo: voltar e volume | 17 | Pull-up interno |
| Botões laterais (RH-24, proposta da caixa 3D) | Liga/desliga | 4 | Pull-up interno. O mesmo pino do clique do giratório (que não é ligado com o anel). Pino RTC: acorda o ESP32 do sono profundo |
| | Volume + | 34 | Só entrada, sem pull-up interno: resistor de 10 kΩ para o 3V3 (R6 no esquema). Lido pelo firmware desde 14/12/2026 |
| | Volume − | 36 | Só entrada, sem pull-up interno: resistor de 10 kΩ para o 3V3 (R7 no esquema). Lido pelo firmware desde 14/12/2026 |
| Vibração | Transistor | 12 | Opcional. Pino lido ao ligar: só pode ir na base do transistor NPN, pelo resistor de 1 kΩ (nada que o puxe para o 3V3) |
| Tela | Liga/desliga da tela | 25 | Parte 6. Corta o VCC da tela por um transistor, porque ela não tem pino BLK |
| Bateria | Divisor de tensão | 35 | Parte 6. ADC1, que funciona com o Wi-Fi ligado |

- **Não usar:** 0 e 2 (o ESP32 lê esses pinos ao ligar; o 2 tem o LED da placa), 6 a 11 (memória flash da placa), 1 e 3 (serial do USB). O 12 também é lido ao ligar e só serve para a vibração (ver acima): se ele estiver em 3,3 V nessa hora, o ESP32 não liga.
- **Livres:** nenhum. O 34 e o 36 passaram para os botões de volume laterais (RH-24); antes estavam livres.
- A tela e o cartão ficam em barramentos SPI separados, para um não disputar o barramento com o outro.

## 5. Base do firmware

| Item | Escolha |
|---|---|
| Framework | ESP-IDF v6.1.0, pela extensão ESP-IDF do VS Code no Windows; C/C++ com FreeRTOS |
| Bluetooth | Bluedroid; A2DP como fonte de áudio (SBC, 44,1 kHz, estéreo conjunto, qualidade média: bitpool até 35); AVRCP opcional |
| Música | MP3 (camada 3). Decodificador: minimp3, domínio público (CC0), dentro do componente `player`. Outras taxas (48 kHz, 32 kHz...) e arquivos mono são convertidos para 44,1 kHz estéreo |
| Cartão | SPI (VSPI, 20 MHz), FATFS, FAT32, 16 a 32 GB, nomes longos com acento (UTF-8) |
| Memória | Sem PSRAM: nada de buffer da tela inteira (240 × 240 × 2 = 115 KB). Wi-Fi e áudio Bluetooth juntos só a partir da subparte 4.8. Com o Bluetooth ligado, sobram cerca de 167 KB (medido na Parte 1). O player usa uns 60 KB: buffer de áudio de 16 KB, leitura de 8 KB, pilha de 24 KB e decodificador de 11 KB. Com o link congestionado, a fila de envio do A2DP pode ocupar até ~110 KB (27 pacotes de 4 KB) |
| CPU | 240 MHz. O Bluetooth fica no núcleo 0 e a decodificação do MP3 no núcleo 1 |
| Partições | Tabela própria (`firmware/partitions.csv`, desde a Parte 4): app de 3 MB, sem OTA até a atualização sem fio entrar no plano |

Cada parte vira um componente do ESP-IDF, em `firmware/components/`, com o próprio cabeçalho de funções. Cada componente é testado sozinho pelo console, e na integração as partes só chamam as funções umas das outras.

| Componente (nome provisório) | Responsabilidade | Parte |
|---|---|---|
| `dev_console` | Comandos de teste no terminal | 0 |
| `bt_audio` | Busca, pareamento, conexão A2DP e envio do áudio | 1 |
| `storage` | Cartão SD, arquivos e lista de músicas | 2 |
| `player` | Decodificação do MP3, fila, tocar, pausar e volume | 2 |
| `hw_check` | Teste da montagem: fios dos botões, do giratório e da tela | 3 |
| `input` | Botões e botão giratório | 3 |
| `display` | Tela redonda | 3 |
| `transfer` | Wi-Fi, servidor HTTP (API local) e recebimento de arquivos; mDNS depois | 4 |
| `ui` | Interface gráfica e máquina de estados | 5 |
| `power` | Bateria, medição da carga e sono profundo | 6 |

## 6. Plano de desenvolvimento

| Parte | Tema | Status | Concluída em |
|---|---|---|---|
| 0 | Ambiente e base | Concluída | 04/11/2026 |
| 1 | Conexão com o fone | Concluída (1.5 opcional fica para depois) | 11/11/2026 |
| 2 | Música do cartão no fone (MP3) | Concluída | 16/11/2026 |
| 3 | Tela, botões e botão giratório | Concluída | 22/11/2026 |
| 4 | Envio de músicas pelo Wi-Fi | Em andamento (código pronto em 08/12/2026, falta testar na placa) | — |
| 5 | Interface e integração | Em andamento (5.2 e 5.2a com código pronto, falta testar na placa) | — |
| 6 | Energia (por último, depois da apresentação) | Não iniciada | — |

### Parte 0 · Ambiente e base

Todo mundo da equipe compila e grava o mesmo projeto.

- [x] 0.1 Instalar o ESP-IDF e fixar a mesma versão para toda a equipe: v6.1.0 (feito em 04/11/2026). O repositório fica numa pasta sem acento nem espaço.
- [x] 0.2 Criar o projeto em `firmware/`, com a pasta `components/` e um componente por parte (feito em 04/11/2026).
- [x] 0.3 Ativar o Bluetooth Clássico com A2DP (Bluedroid) e uma partição de app grande, no `sdkconfig.defaults` (feito em 04/11/2026).
- [x] 0.4 Console no terminal para os comandos de teste: componente `dev_console`, com os comandos `help`, `info`, `mem` e `restart` (feito em 04/11/2026).

**Pronto quando:** o projeto compila, grava no DevKit e responde a um comando no terminal.

### Parte 1 · Conexão com o fone

O ESP32 encontra, conecta e manda áudio para um fone Bluetooth comum. Requisitos: RH-03, RH-12.

- [x] 1.1 Buscar dispositivos e listar no terminal nome, endereço e sinal (RSSI), mostrando só os de áudio (feito em 11/11/2026).
- [x] 1.2 Escolher o fone pelo número da lista, parear e conectar por A2DP (feito em 11/11/2026).
- [x] 1.3 Tocar um tom de teste gerado pelo próprio ESP32, sem depender do cartão nem do MP3 (feito em 11/11/2026).
- [x] 1.4 Salvar o fone na memória (NVS), reconectar sozinho ao ligar e tratar quedas de conexão (feito em 11/11/2026).
- [ ] 1.5 Opcional: receber os botões do fone (AVRCP).

**Pronto quando:** o tom toca no fone escolhido e a conexão volta sozinha depois de reiniciar a placa.

Código das subpartes 1.1 a 1.4: componente `bt_audio` (04/11/2026), com os comandos `bt_scan`, `bt_connect`, `bt_status`, `bt_tone`, `bt_disconnect` e `bt_forget`. Testado na placa em 11/11/2026, pelo roteiro do [README do firmware](../../firmware/README.md#testar-a-parte-1).

Memória com o Bluetooth ligado e o fone conectado: 167 KB livres, mínimo de 158 KB e maior bloco livre de 110 KB. É a base para medir o consumo do decodificador de MP3 na Parte 2.

### Parte 2 · Música do cartão no fone (MP3)

O ESP32 lê um MP3 do cartão, decodifica e toca no fone. Requisitos: RH-01, RH-02, RH-03, RH-13.

- [x] 2.1 Montar o cartão por SPI (FAT32), listar os arquivos e medir a velocidade de leitura (feito em 12/11/2026: 1525 KB/s).
- [x] 2.2 Decodificar o `1.mp3` e mostrar no terminal a taxa, os canais e a duração (feito em 12/11/2026: 44,1 kHz, estéreo, 179 kbps VBR, 3:20, decodificado 6,5 vezes mais rápido que o tempo real, com a leitura do cartão).
- [x] 2.3 Ligar o decodificador ao Bluetooth com um buffer, com a leitura e o envio em tarefas separadas (feito em 12/11/2026: no `diag`, envio em 100%, buffer mínimo de 61 ms e 0 engasgos; as quedas do link que restavam eram do rádio do primeiro DevKit, que estava com defeito e foi trocado).
- [x] 2.4 Comandos no terminal: tocar, pausar, próxima, anterior e volume (feito em 16/11/2026).
- [x] 2.5 Casos difíceis: arquivo em 48 kHz, arquivo corrompido e cartão removido (feito em 16/11/2026).
- [x] 2.6 Continuar a música de onde parou depois de reiniciar (feito em 16/11/2026).

**Pronto quando:** uma playlist de teste toca do começo ao fim sem engasgar. Cumprido em 16/11/2026, na placa nova (a equipe testou o roteiro inteiro e confirmou que tudo funcionou).

Arquivos de teste: MP3, 44,1 kHz, estéreo. Dá para converter no Audacity.

Código das subpartes 2.1 a 2.6 (11/11/2026): componentes `storage` (cartão) e `player` (decodificação, buffer e controles). Comandos: `sd_mount`, `sd_unmount`, `sd_info`, `sd_ls`, `sd_speed`, `tracks`, `rescan`, `play`, `pause`, `stop`, `next`, `prev`, `vol`, `status` e `mp3_info`. A leitura, a conversão de taxa, os erros e o player foram testados numa simulação no computador; o decodificador em si e o cartão só podem ser testados na placa. Roteiro no [README do firmware](../../firmware/README.md#testar-a-parte-2).

Primeiro teste na placa (12/11/2026): o cartão montou depois de formatado em FAT32 (estava em exFAT) e o `mp3_info` funcionou. No `play`, o link com o fone (Baseus Bowie MA10) congestionou: a fila de envio do A2DP cresceu e a memória acabou (`malloc failed` em `btc_media_aa_prep_sbc_2_send`). Correção: qualidade média do SBC (bitpool até 35) e buffers menores no player. No segundo teste, perto do fone tocou perfeitamente e longe travava: era sinal. Correção: potência do Bluetooth até +9 dBm e leitura do cartão sem alocar memória.

### Parte 3 · Tela, botões e botão giratório

Pode ser feita em paralelo com as Partes 1 e 2. Requisito: RH-04.

- [x] 3.1 Identificar os pinos do botão giratório (feito em 04/11/2026, pela foto). Na montagem, confirmar o clique com o multímetro. Confirmado em 20/11/2026 pelo `pins`: o clique responde, e com A no GPIO 32 e B no 33 o sentido horário dá passos positivos, 4 passos por clique do giratório.
- [x] 3.2 Botões com filtro de ruído e os eventos clique, duplo clique e segurar (feito em 21/11/2026: os quatro botões da frente deram clique e segurar no `input_test`; o duplo clique existe, mas fica desligado, porque o mapa de controles não usa).
- [x] 3.3 Botão giratório pelo contador de pulsos do ESP32 (PCNT): giro e clique (feito em 21/11/2026: no `input_test`, cada clique do giro contou 1, horário positivo).
- [x] 3.4 Tela redonda: desenhar texto e formas. Sem pino BLK, a tela só apaga na Parte 6 (feito em 21/11/2026: `lcd_demo` com acentos, corte com "…", barra, círculos e anel, depois da correção do espelhamento).
- [x] 3.5 Ligar os controles ao player da Parte 2, seguindo o mapa de controles (Parte 5) (feito em 22/11/2026: a equipe confirmou na placa a música, o cartão, a tela e os botões funcionando juntos).

**Pronto quando:** dá para controlar a música só pelos botões, com a tela mostrando a faixa. Cumprido em 22/11/2026.

Código da subparte 3.5 (21/11/2026): componente `ui`, o começo da interface da Parte 5. A tarefa `ui` lê os eventos dos botões e mostra a tela "Tocando" (estado, número da música, nome sem o ".mp3", barra de tempo e ícone de tocar ou pausar), seguindo o mapa de controles: laterais = próxima e anterior; cima = tocar/pausar; segurar o baixo = volume (anel na borda que enche no sentido horário e o número no meio; o giro muda de 5 em 5; fecha com um toque no baixo). A tela é conferida a cada 250 ms, e só o que mudou é redesenhado. Comando `ui on/off`. Testado no computador numa simulação com botões e player falsos, renderizando cada tela numa imagem.

Código da subparte 3.4 (21/11/2026): o componente `display` desenha retângulos, círculos, anéis e texto em UTF-8, com os acentos do português e corte com "…" em nomes compridos. Três fontes geradas da DejaVu Sans (16 px normal, 22 px e 34 px em negrito), com bordas suaves; o gerador fica em `firmware/tools/make_fonts.py`. Comando de teste: `lcd_demo`, que desenha um exemplo da tela "Tocando". O desenho foi conferido no computador, renderizando numa imagem o que seria enviado à tela.

Código da subparte 3.3 (21/11/2026): o giro entra no componente `input`, contado pelo PCNT (contador de pulsos do ESP32) em quadratura, 4 passos por clique, com filtro de pulsos curtos de 10 µs. A tarefa lê o contador a cada 10 ms e gera um evento "girou" com os cliques completos (positivo = horário). Testado no computador com uma simulação do PCNT: sentido, cliques rápidos sem perda e meio passo sem evento.

Código da subparte 3.2 (21/11/2026): componente `input`. A tarefa `input` lê os cinco botões (os quatro em cruz e o clique do giratório) a cada 10 ms, filtra o repique e gera os eventos clique, duplo clique e segurar numa fila, lida com `input_get_event()`. Comando de teste: `input_test`. A lógica dos eventos foi testada no computador (repique, cliques lentos e rápidos, segurar, botão apertado ao ligar).

Teste da montagem (20/11/2026): componente `hw_check`, com os comandos `hw_check` (fios no GND, no 3V3 ou encostados) e `pins` (botões e giratório ao vivo), e o começo do componente `display`, com o comando `lcd_test` (sequência de cores na tela). Roteiro no [README do firmware](../../firmware/README.md#testar-a-montagem-da-parte-3).

### Parte 4 · Envio de músicas pelo Wi-Fi

O app (por enquanto, um script no computador) envia músicas para o cartão pela rede de casa. Requisitos: RH-06, RH-07, RH-08.

- [x] 4.1 Conectar ao Wi-Fi de casa. Por enquanto, a senha vai pelo terminal; depois virá do app, por BLE (feito em 14/12/2026, no hotspot do celular, com o player liberando a memória durante o modo).
- [ ] 4.2 Aparecer na rede por mDNS (ex.: `soundwatch.local`).
- [x] 4.3 Servidor HTTP com o status: espaço livre e lista de músicas (a bateria entra na Parte 6) (feito em 14/12/2026: o app conectou e listou o cartão).
- [ ] 4.4 Receber arquivos em blocos, conferir o SHA-256, gravar e continuar envios interrompidos.
- [ ] 4.5 Remover músicas e manter a lista do cartão atualizada.
- [ ] 4.6 Fechar a porta ao terminar ou após 10 min sem uso.
- [ ] 4.7 Testar do computador com um script (curl ou Python), sem esperar o app.
- [ ] 4.8 Tocar música enquanto recebe arquivos, com Wi-Fi e Bluetooth juntos.

**Pronto quando:** o script envia 10 músicas, uma queda no meio é retomada, e todas tocam depois.

> **Para a Parte 4 (07/12/2026):** o contrato da API está no docs/10 §5, com as regras do protótipo no §5.8 (código de pareamento, formato das provas, pastas como playlists, `GET /playlists`). O [dispositivo simulado](../../tools/device-sim/README.md) implementa esse contrato e serve de referência. O script da subparte 4.7 já existe: `tools/device-sim/pish_client.py` (sessão, envio retomável, lista e remoção). O app ([`app/`](../../app/README.md)) usa o simulador até o firmware ficar pronto (RH-26).

Código de 08/12/2026 (falta testar na placa): componente `transfer`, seguindo o contrato do docs/10 §5.8, o mesmo do dispositivo simulado. Roteiro de teste no [README do firmware](../../firmware/README.md#testar-a-parte-4).

- **4.1:** o Wi-Fi salvo pelo comando `wifi_set` (NVS) só liga no modo de download e desliga ao sair.
- **4.3 a 4.5:** API local na porta 8080, com:
  - sessão por código de pareamento;
  - envio retomável em blocos, com o SHA-256 conferido no fim;
  - listas de músicas e de playlists, remoção e espaço livre.
- **Retomada:** o estado do SHA-256 fica salvo no cartão a cada bloco. Por isso, um envio interrompido continua de onde parou, mesmo depois de reiniciar a placa.
- **4.6:** o modo fecha pelo baixo na tela, pelo app ou depois de 10 min sem pedidos.
- **Tela:** "Receber músicas", último item da lista de playlists, mostra o código e o endereço.
- **Ainda fora:**
  - 4.2 (mDNS): o app usa o IP mostrado na tela;
  - 4.8 (tocar enquanto recebe): no protótipo, a música pausa durante o envio.
- **Testado no computador** (`firmware/tools/transfer_host_test/run.sh`): o código do `transfer`, menos o Wi-Fi, rodou num servidor HTTP de imitação contra o `pish_client.py`. O mesmo teste passa no simulador do app.

**Cabe no ESP32? (estimativa, a medir com `dl_status` e no fim do build)**

| Recurso | Estimativa | Situação |
|---|---|---|
| Flash (app) | 1,6 a 1,9 MB com Bluetooth, Wi-Fi e servidor HTTP | Não cabia na partição antiga de 1,5 MB. A nova tabela dá 3 MB: sobra folga |
| IRAM | Bluetooth Clássico e Wi-Fi juntos costumam estourar com as otimizações do Wi-Fi na IRAM | Otimizações desligadas no `sdkconfig.defaults`; o build confirma |
| RAM livre antes do modo | ~90 a 105 KB (167 KB medidos na Parte 1, menos o player e a interface) | Medir com `mem` |
| Wi-Fi conectado (driver, lwIP, 6 buffers fixos) | 40 a 55 KB | Só durante o modo |
| Picos do envio (até 16 buffers de rede, servidor HTTP com 4 conexões, pedaço de 8 KB, lista do cartão) | 25 a 45 KB | Só durante o envio |
| **Sobra no pior momento** | **0 a 35 KB** | **Justo.** A música pausada ajuda: a fila do Bluetooth fica vazia |

Se a memória mínima do `dl_status` ficar abaixo de ~20 KB, ou a placa reiniciar no envio, há três saídas, da mais simples para a mais trabalhosa:
1. Menos buffers de recepção do Wi-Fi no `sdkconfig.defaults`, com um pouco menos de velocidade.
2. Liberar os buffers do player (uns 35 KB) enquanto o modo de download estiver ligado.
3. Desconectar o fone durante o envio.

**Quanto demora uma playlist? (estimativa)**

O limite é a gravação no cartão. Cada bloco passa pelo SHA-256, é gravado e confirmado com `fsync`. O Wi-Fi do ESP32 passa de 1 MB/s em boas condições.

- **Base do cálculo:** o servidor do app baixa MP3 a 128 kbps, então uma música de 3,5 min tem uns 3,5 MB. Soma-se ~0,5 s por música para criar, conferir e indexar.
- **Velocidades:**
  - **pessimista:** 250 KB/s;
  - **provável:** 450 KB/s;
  - **otimista:** 800 KB/s.
- **Referência:** a leitura do cartão, medida na Parte 2, foi de 1525 KB/s; gravar costuma ser bem mais lento que ler.

| Playlist | Tamanho | 250 KB/s | 450 KB/s | 800 KB/s |
|---|---|---|---|---|
| 1 música | ~3,5 MB | 15 s | 8,5 s | 5 s |
| 10 músicas | ~35 MB | 2,5 min | 1,5 min | 50 s |
| 20 músicas | ~70 MB | 5 min | 3 min | 1,7 min |
| 50 músicas | ~175 MB | 12 min | 7 min | 4 min |
| 100 músicas | ~350 MB | 25 min | 14 min | 8 min |

Na placa:
- `dl_bench` mede o teto do lado da pulseira, sem o Wi-Fi;
- o `send` do `pish_client.py` mostra o tempo real de cada música e o total.

Limite atual: a pulseira lista até 200 músicas (`STORAGE_MAX_TRACKS`). Mais que isso cabe no cartão, mas não aparece nas listas.

### Parte 5 · Interface e integração

Requisitos: RH-11, RH-18, RH-20.

- [ ] 5.1 Máquina de estados: ligando, parado, tocando, modo de download e dormindo.
- [ ] 5.2 Interface na tela: tocando agora, playlists, volume e bateria.
- [ ] 5.2a Tela do Bluetooth: buscar e escolher o fone sem o computador (RH-20).
- [ ] 5.3 Marca da academia parceira na interface.
- [ ] 5.4 Juntar tudo e testar o uso completo, do envio das músicas até tocar no fone.

**Pronto quando:** o uso completo funciona sem o terminal, só com os botões e a tela.

Código de 22/11/2026 (5.2 e 5.2a, falta testar na placa): o componente `ui` ganhou as telas de playlists, de músicas da playlist e do Bluetooth, e o `player` passou a tocar por playlist. Cada pasta do cartão é uma playlist, em ordem alfabética, depois de "Todas as músicas" (o cartão inteiro). A playlist e a música atuais ficam salvas e voltam ao reiniciar. A bateria entra na Parte 6. Testado no computador: o player numa simulação com cartão falso, e a interface numa simulação com botões, player e Bluetooth falsos, renderizando cada tela numa imagem.

#### Mapa de controles do protótipo (RH-18)

Definido pela equipe em 21/11/2026. A tela inicial é a lista de playlists. A tela "Tocando" abre sozinha quando uma música começa, e qualquer outra tela volta sozinha para ela depois de 10 s sem mexer em nada.

| Controle | Lista de playlists | Dentro da playlist | Tela "Tocando" |
|---|---|---|---|
| Girar | Mover a seleção | Mover a seleção | — |
| Cima, toque (confirmar) | Abrir a playlist | Tocar a partir desta música, em ordem | Tocar / pausar |
| Cima, segurar 0,8 s e soltar | Tocar a playlist em ordem aleatória | Começar por esta música, o resto em ordem aleatória | — |
| Baixo, toque (voltar) | Ir para "Tocando" | Voltar às playlists | Voltar à lista de onde veio |
| Baixo, segurar | Abrir o volume | Abrir o volume | Abrir o volume |
| Direita / esquerda | Próxima / anterior | Próxima / anterior | Próxima / anterior |

- **Volume:** segurar o baixo abre a barra de volume; girar no sentido horário aumenta, e no anti-horário diminui. A barra só fecha com um toque no baixo (voltar): ela não fecha sozinha, nem pela volta automática de 10 s (mudança da equipe em 22/11/2026). Com ela aberta, as laterais continuam valendo próxima e anterior.
- **Próxima e anterior** funcionam em todas as telas e nunca recebem outra função. O "anterior" volta ao começo da música se ela já passou de 3 s.
- **Bluetooth (RH-20):** segurar o clique do giratório por 5 s, em qualquer tela, abre a tela do Bluetooth. Ela busca os fones (uns 10 s) e mostra em cima quantos achou; girar passa de um fone para outro (com o nome, o sinal e "conectado" no que estiver em uso); o clique do giratório (ou o cima) conecta; o baixo volta para a tela de antes. Depois de conectar, ela volta sozinha. O fone conectado aparece sempre primeiro, porque fone conectado não responde à busca. **Desde 14/12/2026:** também pelo item **Bluetooth** da lista de playlists (penúltimo, antes de "Receber músicas"), que funciona com o anel, sem o clique (P-12).
- **Ajustes:** último item da lista de playlists, aberto com o confirmar. Por enquanto, o item é **Receber músicas** (modo de download pelo Wi-Fi, Parte 4, decisão de 08/12/2026); quando houver outros ajustes, ele passa para dentro de "Ajustes". O fone já é trocado pela tela do Bluetooth. **Desde 14/12/2026:** os dois últimos itens da lista de playlists são **Bluetooth** e **Receber músicas**. Na tela "Tocando", girar muda o volume (a barra fecha sozinha em 2 s).
- **Segurar o cima** (ordem aleatória) age aos 0,8 s, sem precisar soltar, enquanto o liga/desliga não estiver nesse botão.
- **Volta automática para "Tocando"** só quando há música tocando ou pausada; com o player parado, as listas ficam.
- **Bateria e conexão** ficam sempre na borda da tela.
- **Sem duplo clique** no mapa: ele atrasa o clique simples em 0,3 s e é fácil errar com a mão em movimento.
- **Liga/desliga:** fica fora do protótipo. No projeto oficial (RH-19), ele vai para um botão lateral próprio.

### Parte 6 · Energia (por último)

Fica para depois da apresentação, para não arriscar as baterias. Requisitos: RH-10, RH-15.

- [ ] 6.1 Alimentar pela bateria (TP4056, TPS63020 e pino 3V3) e medir o consumo.
- [ ] 6.2 Medir a carga pelo divisor de tensão no GPIO 35 e calibrar a leitura.
- [ ] 6.3 Liga/desliga por um botão num pino RTC (GPIO 4), com sono profundo e a tela apagada pelo software (tela preta e o comando de dormir da tela; sem o transistor do GPIO 25, decisão de 09/12/2026). No projeto oficial, um botão lateral próprio (RH-19); no protótipo, fica de fora.
- [ ] 6.4 Teste de autonomia tocando música.
- [ ] 6.5 Opcional: desligamento de verdade pelo pino EN do TPS63020 ([P-07](#9-pendências)).

**Pronto quando:** passa de 3 a 4 horas tocando, e desligada gasta o mínimo.

Estimativa, a confirmar na subparte 6.1: tocando música, o ESP32 a 240 MHz com o Bluetooth transmitindo gasta uns 100 a 130 mA em 3,3 V. A potência de +9 dBm soma poucos mA, porque o rádio só transmite numa fração do tempo. Com 2 × 18650 em paralelo (uns 5000 mAh), isso daria mais de 30 horas: bem acima das 3 a 4 horas do RH-10. Por isso, o alcance tem prioridade sobre a economia no rádio.

### Depois do plano

- Canal BLE com o app: pareamento e senha do Wi-Fi (RH-05).
- Conexão com o AWS IoT Core por MQTT (RH-09).
- Atualização do firmware sem fio (OTA).

## 7. Requisitos

RH-01 a RH-11 são os requisitos da pulseira entregues no documento da Sprint 2.

| ID | Data | Requisito | Parte | Origem | Status |
|---|---|---|---|---|---|
| RH-01 | out/2026 | Tocar as músicas guardadas no cartão de memória num fone Bluetooth comum, sem o celular por perto | 2 | Documento Sprint 2 | Planejado |
| RH-02 | out/2026 | Tocar também as músicas copiadas para o cartão pelo computador, para quem usa a pulseira sem o app | 2 | Documento Sprint 2 | Planejado |
| RH-03 | out/2026 | Reconectar sozinha ao último fone usado e continuar a música de onde parou | 1 e 2 | Documento Sprint 2 | Planejado |
| RH-04 | out/2026 | Controlar a reprodução (tocar, pausar, próxima, anterior, volume e navegar pelas playlists) pelos botões da pulseira | 3 | Documento Sprint 2 | Planejado |
| RH-05 | out/2026 | Parear com o celular por Bluetooth e receber dele a senha do Wi-Fi | Depois do plano | Documento Sprint 2 | Planejado |
| RH-06 | out/2026 | Entrar no modo de download: abrir uma porta na rede Wi-Fi para receber músicas do app e fechá-la ao terminar ou após 10 min sem uso | 4 | Documento Sprint 2 | Planejado |
| RH-07 | out/2026 | Conferir cada arquivo recebido (hash) e continuar envios interrompidos de onde pararam | 4 | Documento Sprint 2 | Planejado |
| RH-08 | out/2026 | Informar ao app a bateria, o espaço livre e as músicas guardadas, e apagar as músicas que o usuário remover | 4 e 6 | Documento Sprint 2 | Planejado |
| RH-09 | out/2026 | Quando estiver no Wi-Fi, enviar à nuvem (AWS IoT Core) a bateria, o espaço livre e o histórico de músicas ouvidas e puladas | Depois do plano | Documento Sprint 2 | Planejado |
| RH-10 | out/2026 | Ter autonomia de 3 a 4 horas tocando música | 6 | Documento Sprint 2 | Planejado |
| RH-11 | out/2026 | Levar a marca da academia parceira no software | 5 | Documento Sprint 2 | Planejado |
| RH-12 | 04/11/2026 | Buscar os dispositivos Bluetooth, listar no terminal os que podem ser conectados e deixar o usuário escolher o fone | 1 | Equipe | Planejado |
| RH-13 | 04/11/2026 | Tocar músicas em MP3; o primeiro teste usa o arquivo `1.mp3` do cartão | 2 | Equipe | Planejado |
| RH-14 | 04/11/2026 | Cada parte do firmware é um componente com funções reutilizáveis, testado sozinho antes da integração | Todas | Equipe | Planejado |
| RH-15 | out/2026 | Ligar e desligar por um botão de silicone, sem chave deslizante, usando o sono profundo | 6 | Equipe | Planejado |
| RH-16 | 04/11/2026 | A apresentação do hardware funciona pelo cabo USB, sem baterias | Marco | Equipe | Planejado |
| RH-17 | 20/11/2026 | Quatro botões em cruz (direita, esquerda, cima e baixo), com o botão giratório no meio. A função do botão de baixo ainda vai ser definida | 3 | Equipe | Planejado |
| RH-18 | 21/11/2026 | Mapa de controles do protótipo: girar navega; cima confirma (segurar e soltar = ordem aleatória; na tela "Tocando", tocar/pausar); baixo volta (segurar = volume); laterais sempre próxima e anterior. Tela "Tocando" que abre ao começar uma música e para onde a interface volta depois de 10 s sem uso. A barra de volume só fecha com o voltar, e o clique do giratório (segurar 5 s) abre o Bluetooth (alterado em 22/11/2026). Cada pasta do cartão é uma playlist. Detalhes no "Mapa de controles", na Parte 5 | 3 e 5 | Equipe | Planejado |
| RH-19 | 21/11/2026 | Projeto oficial: botões laterais próprios para ligar/desligar e para o volume, tirando essas funções dos quatro botões da frente. O de liga/desliga vai num pino RTC (como o GPIO 4), o único tipo que acorda o ESP32 do sono profundo. No protótipo não há liga/desliga pelo botão | Depois do plano | Equipe | Planejado |
| RH-20 | 22/11/2026 | Tela do Bluetooth sem o computador: segurar o clique do giratório 5 s abre a tela; em cima, quantos fones foram encontrados; girar mostra o nome de cada um; o clique do giratório conecta; o voltar retorna à tela de antes | 5 | Equipe | Planejado |
| RH-21 | 06/12/2026 | Caixa do protótipo impressa em 3D, modelada em OpenSCAD e exportada em STL: imprime em FDM comum (PLA), sem suportes difíceis e com folgas de encaixe; acomoda o ESP32 DevKit, a tela redonda, o breakout microSD e os 4 botões em cruz com o EC11 no meio; tem abertura para o USB-C e acesso ao cartão; a antena do ESP32 não fica coberta por metal. Medidas das peças como variáveis no topo do arquivo, a confirmar com paquímetro. A bateria entra só na Parte 6. Controles alterados pelo RH-22 em 07/12/2026 | Caixa 3D | Equipe | Em andamento |
| RH-22 | 07/12/2026 | Controles da caixa 3D: um anel em volta da tela gira o encoder EC11 por engrenagem (o EC11 fica fora do centro, porque os fios da tela travariam um eixo no meio). Apertar o anel em cima, embaixo, à esquerda ou à direita aperta um dos 4 push buttons, com as funções do RH-18. Não há botão no centro: o clique do EC11 não é usado | Caixa 3D | Equipe | Em andamento |
| RH-23 | 07/12/2026 | A caixa 3D reserva espaço para a bateria da Parte 6: suporte de 2 × 18650, TP4056 (com o USB-C de carga numa parede) e TPS63020. Até a Parte 6, nada disso fica ligado | Caixa 3D e 6 | Equipe | Em andamento |
| RH-24 | 07/12/2026 | Protótipo com 3 botões na lateral da caixa 3D: liga/desliga (GPIO 4) e volume + e − (GPIO 34 e 36, com resistores de 10 kΩ). Traz para o protótipo os botões laterais do projeto oficial (RH-19). O botão de baixo do anel passa a ser só voltar quando o firmware mudar | Caixa 3D e 5 | Equipe | Em andamento |
| RH-25 | 07/12/2026 | Placa de circuito feita pela equipe (placa de cobre e percloreto de ferro) para a placa principal, com os módulos encaixados em barra de pinos fêmea e a tela, os botões, o EC11 e a bateria ligados por cabos com conector. Esquema em KiCad em `docs/hardware/pcb/` | Placa | Equipe | Em andamento |
| RH-26 | 07/12/2026 | Gerenciar as músicas da pulseira pelo app: ver o que está no cartão, enviar e remover músicas e playlists pela API local do modo de download (docs/10 §5, com as regras do protótipo no §5.8). Cada playlist é uma pasta do cartão com arquivos `.mp3`, e o app escolhe a pasta de cada envio. Até o pareamento por BLE, a sessão usa o código de pareamento de 6 dígitos mostrado na tela | 4 | Equipe (pedido do app) | Planejado |

## 8. Decisões

| Data | Decisão | Motivo |
|---|---|---|
| out/2026 | ESP32 clássico (DevKit com ESP32-WROOM-32) | Só o ESP32 clássico tem o Bluetooth Clássico (A2DP) que toca em fones comuns |
| 20/11/2026 | Tela iniciada com a sequência de registros do driver `esp_lcd_gc9a01` da Espressif (versão 2.0.4, Apache 2.0), copiada para o componente `display`, e SPI a 20 MHz | A sequência do fabricante é obrigatória para o GC9A01 acender. Copiar a tabela evita baixar um componente da internet a cada compilação. 20 MHz dá folga para os fios da protoboard; dá para subir na placa final |
| 21/11/2026 | Botões lidos a cada 10 ms (tick do FreeRTOS), com filtro de repique de 20 ms; duplo clique se o segundo aperto vier em até 300 ms; segurar a partir de 800 ms | Ler de tempos em tempos já filtra o repique e não precisa de interrupção; 10 ms é rápido para um dedo. O duplo clique conta no segundo aperto, para responder rápido. Com o duplo clique ligado, o clique simples só sai 300 ms depois de soltar; ele pode ser desligado por botão (`input_set_double_click`) onde a resposta precisa ser imediata, como próxima e anterior |
| 21/11/2026 | Orientação da tela: o painel desenha espelhado na horizontal, então o firmware liga o espelho do controlador (registro MADCTL). Padrão: imagem certa com os pinos do módulo para cima; o comando `lcd_girar` gira 180° (pinos para baixo) e fica salvo na NVS | Visto no `lcd_demo` em 21/11/2026: as letras saíram ao contrário. A posição final depende de como a tela vai ficar na pulseira, por isso o giro fica configurável |
| 22/11/2026 | Playlists = pastas do cartão, em ordem alfabética, depois de "Todas as músicas" (o cartão inteiro); músicas soltas na raiz ficam só em "Todas as músicas". A playlist e a música atuais ficam salvas na NVS | Decisão da equipe: dá para montar playlists só copiando pastas, até o app existir. O player toca uma fila (a playlist em ordem, ou embaralhada com a música escolhida em primeiro) |
| 22/11/2026 | A busca do Bluetooth mostra só aparelhos de áudio, dura uns 10 s e roda numa tarefa à parte; o fone conectado entra sempre em primeiro | Celulares e computadores não servem de fone. Fone conectado não responde à busca, então seria sumido da lista. A busca pode fazer a música engasgar enquanto dura |
| 22/11/2026 | A montagem do cartão tenta 3 vezes, com 200 ms entre as tentativas, quando o cartão não responde | Depois de um reinício sem tirar o USB, o cartão pode estar no meio de um comando e não responder à primeira tentativa. Se ele responder e não estiver em FAT32, não adianta repetir |
| 21/11/2026 | Interface no componente `ui`: confere o player a cada 250 ms e redesenha só o que mudou; volume de 5 em 5 por clique do giro | Redesenhar a tela inteira manda 175 KB pelo SPI e pisca; só o que mudou dá uns 2 KB por segundo. Com 5 por clique, 20 cliques vão de 0 a 100 |
| 21/11/2026 | Os comandos de teste da tela (`lcd_test`, `lcd_demo`, `lcd_girar`) ficam na tela até alguém apertar um botão; o `input_test` lê os botões sozinho, sem a interface | Para os testes continuarem funcionando com a interface ligada |
| 21/11/2026 | A tela é desenhada direto, sem guardar a imagem inteira: cada texto ou forma é montado num buffer pequeno (até uns 20 KB) e enviado | A imagem inteira ocupa 115 KB, e com o Bluetooth sobram cerca de 95 KB. O texto pinta o próprio fundo, então troca sem piscar |
| 21/11/2026 | Fontes da DejaVu Sans em 16, 22 e 34 px, com 16 tons nas bordas, gravadas na flash (cerca de 96 KB) | Licença livre (Bitstream Vera, com as mudanças da DejaVu em domínio público), tem todos os acentos do português e fica legível na tela pequena. Sem biblioteca gráfica grande (como a LVGL), que pediria memória que o Bluetooth usa |
| 21/11/2026 | Giro do giratório pelo PCNT, em quadratura (4 passos por clique), lido a cada 10 ms; um evento por leitura com os cliques completos | O PCNT conta em hardware, então nenhum passo se perde girando rápido, e a tarefa não precisa de interrupção. Juntar os cliques de 10 ms num evento só evita encher a fila |
| 21/11/2026 | Duplo clique desligado por padrão em todos os botões | O mapa de controles (RH-18) não usa duplo clique; desligado, o clique sai assim que o botão é solto |
| 21/11/2026 | Um botão que já está apertado quando a placa liga só conta depois de ser solto | Evita um evento falso se o botão estiver preso ou for apertado durante o boot |
| 21/11/2026 | Protótipo sem liga/desliga pelo botão; no projeto oficial, ele vai para um botão lateral num pino RTC (o GPIO 4 fica reservado, já que o clique do giratório não entra no mapa de controles) | Decisão da equipe (RH-19). Só os pinos RTC acordam o ESP32 do sono profundo, e nenhum dos quatro botões da frente (21, 22, 16 e 17) é RTC. Desenho aprovado para quando entrar: segurar 3 s; e, se ficar no mesmo botão de outra função de segurar, essa outra só age ao soltar, para as duas não brigarem |
| out/2026 | Sistema todo em 3,3 V | O ESP32, a tela e o cartão trabalham em 3,3 V, então basta um regulador |
| 20/11/2026 | Botões em cruz: direita = próxima (GPIO 21), esquerda = anterior (22), cima = playlist (16) e baixo = a definir (17). A vibração (opcional) passa do 17 para o 12 | Primeiro o botão de baixo foi para o GPIO 34, mas ele não tem resistor interno e a montagem ficou sem o resistor externo. O 17 tem pull-up interno. O 12 é lido ao ligar e não pode estar em 3,3 V nessa hora; a base de um transistor NPN só o puxa para o GND, então ele serve para a vibração |
| out/2026 | Regulador TPS63020 de 3,3 V (buck-boost) | Funciona em toda a faixa da bateria de lítio (3,0 a 4,2 V). O AMS1117 e os step-down comuns (LM2596, MP1584, Mini-360) não funcionam a partir de 3,7 V |
| out/2026 | Duas 18650 em paralelo | Dobra a capacidade, e o TP4056 carrega uma célula só (1S) |
| out/2026 | Cartão microSD por SPI, com módulo de 3,3 V (Adafruit 4682) | Sem regulador nem conversor de nível, não trava o MISO. SPI basta para MP3. O SDIO de 4 bits fica de fora porque usa o GPIO 12 |
| out/2026 | Liga/desliga pelo botão, com sono profundo | Os botões de silicone são mais confortáveis que uma chave. O desligamento de verdade pelo pino EN do TPS63020 fica para a versão final |
| 04/11/2026 | ESP-IDF como framework | Escolha da equipe |
| 04/11/2026 | ESP-IDF v6.1.0 para toda a equipe | É a versão instalada na extensão do VS Code. O código foi conferido contra os arquivos dessa versão |
| 04/11/2026 | Repositório numa pasta sem acento nem espaço (ex.: `C:\dev\PISH`) | O ESP-IDF no Windows não aceita esses caracteres no caminho: com `C:\Repositórios\...`, a compilação falhou na configuração |
| 04/11/2026 | Componente do console com o nome `dev_console` | O ESP-IDF já tem um componente chamado `console` |
| 04/11/2026 | ~~Desligar a tela cortando o VCC por um transistor (GPIO 25)~~ Trocado em 09/12/2026 pela tela apagada pelo software | A tela não tem pino BLK, e a luz de fundo fica acesa enquanto houver VCC. Um pino do ESP32 não aguenta a corrente da tela sozinho |
| 04/11/2026 | Música em MP3 | É o formato do Jamendo e o mais simples de decodificar |
| 04/11/2026 | Energia por último; apresentação pelo cabo USB | Não arriscar as baterias na apresentação |
| 04/11/2026 | A pulseira é quem inicia as conexões Bluetooth: fica invisível para outros aparelhos e não aceita conexões de fora | Evita conexões não pedidas e deixa o estado da conexão previsível. A reconexão ao fone salvo é feita pela própria pulseira, a cada 10 s |
| 04/11/2026 | Pareamento sem confirmação (SSP "Just Works") e senha 0000 no pareamento antigo | Os fones não têm tela nem teclado para confirmar uma senha |
| 04/11/2026 | Só o último fone conectado fica salvo na NVS. O `bt_disconnect` pausa a reconexão até o próximo `bt_connect` ou até reiniciar | Basta um fone por pulseira, e a pausa permite testar sem a reconexão atrapalhar |
| 04/11/2026 | Codificação SBC feita pela própria pilha Bluedroid (codec interno), com a fonte de áudio em PCM | É o caminho mais simples, e o MP3 da Parte 2 já sai do decodificador em PCM. A Espressif avisa que o codec interno vai sair numa versão futura do ESP-IDF ([P-08](#9-pendências)) |
| 11/11/2026 | Decodificador minimp3, no lugar do `esp_audio_codec` | É de domínio público (CC0) e vem como código-fonte, de um arquivo só, guardado no repositório. O `esp_audio_codec` tem licença própria da Espressif e vem como biblioteca fechada. Só MP3 (camada 3): MP1 e MP2 ficam de fora |
| 11/11/2026 | Conversão de taxa no próprio player (interpolação linear), com conta exata | O A2DP da pulseira só envia 44,1 kHz. A conta em inteiros não acumula erro, então a música não desafina com o tempo |
| 11/11/2026 | CPU a 240 MHz e decodificação no núcleo 1 | O padrão do ESP-IDF é 160 MHz. Decodificar o MP3 e codificar o SBC ao mesmo tempo pede folga, e o Bluetooth fica sozinho no núcleo 0 |
| 11/11/2026 | ~~Buffer de áudio de 32 KB (cerca de 186 ms) entre o decodificador e o Bluetooth~~ Substituída em 12/11/2026 | Cobre as pausas de leitura do cartão sem engasgar. Na Parte 4, com o Wi-Fi, pode precisar diminuir |
| 11/11/2026 | Volume por software, em curva quadrática, de 0 a 100 (padrão 70) | Funciona com qualquer fone. O volume do próprio fone (AVRCP) é a subparte opcional 1.5 |
| 11/11/2026 | Posição salva na NVS a cada 10 s, ao pausar e ao trocar de música. O `stop` volta a música ao começo | Continuar de onde parou depois de reiniciar (RH-03), sem gastar a flash |
| 11/11/2026 | Lista de até 200 músicas, em até 3 níveis de pastas, em ordem natural | Cabe na memória sem PSRAM. A lista completa do cartão fica para a Parte 4, com o índice do app |
| 11/11/2026 | O cartão nunca é formatado pelo firmware, e a leitura confere se o cartão ainda está lá | Não apagar o cartão de ninguém por engano, e perceber a retirada do cartão durante a música (subparte 2.5) |
| 12/11/2026 | SBC em qualidade média: estéreo conjunto, bitpool até 35 (~229 kbps), proposto ao fone na conexão | Na qualidade máxima (bitpool 53, ~328 kbps), o link com o fone congestionou e a fila de envio do A2DP esgotou a memória. O exemplo da Espressif também reduz o bitpool |
| 12/11/2026 | Buffer de áudio de 16 KB (~93 ms) e leitura do arquivo em blocos de 8 KB | Libera 24 KB para a fila do Bluetooth. O decodificador repõe o buffer 6,5 vezes mais rápido que o tempo real, e o cartão lê a 1,5 MB/s |
| 12/11/2026 | Potência do Bluetooth fixa em +9 dBm, o máximo do ESP32 (o padrão do ESP-IDF é de 0 a +3 dBm) | No teste, longe do fone o áudio travava e perto funcionava: era sinal. +6 dB dobram o alcance em campo aberto. O gasto a mais é de poucos mA, pequeno perto da bateria (ver Parte 6) |
| 12/11/2026 | Link com o fone limitado a 2 Mbps (sem os pacotes de 3 Mbps); o comando `bt_link` troca para 1 Mbps ou volta ao automático | A modulação de 3 Mbps precisa de sinal mais forte. O áudio (~229 kbps) cabe com folga em 2 Mbps e também em 1 Mbps, que alcança mais longe |
| 12/11/2026 | Reserva de 32 KB de memória que a fila do Bluetooth não pode tomar: abaixo dela, o firmware para de entregar áudio ao ESP-IDF até a fila esvaziar. Se a memória ficar baixa por 3 s, o envio é suspenso e retomado | Bug achado no teste: com o sinal fraco, a fila tomava toda a memória e a pilha Bluetooth travava, sem voltar nem com o fone perto. Sem memória para receber um pacote, o ESP-IDF chega a reiniciar a placa (`assert`). A suspensão esvazia a fila |
| 12/11/2026 | Avisos do ESP-IDF com a etiqueta `BT_APPL` desligados (ficam só os erros) | Enquanto a reserva segura o envio, o ESP-IDF avisa "UNDERFLOW" a cada 10 ms |
| 12/11/2026 | Modo rádio no player, ligado por padrão (comando `radio on/off`): se o Bluetooth fica 300 ms sem ler o áudio, a música passa a seguir o relógio e o trecho que o fone não recebeu é descartado. Com o sinal bom, nada é descartado e o buffer fica cheio | Pedido da equipe: a música não pode parar quando o sinal cai. O modo só vale depois que o Bluetooth lê o primeiro áudio, para o começo da música nunca ser perdido. Substitui a primeira versão (decodificador no máximo 30 ms à frente do relógio), que deixava o buffer de 93 ms quase vazio (0 a 17 ms na simulação): qualquer atraso do cartão ou da decodificação virava uma mini travada, mesmo com o fone perto |
| 12/11/2026 | O firmware nunca entrega áudio à pilha Bluetooth mais rápido que o tempo real (com até 100 ms de folga) | Depois de qualquer pausa, o ESP-IDF pede o áudio atrasado em dobro (até 21 quadros a cada 30 ms, contra 10 do tempo real). A rajada congestiona o link de novo e, no modo rádio, saía metade música e metade silêncio |
| 12/11/2026 | Comandos `diag` (mede cada etapa do caminho do áudio, segundo a segundo) e `bt_power` (potência `max`, `auto` ou `baixa`); o `bt_status` mostra os pacotes que o link aceitou | Para achar onde o áudio trava sem adivinhar: no player (buffer), na pilha Bluetooth (intervalo entre pedidos) ou no rádio (fila de envio). A fila é estimada pela memória: cada pacote parado ocupa 4112 bytes |
| 12/11/2026 | `bt_link 3m` (só pacotes de 3 Mbps) para teste | Hipótese da equipe: com mais folga no ar para reenviar pacotes, a música picota menos de perto. Em troca, alcança menos. No teste, o `3m` não funcionou com o Baseus Bowie MA10: o `bt_status` mostrou que ele só aceita pacotes de até 2 Mbps (até 2-DH5), então com esse fone `auto` e `2m` dão no mesmo. O padrão continua `2m` |
| 12/11/2026 | Leitura do cartão direto no buffer do player, com o endereço alinhado como a posição no arquivo | Sem alinhamento, o driver do cartão aloca memória a cada leitura. Com o sinal fraco, a fila do Bluetooth esgota a memória e a leitura podia falhar e pular a música |
| 06/12/2026 | ~~Caixa 3D começa como caixa de demonstração com as peças atuais (`docs/hardware/caixa-3d/`), com a tela e a cruz de botões na tampa, o ESP32 embaixo da cruz (antena na ponta livre de metal) e o microSD embaixo da tela; USB-C e cartão na mesma parede. A escolha final entre caixa de demonstração e pulseira com peças menores fica com a equipe ([P-10](#9-pendências))~~ Leiaute substituído em 07/12/2026 | É o que existe hoje e não precisa comprar nada. Com o ESP32 embaixo da cruz, a caixa fica mais baixa (a placa dos botões é mais fina que a tela com os pinos). Tela, botões e EC11 presos na tampa: a base fica só com as placas e os fios |
| 07/12/2026 | Caixa 3D com anel giratório (RH-22): o anel tem 54 dentes e gira um pinhão de 20 no eixo do EC11, que fica embaixo da tela (relação 2,7: 54 cliques por volta com um EC11 de 20 posições). O anel fica solto na vertical, apoiado em 4 pinos impressos que apertam os push buttons; uma moldura por cima esconde a engrenagem e segura o anel. Os botões e o EC11 ficam num suporte impresso preso embaixo da tampa, e o ESP32 fica embaixo do EC11, com a antena longe da placa da tela. Medidas típicas, a confirmar (P-11) | Com engrenagem, o EC11 sai do centro e o giro do anel não depende de nada no meio, onde ficam a tela e os fios dela. Os botões ficam fora da placa da tela e da parte dos pinos dela, então o tamanho do anel sai dessas medidas. Um suporte impresso substitui a placa perfurada, que precisaria de um furo grande no meio para os fios da tela |
| 07/12/2026 | Bateria na caixa 3D (RH-23): suporte de 2 × 18650 deitado no comprimento, numa faixa depois do ESP32, com o microSD, o TPS63020 e o TP4056 numa faixa entre os dois. USB-C de carga (TP4056) na parede da direita e o do ESP32 na da esquerda. Tela e anel encostados no lado do USB do ESP32. A caixa passa de 77 × 102 × 43 mm para 85 × 117 × 48 mm (medidas típicas); a variável `bateria` tira o espaço | Deitado no comprimento, o suporte (77 × 41 mm) só aumenta a largura em uns 15 mm; de pé na largura, a caixa ficaria 25 mm mais comprida. A faixa do meio deixa as pilhas a uns 30 mm da antena do ESP32. A tela foi para o lado do USB para o EC11 não chegar perto da antena |
| 07/12/2026 | ~~Botões laterais (RH-24) na parede da direita, presos numa plaquinha perfurada que fica pendurada em trilhos embaixo da tampa; as teclas impressas atravessam a parede. Volume − e + ao lado da tela e liga/desliga mais acima~~ Botões passaram para a parede de cima em 07/12/2026 | Na tampa, os trilhos imprimem sem suporte (a tampa sai de cabeça para baixo); na base, ficariam pendurados na parede, em cima do suporte das pilhas. As teclas ficam abaixo da aba da tampa |
| 07/12/2026 | Estética da caixa 3D: tela e anel no centro da tampa. Os botões laterais passam para a parede de cima (12 horas), com o volume à esquerda e o liga/desliga à direita, e o EC11 fica embaixo e à esquerda da tela (240°). A caixa passa a 90 × 124 × 53 mm e a placa principal a 84,5 × 59,5 mm | Pedido da equipe. Com o anel no centro, não sobra espaço entre o anel e a parede da direita para os botões sem alongar a caixa uns 10 mm. Com o EC11 a 240°, ele cabe embaixo da tela sem aumentar a caixa e fica longe da antena do ESP32. A relação da engrenagem não muda |
| 08/12/2026 | ~~Placa principal em face única para fazer em casa: cobre só embaixo, trilhas de 1,0 mm, folga de 0,5 mm, ilhas de 1,9 mm, malha de GND e área sem cobre embaixo da antena do ESP32.~~ Passou para as duas faces no mesmo dia (decisão abaixo). O TP4056 e o TPS63020 ficam colados na placa e ligam por fios curtos a ilhas próprias. Gerada por `docs/hardware/pcb/gerar_placa.py`, que confere as redes com o esquema | Medidas boas para transferência de toner e percloreto. A malha de GND reduz o cobre a corroer. A ordem dos pinos do TP4056 e do TPS63020 não foi conferida; com fios, qualquer ordem serve. A vibração (opcional) ficou fora para simplificar o roteamento em face única |
| 08/12/2026 | Placa principal nas duas faces da placa de cobre (a da equipe é cobreada dos dois lados), com as trilhas desenhadas por script (`pcb/rotear.py`) e as folhas para imprimir em tamanho real em `pcb/impressao/` (`pcb/imprimir.py`). Embaixo vão as ilhas e quase todas as trilhas; em cima, só trilhas entre passagens (furo com um fio soldado dos dois lados), nunca em ilha de peça. Trilhas de 0,8 mm, folga de 0,5 mm, ilhas e passagens de 1,9 mm com furo de 1,0 mm, sem malha de GND. Conectores na ordem dos GPIOs: J1 (tela) logo acima da fileira EN do ESP32, com cada fio em cima do seu pino; J2 (anel), J3 (laterais), J4, R1, R2, R6 e R7 depois da antena; Q1, R3, R4, JP1, C1, U4 e JP2 no meio. O TPS63020 fica colado embaixo do microSD (13 mm acima). A placa desce até 1 mm da parede entre os pilares dos cantos, e o furo de cima à esquerda sai (o TPS63020 fica em cima dele) | Em face única, as trilhas não cabiam: os sinais do microSD, da tela e dos botões se cruzam entre as fileiras do ESP32. Com as duas faces, a placa fecha com 31 passagens, todas as ligações feitas e as folgas conferidas pelo script. Trilha de 0,8 mm ainda é fácil de passar com toner e abre espaço nos corredores. Os números dos pinos dos conectores seguem o esquema; só a ordem na placa mudou, para as trilhas saírem retas. Nenhum GPIO mudou |
| 09/12/2026 | Sem o transistor da tela (Q1, R3 e R4 não são montados): a tela fica sempre ligada no 3V3 pelo JP1 fechado. O botão lateral de liga/desliga (GPIO 4) apaga a tela pelo software (tela preta e o comando de dormir da tela) e põe o ESP32 em sono profundo. A placa continua com as ilhas e as trilhas dessas peças, vazias | Decisão da equipe: menos peças para montar. A tela não tem pino BLK, então a luz de fundo continua acesa (fraca) e gastando bateria com a pulseira desligada; se a autonomia desligada ficar curta, basta soldar Q1, R3 e R4 e abrir o JP1, sem refazer a placa |
| 12/12/2026 | Cartão SD: MISO (DO) passa do GPIO 19 para o 5, e o CS do 5 para o 19 | Na placa principal montada, as trilhas do DO e do CS do microSD ficaram trocadas. Trocar no firmware é mais seguro que refazer as trilhas, e funciona igual: os dois pinos passam pela matriz de GPIO do ESP32, que dá conta da velocidade do cartão (até 20 MHz). O GPIO 5 é pino de configuração no boot, mas só da velocidade do modo SDIO escravo, que não é usado. Esquema e placa refeitos com a troca |
| 07/12/2026 | Primeira impressão da caixa com folgas generosas: 0,35 mm entre os dentes e 0,2 mm a mais entre os centros das engrenagens, furos dos pinos e do anel 0,8 mm maiores, guias do ESP32 e do microSD 1 mm mais largas, e a rosca do EC11 0,5 mm abaixo da face da tampa. Vão junto peças de ajuste baratas: pinos e teclas laterais 0,4 mm mais curtos e mais longos, e um pinhão com mais folga | As medidas das peças ainda não foram tiradas (P-11). As folgas e as peças de ajuste aumentam a chance de a primeira impressão funcionar sem reimprimir as peças grandes |
| 07/12/2026 | Esquema da placa principal no KiCad 7 gerado por script (`docs/hardware/pcb/gerar_esquema.py`), com símbolos próprios e ligações por rótulos. Jumper JP1 liga a tela direto no 3V3 (Partes 0 a 5); JP2, aberto até a Parte 6, liga a bateria ao 3V3 | O script segue a tabela de pinos e dá para refazer o esquema quando ela mudar. Os jumpers mantêm a regra de só o USB alimentar a placa até a Parte 6 |
| 07/12/2026 | Caixa 3D e esquema com as medidas de 07/12/2026 (ESP32 DevKit V1 de 30 pinos com micro-USB, tela com a parte dos pinos de 8 × 24 mm, push buttons de 8 × 8 × 6 mm, EC11 com eixo serrilhado, TP4056 de 39 × 20 mm, microSD push-push com os pinos para baixo). Folgas para erro de ±1 mm, peças de ajuste de ±0,5 e ±1,0 mm, e placa principal de 89 × 59,5 mm no fundo, presa em 4 pinos com parafuso M2, com o ESP32 e o microSD em barra de pinos fêmea | Medidas da equipe, com erro de ±1 mm. A placa principal pode ser a de cobre ou uma perfurada do mesmo tamanho, nos mesmos pinos. Os conectores ficam entre a antena e a parede da direita, com uma área sem cobre embaixo da antena |
| 07/12/2026 | Código de pareamento de 6 dígitos na tela, no modo de download, até existir o pareamento por BLE: a chave da sessão é SHA-256(`"soundwatch-pairing:" + código`), e as provas do desafio-resposta vão em hexadecimal (docs/10 §5.8) | O app precisa abrir a sessão da API local antes de o BLE (RH-05) existir. A tela já está pronta, então mostrar o código não pede hardware novo. É fraco de propósito e só vale no protótipo |
| 07/12/2026 | No envio pelo Wi-Fi, a música vai para a pasta da playlist escolhida no app (`metadata.playlist`), com o nome `<artista> - <título>.mp3` (regras do FAT32 no docs/10 §5.8). A mesma música em duas playlists são dois arquivos. O índice e os envios parciais ficam em `.soundwatch/`, e o player ignora pastas que começam com ponto | Mantém a decisão de 22/11/2026 (playlist = pasta), que deixa o cartão legível no computador. Pastas com ponto ficam fora da lista de playlists da pulseira |
| 08/12/2026 | No protótipo, a música pausa enquanto o modo de download está ligado, e o Wi-Fi só liga nesse modo (desliga ao sair e devolve a memória) | Wi-Fi e Bluetooth tocando juntos disputam o rádio e a memória: o Wi-Fi conectado usa uns 40 a 55 KB, e a fila do A2DP pode passar de 100 KB com o sinal ruim. Com a música pausada, a fila fica vazia. Tocar enquanto recebe continua na subparte 4.8 |
| 08/12/2026 | Tabela de partições própria (`firmware/partitions.csv`) com app de 3 MB, NVS e phy_init nos mesmos lugares da tabela "app grande" | Bluetooth Clássico, Wi-Fi e servidor HTTP juntos passam de 1,5 MB (estimativa de 1,6 a 1,9 MB). Na flash de 4 MB, 3 MB para o app ainda deixam espaço. Com a NVS no mesmo lugar, o fone, o volume e a posição salvos continuam valendo |
| 08/12/2026 | SHA-256 e leitura de JSON próprios no componente `transfer`, em C puro | O estado do SHA-256 é salvo no cartão a cada bloco: o envio continua depois de reiniciar a placa sem reler o arquivo. O ESP-IDF 6 tirou o cJSON do pacote padrão, e os corpos da API são pequenos. Em C puro, a lógica roda nos testes do computador |
| 08/12/2026 | "Receber músicas" como último item da lista de playlists, no lugar do "Ajustes" por enquanto: liga o modo de download e mostra o código e o endereço; o baixo sai. Na tela, só o baixo age; as laterais, o volume e o Bluetooth ficam parados | É o único ajuste que existe hoje; quando houver outros, ele passa para dentro de "Ajustes". Com a música pausada, próxima e anterior voltariam a tocar no meio do envio |
| 08/12/2026 | Se a conexão cai no meio de um bloco, a pulseira grava o que chegou e salva o novo offset (o simulador descarta o bloco inteiro) | O app sempre pergunta o offset (`HEAD`) depois de uma queda, então os dois jeitos seguem o contrato. Na pulseira, não se perde o que já chegou pelo Wi-Fi |
| 14/12/2026 | No modo de download, o player dorme: para a música guardando a posição, libera a tarefa (pilha de 24 KB), o buffer de áudio (16 KB) e o de leitura (8 KB), e volta ao sair do modo (`player_sleep` e `player_wake`). O play continua de onde parou | Primeiro teste da Parte 4 na placa: com o Bluetooth ligado, sobravam 50 KB antes do Wi-Fi e 7 KB depois (maior bloco de 5 KB), e o servidor HTTP não abriu (`ESP_ERR_NO_MEM`). É a saída 2 prevista na Parte 4. Se ainda faltar memória, vêm a 1 (menos buffers do Wi-Fi) e a 3 (desconectar o fone) |
| 14/12/2026 | Botões laterais de volume (RH-24) no firmware: o + (GPIO 34) e o − (GPIO 36) mudam o volume de 5 em 5 em qualquer tela (menos na de receber músicas) e mostram a barra de volume, que fecha sozinha 2 s depois. Se o pino mudar sozinho (sem o resistor de 10 kΩ), o botão é desligado até reiniciar, com aviso no log. O `pins`, o `input_test` e o `hw_check` incluem os dois | Pedido da equipe. A barra fecha sozinha porque o botão lateral é um atalho; a barra aberta pelo baixo continua fechando só pelo voltar (RH-18). Sem o resistor, o pino solto geraria volume aleatório |
| 14/12/2026 | Item **Bluetooth** na lista de playlists (penúltimo, antes de "Receber músicas"), que abre a tela do Bluetooth; e, na tela "Tocando", o giro muda o volume, com a barra que fecha sozinha em 2 s. Muda o RH-18, em que o giro não fazia nada nessa tela | Pedido da equipe para a apresentação. Com o anel giratório (RH-22), o clique do EC11 não existe, e o Bluetooth só abria pelo terminal (P-12). O volume no giro é o gesto mais natural com a música tocando |

## 9. Pendências

| ID | Pendência | Bloqueia |
|---|---|---|
| P-01 | ~~Confirmar que o DevKit tem o módulo ESP32-WROOM-32~~ Resolvida em 04/11/2026: é o ESP32-WROOM-32 | — |
| P-02 | ~~Identificar os pinos do botão giratório~~ Resolvida em 04/11/2026: EC11 com clique, ver a [tabela de pinos](#42-pinos) | — |
| P-03 | ~~Confirmar o controlador da tela e o pino BLK~~ Resolvida em 04/11/2026: controlador GC9A01, sem pino BLK | — |
| P-04 | ~~Definir e fixar a versão do ESP-IDF~~ Resolvida em 04/11/2026: v6.1.0, a instalada na extensão do VS Code | — |
| P-05 | ~~Revisar a licença do `esp_audio_codec` ou escolher outro decodificador~~ Resolvida em 11/11/2026: minimp3, de domínio público (CC0) | — |
| P-06 | Definir o que será mostrado na apresentação do hardware | Marco |
| P-07 | ~~Ver se o módulo TPS63020 tem o pino EN~~ Resolvida em 07/12/2026: tem EN (e PS, modo economia). A saída é escolhida por jumper de solda (5V, 4V2, 3V3) e precisa estar em 3V3 | — |
| P-09 | (O alcance curto de 12/11/2026 era defeito do rádio do primeiro DevKit; com outro DevKit, a música toca pela casa toda.) Medir o alcance com a placa no pulso e o fone na cabeça, com o `bt_signal`. Se não bastar, avaliar um módulo com conector de antena externa (ESP32-WROOM-32U ou 32UE) e uma antena de 2,4 GHz: ela melhora os dois sentidos do link, o que a potência de transmissão não faz | Placa final |
| P-08 | Antes de trocar a versão do ESP-IDF, ver se o codec SBC interno do A2DP continua lá. Se tiver saído, passar para o codec externo (`CONFIG_BT_A2DP_USE_EXTERNAL_CODEC`, ver o exemplo `a2dp_source_aac` do v6.1) | Troca de versão do ESP-IDF |
| P-10 | Decidir o que o protótipo 3D vai ser: caixa de demonstração com as peças atuais ou pulseira de verdade com peças menores (ESP32 compacto, ainda o ESP32 clássico por causa do Bluetooth Clássico, e LiPo achatada). Trocar peças entra nos requisitos e nas decisões | Caixa 3D da Parte 6 |
| P-11 | ~~Medir as peças reais e ajustar o modelo~~ Resolvida em 07/12/2026: todas as peças medidas, menos o plugue do cabo USB (se não passar, o furo é aberto com a micro-retífica) e a espessura do vidro da tela (a folga cobre) | — |
| P-12 | ~~Definir outro gesto para abrir a tela do Bluetooth: com o anel giratório (RH-22), o clique do EC11 não é usado, e hoje a tela abre segurando esse clique por 5 s (RH-20). Mudar o gesto é decisão da equipe e muda o firmware (componentes `input` e `ui`)~~ Resolvida em 14/12/2026: item **Bluetooth** na lista de playlists | — |
| P-13 | ~~Confirmar qual ESP32 vai na caixa~~ Resolvida em 07/12/2026: é o DevKit V1 de 30 pinos, com micro-USB e CP2102 (o da foto) | — |

## 10. Histórico

| Data | Alteração |
|---|---|
| 04/11/2026 | Criação: componentes, alimentação, pinos, base do firmware, plano em 7 partes (energia por último), requisitos RH-01 a RH-16, decisões e pendências |
| 04/11/2026 | ESP32-WROOM-32 confirmado (P-01). Pinos do botão giratório identificados (P-02, subparte 3.1). Tela sem pino BLK: GPIO 25 passa a desligar a tela por um transistor na Parte 6 |
| 04/11/2026 | Controlador da tela confirmado: GC9A01 (P-03) |
| 04/11/2026 | Parte 0: projeto ESP-IDF em `firmware/`, `sdkconfig.defaults` e componente `dev_console` (subpartes 0.2 e 0.3 feitas; 0.4 falta testar na placa) |
| 04/11/2026 | ESP-IDF fixado em v6.1.0 (P-04, subparte 0.1). Regra: repositório numa pasta sem acento nem espaço |
| 04/11/2026 | **Parte 0 concluída.** Compilou e gravou no DevKit (ESP32 revisão v3.1, flash de 4 MB, ESP-IDF v6.1), e o comando `info` respondeu no terminal |
| 04/11/2026 | Parte 1: componente `bt_audio` (busca, pareamento e conexão A2DP, tom de teste, fone salvo na NVS e reconexão automática) e os comandos de teste no console. A lógica de conexão foi testada numa simulação no computador; falta testar na placa. Decisões da conexão Bluetooth e pendência P-08 (codec interno do A2DP) |
| 11/11/2026 | **Parte 1 concluída.** Na placa, a busca listou o fone, a conexão A2DP funcionou, o tom de teste tocou e o fone reconectou sozinho. Memória livre com o Bluetooth ligado: 167 KB (maior bloco: 110 KB) |
| 11/11/2026 | Parte 2: componentes `storage` e `player`, decodificador minimp3 (P-05 resolvida), CPU a 240 MHz e nomes longos no cartão. A leitura, a conversão de taxa, os erros e o player foram testados numa simulação no computador; falta testar na placa |
| 12/11/2026 | Tabela de pinos: nomes dos pinos do módulo microSD (CMD, D0, D3...), sem mudar nenhum GPIO |
| 12/11/2026 | Parte 2 na placa: subpartes 2.1 e 2.2 feitas (1525 KB/s; MP3 decodificado 6,5 vezes mais rápido que o tempo real). O `play` esgotou a memória com o link congestionado: SBC passa para a qualidade média (bitpool até 35) e o player usa 24 KB a menos |
| 12/11/2026 | Segundo teste: perto do fone toca perfeitamente; longe, o sinal fraco congestiona o link. Potência do Bluetooth passa para +3 a +9 dBm, e a leitura do cartão deixa de alocar memória durante a música |
| 12/11/2026 | Alcance de uns 3 m com o fone: potência fixa em +9 dBm e link limitado a 2 Mbps, com o comando `bt_link` para testar 1 Mbps. Estimativa de consumo na Parte 6. Pendência P-09 (alcance no pulso e antena externa) |
| 12/11/2026 | Comando `bt_signal`, que mede a força do sinal do fone para comparar posições da antena. P-09 detalhada (antena externa) |
| 12/11/2026 | Bug: depois de uma queda de sinal, o áudio continuava travado mesmo com o fone perto (a fila do Bluetooth tomava toda a memória). Correção: reserva de 32 KB e reinício automático do envio; o `bt_status` mostra as pausas e os reinícios |
| 12/11/2026 | Modo rádio no player (`radio on/off`, ligado por padrão) e `bt_link 3m` para testar se a música picota menos |
| 12/11/2026 | Teste a menos de 1 m: mini travadas em todos os modos do link (`1m` pior, `2m` menos pior, `3m` não funciona). Achado no código: o modo rádio deixava o buffer do player quase vazio, e depois de uma pausa o envio saía em rajadas. Correção: o modo rádio só descarta áudio depois de 300 ms sem leitura, e o envio fica limitado ao tempo real. Comandos novos: `diag` e `bt_power`. Falta confirmar na placa |
| 12/11/2026 | Teste na placa com as correções: fora das quedas, envio em 100%, buffer mínimo de 61 ms e 0 engasgos (subparte 2.3 feita). Restam quedas do link de uns 3 s (fila de 16 pacotes; 239 pausas em 6 min), com o sinal do fone entre -11 e -23 dB a menos de 1 m. O Baseus Bowie MA10 não aceita 3 Mbps (pacotes até 2-DH5; pacote de áudio de até 659 bytes) |
| 12/11/2026 | Teste a 20 cm, com a placa e a pessoa paradas: nenhuma travada. Confirma que as quedas que restam são falta de folga no sinal (distância, corpo e movimento), e não do firmware. Segue na P-09 |
| 12/11/2026 | **Causa do alcance curto: o rádio do primeiro DevKit estava com defeito.** Com outro DevKit ESP32, o mesmo firmware e o mesmo fone, a música toca andando pela casa sem cair. A potência fixa em +9 dBm, o link em 2 Mbps e a reserva de memória foram decididos com a placa defeituosa; continuam valendo como proteção e podem ser revistos na medição da P-09 |
| 16/11/2026 | **Parte 2 concluída.** Com o DevKit novo, a equipe validou na placa as subpartes 2.4 a 2.6 e a lista tocando até o fim sem engasgar |
| 20/11/2026 | Requisito RH-17: quatro botões em cruz com o giratório no meio. O botão de baixo fica no GPIO 34, com resistor de 10 kΩ para o 3V3; tabela de pinos atualizada |
| 20/11/2026 | A montagem ficou sem o resistor do GPIO 34: o botão de baixo passa para o GPIO 17 (pull-up interno), e a vibração (opcional) passa para o GPIO 12 |
| 20/11/2026 | Montagem da Parte 3 na protoboard. Comandos de teste da montagem: `hw_check`, `pins` e `lcd_test` (componentes `hw_check` e `display`) |
| 20/11/2026 | Montagem da Parte 3 conferida na placa: `hw_check` sem fios no GND, no 3V3 ou encostados, cartão montado, e a equipe confirmou que os botões, o giratório (`pins`) e a tela (`lcd_test`) funcionam |
| 20/11/2026 | Giratório medido no `pins`: sentido horário = +4 passos por clique, anti-horário = −4. A e B ficam como estão (32 e 33) |
| 20/11/2026 | Tela no `lcd_test`: cores certas (vermelho, verde, azul, branco e preto), mas a imagem saiu de cabeça para baixo. O `lcd_test` agora termina com a tela em quatro partes coloridas, para saber se é giro ou espelho antes de corrigir |
| 21/11/2026 | Tela conferida no `lcd_test`: cores e posição certas (as quatro partes no lugar). Código da subparte 3.2: componente `input` (clique, duplo clique e segurar) e comando `input_test`. O `hw_check` e o `pins` pausam a leitura dos botões enquanto usam os mesmos pinos |
| 21/11/2026 | Requisitos RH-18 (mapa de controles do protótipo, com a tela "Tocando" e a volta automática para ela) e RH-19 (projeto oficial com botões laterais de liga/desliga e volume). O clique do giratório fica só para os testes; o GPIO 4 fica reservado para o liga/desliga do projeto oficial |
| 21/11/2026 | Subparte 3.2 feita na placa: os quatro botões da frente deram clique e segurar. Código da 3.3: giro do giratório pelo PCNT, com evento "girou" e teste no `input_test`. Duplo clique desligado por padrão |
| 21/11/2026 | Subparte 3.3 feita na placa: o giro conta 1 por clique, horário positivo e anti-horário negativo |
| 21/11/2026 | Código da subparte 3.4: texto com acentos (três tamanhos), retângulos, círculos e anéis na tela redonda; comando `lcd_demo` |
| 21/11/2026 | `lcd_demo` na placa: acentos e formas certos, mas a imagem saiu espelhada (e de cabeça para baixo com os pinos da tela para cima). Correção: espelho ligado no controlador e comando `lcd_girar` para escolher a posição |
| 21/11/2026 | Subparte 3.4 feita na placa. Código da 3.5: componente `ui`, com a tela "Tocando" e a barra de volume controladas pelos botões (mapa RH-18), e comando `ui on/off` |
| 22/11/2026 | O cartão não montou ao ligar: a montagem passa a tentar 3 vezes, e o README ganhou o passo a passo para quando o cartão não monta |
| 22/11/2026 | O `hw_check` testa também os fios do cartão quando ele não está montado |
| 22/11/2026 | O cartão não montava porque o módulo recebia 1,8 V em vez de 3,3 V: o 3V do módulo não estava ligado ao 3V3 do ESP32, e o módulo se alimentava pelos fios de dados. Corrigido na montagem. Cuidado: em muitas protoboards, as trilhas de alimentação das laterais são cortadas no meio |
| 22/11/2026 | **Parte 3 concluída.** Música, cartão, tela e botões funcionando juntos na placa. Mudança da equipe no mapa de controles (RH-18): a barra de volume só fecha com o voltar, sem tempo |
| 22/11/2026 | Parte 5 começou. Requisito RH-20 (tela do Bluetooth no giratório). Código: playlists por pasta no player; telas de playlists, músicas, "Tocando", volume e Bluetooth na interface; tempo de segurar por botão no `input` |
| 06/12/2026 | Requisito RH-21 (caixa impressa em 3D). Primeira versão do modelo da caixa de demonstração em OpenSCAD, paramétrico, com STL e imagens de prévia em `caixa-3d/`. Pendências P-10 (demonstração ou pulseira) e P-11 (medir as peças) |
| 07/12/2026 | Requisito RH-22 (anel giratório em volta da tela, ligado ao EC11 por engrenagem, que aperta os 4 botões). Modelo da caixa 3D refeito com anel, pinhão, moldura, pinos e suporte dos botões. Pendência P-12 (gesto da tela do Bluetooth sem o clique do EC11) |
| 07/12/2026 | Requisito RH-23: espaço da bateria (2 × 18650, TP4056 e TPS63020) na caixa 3D, com o USB-C de carga na parede da direita |
| 07/12/2026 | Requisitos RH-24 (botões laterais: liga/desliga no GPIO 4, volume no 34 e no 36) e RH-25 (placa caseira). Tabela de pinos com os botões laterais. Caixa 3D com folgas maiores, botões laterais e peças de ajuste. Esquema da placa principal no KiCad em `pcb/` |
| 07/12/2026 | Medidas das peças (P-11 em parte): caixa 3D e esquema atualizados (anel de 60 dentes, botão de cima do anel 2,5 mm mais para fora, recorte no suporte para os pinos da tela, presilha da tela nos lados e caixa de 94 × 123 × 51 mm, conferida sem peças batendo umas nas outras), placa principal planejada no fundo da caixa (planta em `pcb/planta-placa-principal.svg`). Pendência P-13 (o ESP32 medido é de 30 pinos, com micro-USB) |
| 07/12/2026 | ESP32 confirmado: DevKit V1 de 30 pinos, micro-USB e CP2102 (P-13). Barra de pinos fêmea de 11 mm: o ESP32 e o microSD sobem 2,5 mm e a caixa fica com 94 × 123 × 53 mm |
| 07/12/2026 | Medidas do suporte das pilhas (76 × 41 × 20 mm) e do TPS63020 (27 × 19 × 5 mm): P-11 e P-07 resolvidas. O TPS63020 escolhe a saída por jumper de solda e precisa estar em 3V3. Caixa com 94 × 124 × 53 mm |
| 07/12/2026 | Caixa 3D: versão 1, enviada para a primeira impressão, guardada em `caixa-3d/versoes/v1-impressao/`. As próximas mudanças na caixa são estéticas |
| 07/12/2026 | Caixa 3D centralizada (tela e anel no meio da tampa), botões laterais na parede de cima, EC11 a 240°: 90 × 124 × 53 mm, conferida sem peças batendo. A versão 1 continua em `caixa-3d/versoes/v1-impressao/` |
| 07/12/2026 | Requisito RH-26 (gerenciar as músicas da pulseira pelo app). Decisões do código de pareamento e das pastas no envio pelo Wi-Fi. Contrato da Parte 4 no docs/10 §5.8, com o dispositivo simulado e o script de teste em `tools/device-sim/` |
| 08/12/2026 | Placa principal (RH-25) no KiCad: contorno de 84,5 × 59,5 mm, furos, componentes nas posições da caixa, redes conferidas com o esquema, malha de GND e área da antena. Falta desenhar as trilhas |
| 08/12/2026 | Placa principal (RH-25) roteada nas duas faces: 31 passagens, todas as ligações e folgas conferidas. Folhas para imprimir em tamanho real (face de baixo, face de cima espelhada e montagem) em `pcb/impressao/`. Conectores reordenados para as trilhas saírem retas, TPS63020 embaixo do microSD; planta e modelo da caixa atualizados, conferidos sem peças batendo |
| 09/12/2026 | Decisão: sem o transistor da tela (Q1, R3, R4 vazios, JP1 sempre fechado); o liga/desliga apaga a tela pelo software. Tabela de pinos e subparte 6.3 atualizadas |
| 12/12/2026 | Tabela de pinos: MISO do cartão no GPIO 5 e CS no 19 (estavam trocados na placa montada). Firmware, esquema e placa atualizados. Firmware: as funções de SHA-256 do envio pelo Wi-Fi ganham o prefixo `sw_` (nome repetido no ESP-IDF 6.1), e o `sd_mount` não trava mais o ESP32 depois de uma falha do cartão |
| 08/12/2026 | Parte 4 com código pronto (falta testar na placa): componente `transfer` (Wi-Fi, API local do docs/10 §5.8, envio retomável com SHA-256, listas e remoção), tela "Receber músicas", comandos `wifi_set`, `dl_start`, `dl_stop`, `dl_status` e `dl_bench`, tabela de partições com app de 3 MB e testes no computador em `firmware/tools/transfer_host_test/`. Estimativas de memória e de tempo por playlist na Parte 4. Cinco decisões novas |
| 14/12/2026 | Primeiro teste da Parte 4 na placa: o Wi-Fi conectou ao hotspot do celular, mas a porta da API não abriu por falta de memória (50 KB livres antes do Wi-Fi, 7 KB depois). Correção: o player libera uns 48 KB durante o modo de download. O log do `dl_start` passa a mostrar o erro e a memória quando a porta não abre. Falta testar na placa |
| 14/12/2026 | Subparte 4.1 feita na placa: o `dl_start` conectou ao hotspot do celular e abriu a porta 8080, com o player liberando a memória durante o modo |
| 14/12/2026 | Primeiro envio pelo app na placa: música baixada pelo spotDL, enviada pelo hotspot do celular, gravada na pasta da playlist e tocada no fone depois do `dl_stop`. Subparte 4.3 feita. Falta o "pronto quando" (10 músicas e uma queda retomada) |
| 14/12/2026 | Firmware lê os botões laterais de volume (GPIO 34 e 36, RH-24), com a barra de volume que fecha sozinha. O `hw_check` confere o resistor de 10 kΩ deles e passou a usar os pinos do cartão trocados em 12/12 (DO no 5, D3 no 19). Falta testar na placa |
| 14/12/2026 | Interface: item Bluetooth na lista de playlists (P-12 resolvida) e volume pelo giro na tela "Tocando". Falta testar na placa |
