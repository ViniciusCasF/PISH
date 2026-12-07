#!/usr/bin/env bash
# Gera os STL de cada peça (pasta stl/) e as imagens de prévia (pasta previa/).
# Uso: ./exportar.sh            (precisa do OpenSCAD no PATH)
#      ./exportar.sh so-stl     (não gera as imagens)
# Sem tela (servidor), as imagens precisam do xvfb-run.
set -euo pipefail
cd "$(dirname "$0")"
SCAD=soundwatch-caixa.scad
mkdir -p stl previa

for p in base tampa moldura anel pinhao pinhao_folgado suporte_botoes pino tecla_lateral presilha_tela; do
  echo "STL: $p"
  openscad -D "peca=\"$p\"" -o "stl/$p.stl" "$SCAD"
done
# peças pequenas de ajuste: pinos e teclas laterais 0,5 e 1,0 mm mais curtos e mais longos
for a in curto1:-1.0 curto:-0.5 longo:0.5 longo1:1.0; do
  n=${a%%:*}; v=${a#*:}
  echo "STL: pino_$n, tecla_lateral_$n"
  openscad -D 'peca="pino"' -D "pino_ajuste=$v" -o "stl/pino_$n.stl" "$SCAD"
  openscad -D 'peca="tecla_lateral"' -D "lat_ajuste=$v" -o "stl/tecla_lateral_$n.stl" "$SCAD"
done

# planta da placa principal em SVG (1:1, em mm), para desenhar a placa no KiCad
openscad -D 'peca="planta_placa"' -o "../pcb/planta-placa-principal.svg" "$SCAD"

[ "${1:-}" = "so-stl" ] && exit 0

XV=""
command -v xvfb-run >/dev/null && [ -z "${DISPLAY:-}" ] && XV="xvfb-run -a"
# img peça câmera arquivo: câmera = rotação x,y,z e distância (a peça é enquadrada inteira)
img() {
  echo "Imagem: $3"
  $XV openscad -D "peca=\"$1\"" --imgsize=1600,1200 --colorscheme=Tomorrow \
    --viewall --autocenter --projection=p --camera="$2" -o "previa/$3.png" "$SCAD"
}
img montagem        0,0,0,55,0,25,0   montagem
img montagem        0,0,0,65,0,235,0  lateral-usb-cartao
img corte           0,0,0,75,0,75,0   corte
img engrenagens     0,0,0,0,0,0,0     engrenagens
img explodida       0,0,0,62,0,210,0  explodida
img suporte_botoes  0,0,0,45,0,20,0   suporte-botoes
img base            0,0,0,50,0,140,0  base
img tampa           0,0,0,40,0,30,0   tampa-por-baixo
img placa_impressao 0,0,0,45,0,20,0   placa-impressao
img planta_placa    0,0,0,0,0,0,0     planta-placa-principal
