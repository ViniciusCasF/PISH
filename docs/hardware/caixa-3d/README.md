# Caixa 3D do protótipo · SoundWatch

Modelo em OpenSCAD da **caixa de demonstração** com as peças que a equipe tem hoje. Ele é paramétrico: todas as medidas ficam em variáveis no topo do arquivo.

> **Medidas de 07/12/2026.** Todas as peças foram medidas pela equipe (erro de ±1 mm; as folgas cobrem isso), menos o plugue do cabo USB (se não passar, abram o furo com a micro-retífica) e a espessura do vidro da tela.

![Caixa montada](previa/montagem.png)

| Arquivo | O que é |
|---|---|
| `soundwatch-caixa.scad` | O modelo |
| `exportar.sh` | Gera os STL em `stl/` e as imagens em `previa/` |
| `stl/` | Peças prontas para imprimir, com as medidas típicas |
| `previa/` | Imagens: montada, explodida, em corte, engrenagens, lateral (USB-C e cartão), suporte dos botões, base, tampa por baixo e mesa de impressão |
| `versoes/v1-impressao/` | Cópia congelada da versão enviada para a primeira impressão (07/12/2026), antes das alterações estéticas |

## Como funciona o anel (RH-22)

![Vista explodida](previa/explodida.png)

- **Girar:** o anel em volta da tela tem dentes por baixo da moldura.
  - Os dentes giram um pinhão preso no eixo do EC11.
  - O EC11 fica embaixo da tela, à esquerda, fora do centro: com o eixo no meio, os fios da tela travariam o giro. Nessa posição ele fica longe da antena do ESP32.
  - Com as medidas de 07/12/2026, o anel tem 60 dentes e o pinhão 20. Com um EC11 de 20 posições, são 60 cliques por volta do anel.
- **Apertar:** o anel fica solto na vertical, apoiado em 4 pinos impressos. Cada pino passa pela tampa e encosta num push button.
  - Apertar a borda do anel em cima, embaixo, à esquerda ou à direita aperta o botão daquele lado.
  - As funções continuam as do mapa de controles (RH-18): direita = próxima, esquerda = anterior, cima = confirmar, baixo = voltar e volume.
- **Centro:** não há botão no centro (a tela fica ali), e o clique do EC11 não é usado.
  - Hoje a tela do Bluetooth abre segurando esse clique (RH-20). Ela vai precisar de outro gesto: está na pendência P-12 da [documentação](../README.md#9-pendências).

![Corte da caixa](previa/corte.png)

## A caixa

- **Tamanho:** 90 × 124 × 53 mm, mais 2,5 mm do anel. A tela e o anel ficam no centro da tampa. É maior que um relógio: serve para a apresentação.
  - A tela medida é maior que a típica (a parte dos pinos passa 8 mm do círculo), então o anel cresceu para 60 dentes. O botão de cima do anel fica 2,5 mm mais para fora, longe dos pinos da tela, e o suporte dos botões tem um recorte para esses pinos. A caixa ficou mais comprida para os botões laterais não baterem no suporte.
- **Placa principal (RH-25):** 84,5 × 59,5 mm no fundo, presa em 4 pinos de 3 mm com parafusos M2. O ESP32 e o microSD encaixam em barra de pinos fêmea. Serve a placa de cobre ou uma placa perfurada cortada no mesmo tamanho. Planta em [`../pcb/planta-placa-principal.svg`](../pcb/planta-placa-principal.svg) (escala 1:1, em mm).
- **Parede do lado esquerdo:** abertura do USB-C e do cartão microSD, com um rebaixo para a unha.
- **Dentro, no fundo, de baixo para cima:**
  - **ESP32:** fica embaixo do EC11, com a antena na ponta livre. O EC11 fica do lado do USB, e não há placa da tela nem placa de botões por cima da antena.
  - **Faixa do meio:** microSD (cartão pela parede da esquerda), TPS63020 e TP4056 (USB-C de carga pela parede da direita).
  - **Suporte das 2 pilhas 18650:** fica na parte de cima, a uns 30 mm do módulo do ESP32, preso por 4 cantoneiras e fita dupla-face.
- **Botões laterais (RH-24):** liga/desliga e volume + e −, na parede de cima (a das 12 horas, acima da tela): volume − e + à esquerda e liga/desliga à direita. A variável `lat_parede` volta eles para a parede da direita, mas aí a caixa fica uns 10 mm mais comprida para a tela continuar no centro.
  - Os 3 push buttons ficam numa plaquinha perfurada (o console do OpenSCAD mostra o tamanho: 46 × 14 mm com as medidas típicas).
  - A plaquinha entra por baixo em dois trilhos presos embaixo da tampa, com os botões virados para a parede.
  - As teclas impressas atravessam a parede.
- **Abas no fundo:** rasgo para uma tira de velcro de 20 mm. Desliga com `alcas = false`.

**Peças para imprimir**

| Peça | Quantas | Como imprimir |
|---|---|---|
| `base` | 1 | Fundo na mesa |
| `tampa` | 1 | Já sai virada: a face de fora fica na mesa |
| `moldura` | 1 | Já sai virada: o topo fica na mesa |
| `anel` | 1 | Dentes na mesa |
| `pinhao` | 1 | Deitado |
| `pinhao_folgado` | 1 (reserva) | Deitado. Use se o `pinhao` ficar duro |
| `suporte_botoes` | 1 | Deitado, com as moldurinhas dos botões para cima |
| `pino` | 4 | Em pé, com a aba na mesa |
| `pino_curto1`, `pino_curto`, `pino_longo` e `pino_longo1` | 4 de cada (reserva) | Em pé. 1,0 e 0,5 mm mais curtos ou mais longos: use se o anel ficar apertando os botões (curto) ou não alcançar (longo) |
| `tecla_lateral` | 3 | Em pé, com a aba na mesa |
| `tecla_lateral_curto1`, `tecla_lateral_curto`, `tecla_lateral_longo` e `tecla_lateral_longo1` | 3 de cada (reserva) | Em pé. Mesma ideia dos pinos |
| `presilha_tela` | 1 | Deitada |

- Nenhuma peça precisa de suporte.
- **Configuração sugerida para PLA:** camada de 0,2 mm (0,12 a 0,16 mm no anel e no pinhão, para os dentes saírem melhores), 3 perímetros e 20% de preenchimento.
- **Folgas da primeira impressão:** generosas, porque as medidas ainda são típicas:
  - 0,35 mm entre os dentes, e o EC11 0,2 mm mais longe do anel;
  - furos dos pinos e do anel 0,8 mm maiores;
  - guias do ESP32 e do microSD 1 mm mais largas;
  - a rosca do EC11 fica 0,5 mm abaixo da face da tampa.
- **Folgas:**
  - A folga de encaixe é de 0,3 mm (variável `folga`). Se o serviço de impressão avisar que a máquina dele imprime apertado, suba para 0,4.
  - Se a engrenagem ficar dura, suba `eng_folga` (folga entre os dentes).

**Montagem**

1. **Tela:** o vidro entra no anel embaixo da janela da tampa. A presilha prende a placa da tela pelos lados, com 2 parafusos M2 × 6.
2. **Suporte dos botões:**
   - Encaixe os 4 push buttons e o EC11 nas moldurinhas do suporte. As pernas passam pelos rasgos; solde os fios por baixo.
   - Dobre as abas de metal do EC11 por baixo para prender.
   - Corte o eixo do EC11: o console do OpenSCAD mostra o comprimento máximo (11,5 mm a partir da face da rosca: o eixo de vocês tem uns 15,5 mm, então cortem uns 4 mm).
3. **Pinos:** coloque os 4 pinos nos furos da tampa, por baixo, antes do suporte.
4. **Suporte na tampa:** prenda o suporte nos 4 pinos de baixo da tampa com parafusos M2 × 6. A rosca do EC11 passa pelo furo da tampa e termina uns 0,5 mm abaixo da face de cima.
5. **Engrenagens:** por cima da tampa, encaixe o pinhão no eixo do EC11 e coloque o anel em volta da janela, com os dentes engrenados.
6. **Placa principal:** prenda a placa nos 4 pinos do fundo com parafusos M2 × 6 e encaixe o ESP32 e o microSD nas barras de pinos fêmea. Sem a placa (`placa_principal = false`), a base volta a ter apoios para os módulos soltos.
7. **Botões laterais:** coloque as 3 teclas nos furos da parede de cima, por dentro (um pedaço de fita por fora segura enquanto monta). Solde os 3 botões na plaquinha, virados para a parede, e encaixe a plaquinha nos trilhos de baixo da tampa.
8. **Bateria (só na Parte 6):** o suporte das pilhas encaixa entre as 4 cantoneiras, com fita dupla-face; o TP4056 e o TPS63020 encaixam nas guias da faixa do meio.
9. **Fechar:** coloque a moldura por cima e feche tudo com 4 parafusos M3 × 18 auto-atarraxantes. Eles passam pela moldura e pela tampa e entram nos pilares da base.
   - O parafuso do canto perto da antena pode ser de nylon, para não ter metal perto dela.

## Bateria (RH-23)

A bateria entra só na Parte 6. Até lá, o modelo só reserva o espaço: o suporte com as pilhas, o TP4056 e o TPS63020 podem ficar fora da caixa ou desligados.

- **O que a bateria muda no tamanho:**
  - **Largura (+15 mm):** o suporte (77 × 41 mm, deitado no comprimento) entra numa faixa nova, depois do ESP32. O microSD, o TP4056 e o TPS63020 ficam numa faixa entre os dois.
  - **Comprimento (+8 mm):** o suporte tem 77 mm e precisa de guias dos dois lados.
  - **Altura (+5 mm):** o suporte com as pilhas tem uns 20 mm e fica embaixo do suporte dos botões e da tela.
- **Dois USB-C:**
  - o do ESP32, na parede da esquerda, para gravar;
  - o do TP4056, na parede da direita, para carregar.
- **Variável `bateria`:** com `bateria = false`, o espaço some e a caixa volta ao tamanho anterior.

**Ligação:** fios soldados, sem protoboard. Pinos na [tabela de pinos](../README.md#42-pinos).

## Abrir, ajustar e exportar

1. Instale o OpenSCAD (openscad.org, grátis, para Windows, Mac e Linux).
2. Abra o `soundwatch-caixa.scad`.
3. Ajuste as medidas:
   - edite as variáveis do topo do arquivo, ou
   - use o painel **Customizer** (menu *Window*).
4. Escolha a peça na variável `peca`.
   - `montagem`, `explodida`, `corte` e `engrenagens` servem só para ver.
   - `placa_impressao` mostra todas as peças na mesa.
5. Gere o STL:
   - **F5:** prévia;
   - **F6:** render (pode demorar alguns segundos);
   - depois **File > Export > Export as STL**.

**Pelo terminal:** `./exportar.sh` gera todos os STL e as imagens de uma vez. Use `./exportar.sh so-stl` para gerar só os STL.

**Console do OpenSCAD:** mostra o tamanho da caixa, os dentes do anel e do pinhão, os cliques por volta e onde cortar o eixo. Quando uma medida não fecha, aparece um `AVISO: ...`.

**O tamanho do anel sai das medidas da tela.** Os botões ficam logo fora da placa da tela e da parte dos 7 pinos dela, e o anel cresce para cobrir os botões. Se a parte dos pinos (`tela_aba`) for menor que os 6 mm típicos, o anel e a caixa diminuem sozinhos.

**Outros ajustes:**

- `lado_giratorio` muda o lado do EC11 em volta da tela (270 = embaixo).
- `z_pinhao` muda a relação: menos dentes no pinhão dão mais cliques por volta do anel.

## Medidas para tirar com o paquímetro

Cada item corresponde a uma variável do `.scad`.

**ESP32 DevKit**

- Comprimento total (`dk_c`). Se o módulo passar da borda da placa, conte até a ponta do módulo.
- Largura (`dk_l`) e espessura da placa (`dk_pcb`).
- Altura da peça mais alta em cima da placa, o módulo ou o USB-C (`dk_topo_h`).
- Espaço embaixo da placa: pinos do header mais os fios soldados (`dk_pinos_h`). É o que mais pesa na altura da caixa: cortar os pinos ajuda.
- Borda sem pinos em cada ponta, onde a placa apoia (`dk_apoio`).
- USB-C:
  - altura do centro acima da placa (`usb_z`);
  - desvio em relação ao centro da largura (`usb_desvio`).
- Capa de borracha do plugue do cabo USB-C que vocês vão usar (`usb_abert_l`, `usb_abert_h`).

**Tela GC9A01**

- Diâmetro (`tela_vidro_d`) e espessura (`tela_vidro_e`) do vidro, junto com a luz de fundo.
- Diâmetro (`tela_pcb_d`) e espessura (`tela_pcb_e`) da placa do módulo.
- Parte dos 7 pinos:
  - quanto ela passa do círculo (`tela_aba`);
  - largura (`tela_aba_l`).

  Essas duas definem o tamanho do anel.
- Altura atrás da placa, com os pinos e os fios (`tela_traseira_h`).
- Se a placa tem furos de fixação: com eles, dá para trocar a presilha por parafusos.

**Breakout microSD**

- Comprimento, na direção em que o cartão entra (`sd_c`), e largura (`sd_l`).
- Espessura da placa (`sd_pcb`).
- Altura do soquete (`sd_soquete_h`).
- Quanto o cartão encaixado passa da borda da placa (`sd_cartao_sai`).
- Altura dos fios soldados por cima (`sd_traseira_h`).
- Se o soquete é de empurrar para soltar (push-push): isso muda o rebaixo da unha.

**Encoder EC11**

- Lado do corpo (`enc_corpo`).
- Altura da base do corpo até a face onde começa a rosca (`enc_corpo_h`).
- Comprimento da rosca (`enc_bucha_h`).
- Tipo do eixo: em D ou serrilhado (`eixo_tipo`). Se for em D, meça a espessura no lado chato (`enc_eixo_chato`).
- Quantas posições (cliques) ele tem por volta: 20 ou 30.
- Pinos e abas:
  - largura da fileira de 3 pinos (`enc_pinos_a`) e da fileira de 2 pinos (`enc_pinos_b`);
  - distância do centro até cada fileira (`enc_pinos_y`);
  - distância do centro até cada aba de metal (`enc_abas_x`).

**Push buttons**

- Lado do corpo (`bt_corpo`).
- Altura da base até o topo da parte que afunda (`bt_h`).
- Quanto ele afunda até clicar (`bt_curso`).
- Distância entre as pernas, de um lado ao outro (`bt_pernas_x`) e do mesmo lado (`bt_pernas_y`).
- Se têm capa de silicone: com a capa, `bt_h` é medido até o topo dela.

**Bateria**

- Suporte de 2 × 18650 com as pilhas: comprimento (`bat_c`), largura (`bat_l`) e altura (`bat_h`).
- TP4056:
  - comprimento, na direção do USB-C (`tp_c`), e largura (`tp_l`);
  - espessura da placa (`tp_pcb`);
  - altura do centro do USB-C acima da placa (`tp_usb_z`).
- TPS63020: comprimento (`tps_c`), largura (`tps_l`) e altura com as peças (`tps_h`).

**Botões laterais**

- Espessura da placa perfurada (`lat_placa_e`).
- Os push buttons laterais usam as mesmas medidas dos do anel (`bt_corpo`, `bt_h`).
