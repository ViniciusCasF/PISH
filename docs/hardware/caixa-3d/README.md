# Caixa 3D do protótipo · SoundWatch

Modelo em OpenSCAD da **caixa de demonstração** com as peças que a equipe tem hoje. Ele é paramétrico: todas as medidas ficam em variáveis no topo do arquivo.

> **As medidas ainda não foram tiradas.** Os valores marcados `MEDIR COM PAQUÍMETRO` no `.scad` são típicos de catálogo. Meça as peças reais e troque os valores antes de mandar imprimir (lista no fim deste arquivo).

![Caixa montada](previa/montagem.png)

| Arquivo | O que é |
|---|---|
| `soundwatch-caixa.scad` | O modelo |
| `exportar.sh` | Gera os STL em `stl/` e as imagens em `previa/` |
| `stl/` | Peças prontas para imprimir, com as medidas típicas |
| `previa/` | Imagens: montada, explodida, lateral (USB-C e cartão), base, tampa por baixo e mesa de impressão |

## A caixa

- **Tamanho com as medidas típicas:** 60 × 97 × 34 mm, sem contar o botão giratório. É maior que um relógio: serve para a apresentação.
- **Tampa:** janela redonda da tela e, embaixo dela, a cruz de botões com o EC11 no meio.
- **Parede do lado esquerdo:** abertura do USB-C e do cartão microSD, com um rebaixo para a unha.
- **Dentro:**
  - ESP32 DevKit embaixo da cruz, com a antena virada para a outra ponta da caixa. A ponta da antena não fica embaixo da placa dos botões nem de nenhuma peça de metal.
  - Breakout microSD embaixo da tela.
- **Abas no fundo:** rasgo para uma tira de velcro de 20 mm, para prender no pulso na demonstração. Desliga com `alcas = false`.

| Peça | Quantas | Como imprimir |
|---|---|---|
| `base` | 1 | Fundo na mesa |
| `tampa` | 1 | Já sai virada: a face de fora fica na mesa e as partes de baixo apontam para cima |
| `tecla` | 4 | Em pé, com a aba na mesa |
| `botao_giratorio` | 1 | Já sai de cabeça para baixo: o topo fica na mesa |
| `presilha_tela` | 1 | Deitada |

- Nenhuma peça precisa de suporte.
- Configuração sugerida para PLA:
  - camada de 0,2 mm;
  - 3 perímetros;
  - 20% de preenchimento.
- A folga de encaixe é de 0,3 mm (variável `folga`). Se o serviço de impressão avisar que a máquina dele imprime apertado, suba para 0,4.

**Montagem**

1. **Tela:** o vidro entra no anel embaixo da janela. A presilha prende a placa da tela com 2 parafusos M2 × 6.
2. **Botões e EC11:** os 4 push buttons e o EC11 vão soldados numa placa perfurada de 40 × 40 mm, com os botões a 6 furos (15,24 mm) do centro.
   - Fure os 4 cantos da placa a 2,54 mm da borda e prenda nos pinos da tampa com parafusos M2 × 6.
   - Com a porca do EC11, a placa toda fica presa na tampa.
3. **Teclas:** entram por baixo da tampa, antes de prender a placa dos botões.
4. **ESP32 e microSD:** encaixam nos apoios da base. Prenda com uma gota de cola quente ou fita dupla-face.
   - O ESP32 apoia só nas pontas, onde não há pinos.
5. **Tampa:** 4 parafusos M3 × 10 auto-atarraxantes nos pilares dos cantos.
   - O parafuso do canto perto da antena pode ser de nylon, para não ter metal perto dela.

**Ligação:** fios soldados, sem protoboard. Pinos na [tabela de pinos](../README.md#42-pinos).

## Abrir, ajustar e exportar

1. Instale o OpenSCAD (openscad.org, grátis, para Windows, Mac e Linux).
2. Abra o `soundwatch-caixa.scad`.
3. Ajuste as medidas:
   - edite as variáveis do topo do arquivo, ou
   - use o painel **Customizer** (menu *Window*).
4. Escolha a peça na variável `peca`.
   - `montagem` e `explodida` servem só para ver.
   - `placa_impressao` mostra todas as peças na mesa.
5. Gere o STL:
   - **F5:** prévia;
   - **F6:** render (pode demorar alguns segundos);
   - depois **File > Export > Export as STL**.

**Pelo terminal:** `./exportar.sh` gera todos os STL e as imagens de uma vez. Use `./exportar.sh so-stl` para gerar só os STL.

**Console do OpenSCAD:** ele mostra o tamanho final da caixa e os avisos (`AVISO: ...`) quando uma medida não fecha. Por exemplo:

- botão mais alto que o EC11;
- tampa grossa demais para a porca;
- abertura do USB-C invadindo o fundo.

## Medidas para tirar com o paquímetro

Cada item corresponde a uma variável do `.scad`.

**ESP32 DevKit**

- Comprimento total (`dk_c`). Se o módulo passar da borda da placa, conte até a ponta do módulo.
- Largura (`dk_l`) e espessura da placa (`dk_pcb`).
- Altura da peça mais alta em cima da placa, o módulo ou o USB-C (`dk_topo_h`).
- Espaço embaixo da placa: pinos do header mais os fios soldados (`dk_pinos_h`).
- Borda sem pinos em cada ponta, onde a placa apoia (`dk_apoio`).
- USB-C:
  - altura do centro acima da placa (`usb_z`);
  - desvio em relação ao centro da largura (`usb_desvio`).
- Capa de borracha do plugue do cabo USB-C que vocês vão usar (`usb_abert_l`, `usb_abert_h`).

**Tela GC9A01**

- Diâmetro (`tela_vidro_d`) e espessura (`tela_vidro_e`) do vidro, junto com a luz de fundo.
- Diâmetro (`tela_pcb_d`) e espessura (`tela_pcb_e`) da placa do módulo.
- Quanto a parte dos 7 pinos passa do círculo (`tela_aba`).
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
- Altura da placa até a face onde começa a rosca (`enc_corpo_h`).
- Comprimento da rosca (`enc_bucha_h`).
- Espessura da porca (`enc_porca_h`) e a medida entre as faces dela.
- Comprimento do eixo a partir da face da rosca (`enc_eixo_c`).
- Tipo do eixo: em D ou serrilhado (`eixo_tipo`). Se for em D, meça a espessura no lado chato (`enc_eixo_chato`).
- Se tem o pininho de trava ao lado da rosca. Ele pode ser cortado; se ficar, a tampa precisa de um furo para ele.

**Push buttons**

- Lado do corpo (`bt_corpo`).
- Altura da placa até o topo da parte que afunda (`bt_h`).
- Se têm capa de silicone: o diâmetro da capa. Se tiverem, a capa pode sair pela tampa sem a tecla impressa.

**Outros**

- Espessura da placa perfurada dos botões (`placa_bt_e`).
