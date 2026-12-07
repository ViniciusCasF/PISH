# Placa principal · esquema no KiCad (RH-25)

Esquema da placa principal da SoundWatch, para fazer em casa com placa de cobre e percloreto de ferro.

> **Proposta 1.** As ligações seguem a [tabela de pinos](../README.md#42-pinos). Antes de desenhar a placa, confira na peça real a pinagem do ESP32 DevKit (o esquema usa a do ESP32-DevKitC de 38 pinos) e a ordem dos pinos de cada módulo.

| Arquivo | O que é |
|---|---|
| `soundwatch.kicad_pro` e `soundwatch.kicad_sch` | Projeto e esquema do KiCad 7 (abre no KiCad 7 ou mais novo) |
| `soundwatch-esquema.pdf` | O esquema para ver ou imprimir, sem o KiCad |
| `ligacoes.txt` | Lista de cada rede e dos pinos ligados nela, para conferir |
| `gerar_esquema.py` | Script que gera o esquema. Para mudar uma ligação, mude a tabela de pinos e depois o script, e rode `python3 gerar_esquema.py` |

## O que tem na placa

- **Na placa principal:**
  - ESP32 DevKit (U1), em barra de pinos fêmea de 2 × 19;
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

Desenhar a placa (PCB) em face única, com trilhas de 0,8 mm (sinal) e 1,2 mm (energia), no formato do fundo da caixa 3D. Os furos e as posições dos conectores dependem das medidas das peças reais.
