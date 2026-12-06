#!/usr/bin/env bash
# Gera os STL de cada peça (pasta stl/) e as imagens de prévia (pasta previa/).
# Uso: ./exportar.sh            (precisa do OpenSCAD no PATH)
#      ./exportar.sh so-stl     (não gera as imagens)
# Sem tela (servidor), as imagens precisam do xvfb-run.
set -euo pipefail
cd "$(dirname "$0")"
SCAD=soundwatch-caixa.scad
mkdir -p stl previa

for p in base tampa tecla botao_giratorio presilha_tela; do
  echo "STL: $p"
  openscad -D "peca=\"$p\"" -o "stl/$p.stl" "$SCAD"
done

[ "${1:-}" = "so-stl" ] && exit 0

XV=""
command -v xvfb-run >/dev/null && [ -z "${DISPLAY:-}" ] && XV="xvfb-run -a"
img() { # peça, câmera (rotação x,y,z e distância), arquivo
  echo "Imagem: $3"
  $XV openscad -D "peca=\"$1\"" --imgsize=1600,1200 --colorscheme=Tomorrow \
    --viewall --autocenter --projection=p --camera="$2" -o "previa/$3.png" "$SCAD"
}
img montagem        0,0,0,55,0,25,0   montagem
img montagem        0,0,0,65,0,235,0  lateral-usb-cartao
img explodida       0,0,0,62,0,210,0  explodida
img base            0,0,0,50,0,140,0  base
img tampa           0,0,0,40,0,30,0   tampa-por-baixo
img placa_impressao 0,0,0,45,0,20,0   placa-impressao
