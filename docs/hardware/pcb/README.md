# Placa principal · esquema no KiCad (RH-25)

Esquema da placa principal da SoundWatch, para fazer em casa com placa de cobre e percloreto de ferro.

> **Proposta 2 (07/12/2026).** As ligações seguem a [tabela de pinos](../README.md#42-pinos). O ESP32 é o DevKit V1 de 30 pinos (micro-USB, CP2102) das fotos de 07/12/2026; a ordem dos pinos do ESP32, da tela e do microSD foi conferida nas fotos. Falta confirmar se é esse ESP32 que vai na caixa (P-13).

| Arquivo | O que é |
|---|---|
| `soundwatch.kicad_pro` e `soundwatch.kicad_sch` | Projeto e esquema do KiCad 7 (abre no KiCad 7 ou mais novo) |
| `soundwatch-esquema.pdf` | O esquema para ver ou imprimir, sem o KiCad |
| `planta-placa-principal.svg` | Planta da placa principal em escala 1:1 (mm): contorno, furos, posição dos módulos, dos pinos do ESP32 e do microSD, dos conectores e a área sem cobre da antena. Gerada pelo modelo da caixa 3D |
| `ligacoes.txt` | Lista de cada rede e dos pinos ligados nela, para conferir |
| `gerar_esquema.py` | Script que gera o esquema. Para mudar uma ligação, mude a tabela de pinos e depois o script, e rode `python3 gerar_esquema.py` |

## O que tem na placa

- **Na placa principal:**
  - ESP32 DevKit V1 (U1), em barra de pinos fêmea de 2 × 15, com as fileiras a 25,4 mm;
  - breakout microSD (U2);
  - TP4056 (U3) e TPS63020 (U4);
  - capacitor de 220 µF (C1);
  - divisor da bateria (R1 e R2, no GPIO 35);
  - resistores de 10 kΩ dos botões de volume (R6 e R7, nos GPIO 34 e 36).
- **Conectores dos cabos:**
  - J1: tela, 7 vias;
  - J2: 4 botões do anel e EC11, 7 vias;
  - J3: botões laterais, 4 vias;
  - J4: bateria, 2 vias (JST-PH).
- **Jumpers:**
  - **JP1:** liga a tela direto no 3V3. Fica fechado até a Parte 6.
  - **JP2:** liga a bateria ao 3V3. Fica **aberto até a Parte 6**; nunca feche com o USB do ESP32 ligado.
- **Não montar agora:**
  - Q1, R3 e R4: liga/desliga da tela, para a Parte 6;
  - Q2, R5, D1 e J5: vibração, que é opcional.

  No esquema, essas peças aparecem riscadas.
- **Fora da placa:** tela, EC11, os 7 botões e as pilhas também aparecem no esquema, ligados pelos rótulos aos conectores. Eles estão marcados para não entrar na placa.

## Próximo passo

Desenhar a placa (PCB) em face única, com trilhas de 0,8 mm (sinal) e 1,2 mm (energia), seguindo a planta: 84,5 × 59,5 mm, 4 furos de 2,4 mm a 3,5 mm das bordas, e nada de cobre embaixo da antena do ESP32 (área laranja da planta).
