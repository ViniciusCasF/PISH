# Contexto para um novo chat · protótipo impresso em 3D

> Resumo do projeto até 06/12/2026, para começar um chat novo sem perder o histórico. Os detalhes completos estão na [documentação oficial do hardware](README.md), que vale sobre este resumo.

## O projeto

**SoundWatch:** pulseira que toca MP3 do cartão microSD num fone Bluetooth, sem o celular. Equipe: Rammid Andrew, Vinicius Castro e Vitor Augusto.

- **Repositório:** `ViniciusCasF/PISH`, branch **`DOC`**. Todo o trabalho fica nesse branch; o `main` não tem as mudanças recentes.
- **Regras do repositório:** estão no [CLAUDE.md](../../CLAUDE.md). As principais:
  - ler este `docs/hardware/README.md` antes de mexer em hardware ou firmware;
  - requisitos novos entram na tabela de requisitos (próximo RH-xx);
  - decisões novas entram na tabela de decisões, com o motivo;
  - textos em pt-BR.
- **Firmware:** ESP-IDF 6.1, em `firmware/`, com um componente por parte:
  - `bt_audio`, `storage`, `player`, `display`, `input`, `ui`, `hw_check` e `dev_console`.
- **Gravação:** no Windows, pela extensão ESP-IDF do VS Code, na porta COM7. O projeto fica em `C:\PISH\PISH\firmware`.
  - No terminal, o comando é `idf.py -p COM7 build flash monitor`, num terminal do ESP-IDF (o `cmd` comum não reconhece o `idf.py`).

## Onde paramos

| Parte | Status |
|---|---|
| 0 a 3: ambiente, fone Bluetooth, MP3 do cartão, tela, botões e giratório | Concluídas e testadas na placa |
| 5: playlists por pasta, telas de playlists, músicas, "Tocando", volume e Bluetooth | Código pronto e compilando. Falta registrar o teste na placa (5.2 e 5.2a) e fazer a 5.1, a 5.3 (marca da academia, aguardando informações) e a 5.4 |
| 4: envio de músicas pelo Wi-Fi | Não iniciada (falta decidir se entra na demonstração) |
| 6: energia com bateria | Não iniciada (fica para depois da apresentação) |

**Entregas já feitas:**

- **Apresentação no Canva "SoundWatch - Hardware"** (7 slides, no estilo do "Sprint 2 PISH"): https://www.canva.com/d/CJRJvjqfBhoYFyG
  - A imagem das telas é colocada à mão no slide 5.
- **Modelo 3D da caixa de demonstração (OpenSCAD, STL e prévias):** [caixa-3d/](caixa-3d/README.md), com anel giratório ligado ao EC11 por engrenagem (RH-22), espaço da bateria (RH-23) e botões laterais (RH-24).
- **Esquema da placa principal no KiCad:** [pcb/](pcb/README.md) (RH-25). Medidas ainda típicas, a conferir com o paquímetro.
- **Documento do projeto de hardware em PDF:** [projeto/SoundWatch-Projeto-de-Hardware.pdf](projeto/SoundWatch-Projeto-de-Hardware.pdf).
  - Tem a descrição, os requisitos, o diagrama em blocos e os esquemáticos.
  - Os scripts que geram o PDF ficam na mesma pasta.

## Peças físicas (o que a caixa precisa acomodar)

| Peça | Modelo | Observação para a caixa |
|---|---|---|
| Placa | ESP32 DevKit V1 de 30 pinos (micro-USB, CP2102), módulo ESP32-WROOM-32 | A placa de desenvolvimento é grande para um pulso. A antena do módulo (a ponta sem cobre embaixo) não pode ficar coberta por metal |
| Tela | LCD redonda 1,28", 240 × 240, GC9A01, pinos RST, CS, DC, SDA, SCL, GND, VCC | Abertura redonda na frente |
| Cartão | Breakout microSD 3V (Adafruit 4682 ou compatível) | O cartão precisa ser trocado, então o slot fica acessível, ou a tampa abre |
| Botões | 4 push buttons de silicone, em cruz | Direita: próxima; esquerda: anterior; cima: confirmar; baixo: voltar e volume |
| Giratório | Encoder EC11 com clique, no centro da cruz | Precisa de furo para o eixo e espaço para o knob |
| USB | Conector micro-USB do DevKit | Abertura para gravar e alimentar (até a Parte 6, a energia vem só do USB) |
| Bateria (Parte 6) | 2 × 18650 em paralelo, TP4056 com proteção (USB-C) e TPS63020 3,3 V | Cada 18650 mede 18 mm × 65 mm, então as duas juntas são volumosas para um pulso. Ver a decisão em aberto abaixo |
| Projeto oficial | Botões laterais para ligar/desligar e para o volume (RH-19) | Não estão no protótipo, mas a caixa pode prever o lugar |

As medidas das placas (DevKit, tela, leitor de cartão, encoder, botões) precisam ser tiradas com paquímetro nas peças reais: os módulos variam de fornecedor para fornecedor.

Pinos e ligações: [tabela de pinos](README.md#42-pinos).

## Decisões em aberto para o protótipo 3D

1. **O que o protótipo 3D vai ser.** Pode ser uma caixa de demonstração com as peças atuais, maior que um relógio. Ou pode ser uma pulseira de verdade, que exige peças menores: placa ESP32 compacta e bateria LiPo achatada em vez das 18650. Trocar peças é decisão da equipe e entra nas tabelas de requisitos e de decisões.
2. **Onde imprimir.** A equipe não tem impressora 3D. O modelo dá para fazer em casa, com Tinkercad, FreeCAD, Fusion 360 ou OpenSCAD, e exportar em STL. A impressão vai para um laboratório da faculdade, um makerspace ou um serviço de impressão.
3. **Montagem.** As peças hoje ficam na protoboard, com jumpers. Para caber numa caixa, a ligação passa a ser soldada (fios ou placa perfurada).

## Pendências que continuam valendo

- Data da apresentação: o documento ainda diz "semana de 9/11/2026".
- Se a Parte 4 (Wi-Fi) entra na demonstração.
- Informações da marca da academia parceira (subparte 5.3).
