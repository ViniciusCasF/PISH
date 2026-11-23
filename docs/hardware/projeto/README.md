# Projeto de hardware (documento de entrega)

- `SoundWatch-Projeto-de-Hardware.pdf`: descrição do projeto de hardware, requisitos (microcontrolador, sensores, atuadores e componentes adicionais), diagrama em blocos e diagramas esquemáticos.
- `desenhos.py`: desenha o diagrama em blocos e os esquemáticos (matplotlib).
- `gerar_pdf.py`: monta o PDF (reportlab) a partir das imagens.

Para gerar de novo (pasta de saída à escolha):

```
python3 desenhos.py saida
python3 gerar_pdf.py saida saida/SoundWatch-Projeto-de-Hardware.pdf
```

`gerar_pdf.py` usa as imagens `blocos.png`, `esquematico.png`, `energia_a.png` e `energia_bc.png`. As duas últimas são recortadas, sem as margens em branco, da saída de `desenhos.py`.

Os pinos e componentes seguem a [documentação oficial do hardware](../README.md), que vale em caso de diferença.
