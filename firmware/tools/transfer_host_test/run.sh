#!/usr/bin/env bash
# Testa no computador (Linux ou WSL) a lógica e a API da Parte 4, sem a placa.
# 1. test_lib: SHA-256, JSON, sessão, índice, envio com queda, nomes e remoções.
# 2. e2e.py: o api.c de verdade, num servidor HTTP de imitação, contra o
#    pish_client.py (o mesmo cliente que testa a pulseira).
# 3. Se o FastAPI estiver instalado, o mesmo e2e.py contra o simulador do app,
#    para conferir que os dois seguem o mesmo contrato (docs/10 §5.8).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
C="$HERE/../../components"
WORK="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$WORK"' EXIT
PY="${PYTHON:-python3}"
SRC="$C/transfer/sha256.c $C/transfer/tjson.c $C/transfer/library.c $C/transfer/session.c $C/storage/storage_tracks.c"
FLAGS="-std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-result -D_GNU_SOURCE -I$HERE/stubs -I$C/transfer -I$C/storage/include"

echo "== lógica (test_lib)"
gcc $FLAGS -DSTORAGE_MOUNT_POINT="\"$WORK/card_lib\"" "$HERE/test_lib.c" $SRC -o "$WORK/test_lib"
"$WORK/test_lib" | tail -1

echo "== API do firmware (api_host + pish_client)"
gcc $FLAGS -DSTORAGE_MOUNT_POINT="\"$WORK/card\"" "$HERE/api_host.c" "$HERE/httpd_shim.c" "$C/transfer/api.c" $SRC \
    -lpthread -o "$WORK/api_host"
run_e2e() {
    rm -rf "$WORK/card" "$WORK/musicas" && mkdir -p "$WORK/card/Antiga"
    printf 'ID3old' > "$WORK/card/Antiga/Velha - Faixa.mp3"
    "$@" > "$WORK/server.log" 2>&1 &
    local pid=$!
    sleep 2
    SOUNDWATCH_CARD="$WORK/card" SOUNDWATCH_WORK="$WORK" "$PY" "$HERE/e2e.py" | grep -v "^ok" || { tail -20 "$WORK/server.log"; exit 1; }
    kill $pid 2>/dev/null || true
    wait $pid 2>/dev/null || true
}
run_e2e "$WORK/api_host" 18080 123456

if "$PY" -c "import fastapi, uvicorn" 2>/dev/null; then
    echo "== simulador do app (device_sim.py), mesmo teste"
    run_e2e "$PY" "$HERE/../../../tools/device-sim/device_sim.py" --card "$WORK/card" --port 18080 --pairing-code 123456
else
    echo "(sem FastAPI: pulei a comparação com o simulador)"
fi
