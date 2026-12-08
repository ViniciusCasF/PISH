"""`python -m soundwatch_server`: sobe o servidor em 0.0.0.0:8700 (acessível pela rede local)."""

from __future__ import annotations

import argparse
import socket

import uvicorn

from .main import create_app


def _local_ip() -> str:
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))  # não envia nada; só escolhe a interface
            return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"


def main() -> None:
    parser = argparse.ArgumentParser(description="Servidor de áudio do SoundWatch")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8700)
    args = parser.parse_args()
    print(f"No app, use o endereço do servidor: http://{_local_ip()}:{args.port}")
    uvicorn.run(create_app(), host=args.host, port=args.port)


if __name__ == "__main__":
    main()
