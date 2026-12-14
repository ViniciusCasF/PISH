# Apresentação final do projeto

- `SoundWatch-Apresentacao.pdf`: os 6 slides da entrega (nome e time, Business Model Canvas, software, hardware, resultados com o link do vídeo, conclusão), para até 5 minutos.
- `slides.html`: o texto e o visual dos slides (mesmas cores das apresentações do time no Canva). `caixa.png` é a vista explodida da caixa 3D.
- `fonts/`: Josefin Sans e Open Sans (licença SIL Open Font).

Para gerar o PDF de novo, com o link do vídeo no slide 5 (precisa do Node e do Playwright com o Chromium):

```bash
node render.js "$PWD/slides.html" "$PWD/SoundWatch-Apresentacao.pdf" "" "https://youtu.be/..."
```

Sem o link, o slide 5 mostra "Cole aqui o link do YouTube".
