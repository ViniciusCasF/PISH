# Relatório final do projeto

- `SoundWatch-Relatorio-Final.pdf`: o relatório da entrega final (introdução, Business Model Canvas, projeto do software da Sprint 2, projeto do hardware da Sprint 3, desenvolvimento, resultados, conclusão e bibliografia), com o link do código-fonte nas referências.
- `relatorio.html`: o texto do relatório. As figuras ficam em `imagens/`:
  - `blocos.png`: diagrama em blocos, gerado por `docs/hardware/projeto/desenhos.py`, com os textos atualizados;
  - `esquema-1.png`: o esquema do KiCad (`docs/hardware/pcb/soundwatch-esquema.pdf`);
  - `placa.png`: a placa (`docs/hardware/pcb/impressao/3-montagem.png`);
  - `caixa-*.png`: a caixa 3D (`docs/hardware/caixa-3d/previa/`);
  - `bd.png`: o banco de dados (`docs/banco-de-dados/`).

Para gerar o PDF de novo (precisa do Node e do Playwright com o Chromium):

```bash
node render.js "$PWD/relatorio.html" "$PWD/SoundWatch-Relatorio-Final.pdf"
```
