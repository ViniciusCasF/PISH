# Placa principal · esquema no KiCad (RH-25)

Esquema da placa principal da SoundWatch, para fazer em casa com placa de cobre e percloreto de ferro.

> **Proposta 2 (07/12/2026).** As ligações seguem a [tabela de pinos](../README.md#42-pinos). O ESP32 é o DevKit V1 de 30 pinos (micro-USB, CP2102) das fotos de 07/12/2026; a ordem dos pinos do ESP32, da tela e do microSD foi conferida nas fotos. Falta confirmar se é esse ESP32 que vai na caixa (P-13).

| Arquivo | O que é |
|---|---|
| `soundwatch.kicad_pro` e `soundwatch.kicad_sch` | Projeto e esquema do KiCad 7 (abre no KiCad 7 ou mais novo) |
| `impressao/` | **Para imprimir: `PLACA-IMPRIMIR-A4.pdf`** (as duas faces numa folha A4, em tamanho real). `4-guia.pdf`: o que é cada coisa na placa. Separadas: `1-cobre-baixo.pdf`, `2-cobre-cima.pdf` (espelhada), `3-montagem.pdf` (escala 2:1) e as três juntas em `soundwatch-placa-impressao.pdf`. Os `.png` são só prévias |
| `soundwatch.kicad_pcb` | A placa principal no KiCad 7: contorno, furos, componentes, trilhas e passagens |
| `gerar_placa.py` | Gera a placa (sem trilhas) a partir das posições do modelo da caixa e confere as redes com o esquema |
| `rotear.py` | Desenha as trilhas e as passagens (roteador próprio, em grade, nas duas faces) |
| `imprimir.py` | Confere a placa (ligações e folgas) e gera as folhas de `impressao/`. Precisa do `matplotlib` |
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

## A placa

Para refazer tudo (KiCad 7 e `pip install matplotlib`; o `rotear.py` leva uns 3 minutos):

```
python3 gerar_placa.py && python3 rotear.py && python3 imprimir.py
```

- **Duas faces:** embaixo (B.Cu) ficam todas as ilhas e quase todas as trilhas. Em cima (F.Cu), só trilhas que ligam uma passagem a outra; nenhuma ilha de peça tem cobre em cima, porque as barras e os corpos das peças ficam desse lado.
- **Passagens:** são 32. Cada uma é um furo de 1,0 mm com um fio fino (perna de resistor cortada) soldado nos dois lados. Algumas ficam embaixo do TPS63020, do TP4056 e do ESP32: solde e corte rente antes de colocar essas peças.
- **Regras:** trilhas de 0,8 mm, folga de 0,5 mm, ilhas e passagens de 1,9 mm com furo de 1,0 mm, cobre a 0,8 mm da borda. O `imprimir.py` confere as folgas e se todas as ligações estão feitas antes de gerar as folhas.
- **Antena do ESP32:** nenhum cobre embaixo da ponta da antena, nas duas faces.
- **Conectores na ordem dos GPIOs:** os números dos pinos seguem o esquema, mas a ordem na placa segue a ordem dos pinos do ESP32, para as trilhas saírem retas. A folha de montagem mostra o sinal de cada ilha. J1 (tela) fica logo acima da fileira EN, entre o ESP32 e o microSD: solde os fios direto nas ilhas ou use uma barra baixa.
- **TP4056 e TPS63020:** colados com fita dupla face de espuma (o TPS63020 embaixo do microSD, que fica 13 mm acima) e ligados por fios curtos às ilhas U3 (OUT+, OUT−, B−, B+) e U4 (VIN, GND, VOUT).
- **Contorno:** 84,5 × 59,5 mm, mais uma faixa embaixo da fileira D23 que desce até 1 mm da parede entre os pilares dos cantos (passam trilhas ali). Três furos para M2; no pino de cima à esquerda a placa só apoia.
- **Q1, R3 e R4 (transistor da tela):** não são montados (decisão de 09/12/2026: a tela é apagada pelo software). As ilhas e trilhas ficam vazias, caso precisem entrar depois. JP1 fica sempre fechado (um fio); JP2 aberto até a Parte 6. A vibração (opcional) ficou fora da placa.
- **Resistores:** R2 a R7 têm os furos a 2,54 mm e vão em pé; R1 vai deitado.

## Como fazer a placa (transferência de toner)

1. **Imprima em impressora a laser**, em papel couché (revista) ou de transferência, em **100 %**: no diálogo de impressão, escolha "tamanho real" e desligue "ajustar à página". Meça a régua de 50 mm da folha; se não der 50 mm, a impressão está fora de escala.
2. **Corte a placa** de cobre no contorno (85 × 66 mm, com a faixa de baixo) e lixe as duas faces com palha de aço até brilhar.
3. **Face de baixo primeiro:** coloque a folha `1-cobre-baixo` com o toner virado para o cobre, alinhada pelo contorno, e passe o ferro bem quente por uns 3 a 5 minutos. Molhe e tire o papel esfregando.
4. **Proteja a outra face** com fita larga e corroa a face de baixo no percloreto. Lave.
5. **Fure** com broca de 1,0 mm em todas as marcas (as ilhas têm um ponto branco no meio) e de 2,4 mm nos três furos de fixação.
6. **Face de cima:** coloque a folha `2-cobre-cima` (já espelhada) contra a luz em cima da placa e alinhe os furos das passagens e dos cantos com os círculos da folha. Passe o ferro, proteja a face de baixo com fita e corroa.
7. **Passagens:** em cada uma, passe um pedaço de fio, solde dos dois lados e corte rente. Confira com o multímetro.
8. **Monte** seguindo a `3-montagem` (barras fêmea do ESP32 e do microSD, conectores, R1, R2, R6, R7 e C1; JP1 fechado com um fio e JP2 aberto) e confira cada rede com o multímetro antes de encaixar o ESP32.

Se algo precisar mudar: mude as posições no `gerar_placa.py` (e as mesmas no `conectores_placa()` da caixa 3D) e rode os três scripts de novo.
