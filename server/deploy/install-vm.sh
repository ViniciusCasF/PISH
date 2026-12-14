#!/usr/bin/env bash
# Instala o servidor de áudio do SoundWatch numa VM Debian 12 (ex.: e2-micro do Google Cloud).
# Uso, na pasta onde o pacote foi extraído:  sudo bash deploy/install-vm.sh
# Pode rodar de novo para atualizar o código: mantém o token e as músicas baixadas.
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
  echo "Rode com sudo: sudo bash deploy/install-vm.sh" >&2
  exit 1
fi

SRC="$(cd "$(dirname "$0")/.." && pwd)"
APP=/opt/soundwatch
DATA=/var/lib/soundwatch
ENV_FILE=/etc/soundwatch.env
PORT=8700

if [ ! -d "$SRC/soundwatch_server" ] || [ ! -f "$SRC/requirements.txt" ]; then
  echo "Não achei soundwatch_server/ e requirements.txt em $SRC" >&2
  exit 1
fi

echo "== Pacotes do sistema (Python, ffmpeg)"
apt-get update -q
apt-get install -y -q python3-venv ffmpeg

echo "== Swap de 1 GB (a e2-micro tem só 1 GB de RAM)"
if ! swapon --show | grep -q /swapfile; then
  if [ ! -f /swapfile ]; then
    fallocate -l 1G /swapfile && chmod 600 /swapfile && mkswap /swapfile
  fi
  swapon /swapfile
  grep -q '^/swapfile ' /etc/fstab || echo '/swapfile none swap sw 0 0' >> /etc/fstab
fi

echo "== Usuário e pastas"
id soundwatch >/dev/null 2>&1 || useradd --system --home-dir "$DATA" --shell /usr/sbin/nologin soundwatch
mkdir -p "$APP" "$DATA"
rm -rf "$APP/soundwatch_server"
cp -r "$SRC/soundwatch_server" "$SRC/requirements.txt" "$APP/"
find "$APP" -name __pycache__ -prune -exec rm -rf {} +
chown -R soundwatch:soundwatch "$DATA"

echo "== Ambiente Python e spotDL (alguns minutos na e2-micro)"
[ -x "$APP/venv/bin/python" ] || python3 -m venv "$APP/venv"
"$APP/venv/bin/pip" install -q --upgrade pip
"$APP/venv/bin/pip" install -q -r "$APP/requirements.txt"

echo "== Deno para o yt-dlp (desafio em JavaScript do YouTube)"
if [ ! -x "$DATA/.config/spotdl/deno" ]; then
  sudo -u soundwatch HOME="$DATA" "$APP/venv/bin/spotdl" --download-deno
fi

echo "== Configuração e token"
if [ ! -f "$ENV_FILE" ]; then
  TOKEN="$(python3 -c 'import secrets; print(secrets.token_urlsafe(24))')"
  cat > "$ENV_FILE" <<CONF
AUDIO_PROVIDER=spotdl
SOUNDWATCH_DATA_DIR=$DATA
SOUNDWATCH_TOKEN=$TOKEN
HOME=$DATA
PATH=$DATA/.config/spotdl:$APP/venv/bin:/usr/local/bin:/usr/bin:/bin
CONF
  chmod 600 "$ENV_FILE"
fi

echo "== Serviço (sobe sozinho quando a VM liga)"
cat > /etc/systemd/system/soundwatch.service <<UNIT
[Unit]
Description=Servidor de áudio do SoundWatch (spotDL)
After=network-online.target
Wants=network-online.target

[Service]
User=soundwatch
Group=soundwatch
WorkingDirectory=$APP
EnvironmentFile=$ENV_FILE
ExecStart=$APP/venv/bin/python -m soundwatch_server --host 0.0.0.0 --port $PORT
Restart=on-failure
RestartSec=5
NoNewPrivileges=true
ProtectSystem=full
ProtectHome=true
ReadWritePaths=$DATA /tmp

[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable soundwatch >/dev/null
systemctl restart soundwatch

sleep 3
IP="$(curl -s -H 'Metadata-Flavor: Google' http://metadata.google.internal/computeMetadata/v1/instance/network-interfaces/0/access-configs/0/external-ip || true)"
echo
if curl -sf "http://127.0.0.1:$PORT/api/v1/health" >/dev/null; then
  echo "Servidor no ar."
else
  echo "O servidor não respondeu. Veja: sudo journalctl -u soundwatch -n 50"
fi
echo "No app (Ajustes > Servidor de áudio):"
echo "  Endereço: http://${IP:-<IP-externo-da-VM>}:$PORT"
echo "  Token:    $(grep '^SOUNDWATCH_TOKEN=' "$ENV_FILE" | cut -d= -f2-)"
echo "Lembre de liberar a porta $PORT no firewall do Google Cloud (server/deploy/README.md)."
