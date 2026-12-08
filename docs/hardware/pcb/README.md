# Placa principal · esquema no KiCad (RH-25)

Esquema da placa principal da SoundWatch, para fazer em casa com placa de cobre e percloreto de ferro.

> **Proposta 2 (07/12/2026).** As ligações seguem a [tabela de pinos](../README.md#42-pinos). O ESP32 é o DevKit V1 de 30 pinos (micro-USB, CP2102) das fotos de 07/12/2026; a ordem dos pinos do ESP32, da tela e do microSD foi conferida nas fotos. Falta confirmar se é esse ESP32 que vai na caixa (P-13).

| Arquivo | O que é |
|---|---|
| `soundwatch.kicad_pro` e `soundwatch.kicad_sch` | Projeto e esquema do KiCad 7 (abre no KiCad 7 ou mais novo) |
| `soundwatch.kicad_pcb` | A placa principal: contorno, furos, componentes no lugar e redes ligadas. **As trilhas ainda não foram desenhadas** |
| `gerar_placa.py` | Script que gera a placa a partir das posições do modelo da caixa e confere as redes com o esquema. Rode com `python3 gerar_placa.py` |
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

## A placa (em andamento)

Gerada pelo `gerar_placa.py`, para fazer em casa com percloreto:

- **Face única:** cobre só embaixo (B.Cu). Componentes por cima, soldados por baixo.
- **Regras:** trilhas de 1,0 mm, folga de 0,5 mm, ilhas de 1,9 mm com furo de 1,0 mm. Tudo largo o bastante para a transferência de toner.
- **Malha de GND:** cobre ligado ao terra no espaço livre da face de baixo (menos cobre para corroer). Ela já está desenhada; no KiCad, aperte **B** para preencher.
- **Antena do ESP32:** área proibida para cobre e trilhas embaixo da ponta da antena.
- **TP4056 e TPS63020:** ficam colados na placa com fita dupla-face. Ligam por fios curtos a ilhas na faixa entre o ESP32 e os módulos (U3: OUT−, B−, B+, OUT+; U4: VIN, GND, VOUT), porque a ordem dos pinos deles não foi conferida.
- **Conectores dos cabos e peças pequenas:** entre a antena e a parede da direita, nas mesmas posições da planta da caixa.
- **Peças da Parte 6:** Q1, R3 e R4 já têm lugar na placa, mas não são montados agora. A vibração (opcional) ficou fora da placa.

**Falta desenhar as trilhas.** Duas formas:

1. **No KiCad (à mão):** abra a placa, aperte **X** para desenhar trilhas e siga as linhas finas (ratsnest) que mostram o que liga com o quê. Use só a face de baixo (B.Cu). Onde não der para passar, deixe um "jumper": um fio por cima da placa.
2. **Com o Freerouting (automático, grátis):** no KiCad, *Arquivo > Exportar > Specctra DSN*; abra o arquivo no Freerouting, rode e salve o `.ses`; depois, *Arquivo > Importar > Specctra Session*. Antes de rodar, deixe só a face de baixo para trilhas. As que o Freerouting não conseguir passar viram jumpers.

Depois das trilhas: aperte **B** para preencher a malha de GND e rode a verificação (*Inspecionar > Verificador de regras*).

## Próximo passo

Desenhar as trilhas (veja acima). Depois: imprimir a face de baixo espelhada em papel couché ou de transferência, passar para a placa de cobre com ferro, corroer no percloreto e furar.
