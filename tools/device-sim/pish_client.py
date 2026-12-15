"""Cliente da API local do modo de download (docs/10 §5), em Python puro.

Serve para testar o dispositivo simulado e, depois, o firmware de verdade
(subparte 4.7 do docs/hardware/README.md: "testar do computador com um
script"). Faz o mesmo que o app: abre a sessão, envia MP3 em blocos com
retomada, lista e remove.

Exemplos:
    python pish_client.py --host 192.168.0.50:8080 --code 123456 info
    python pish_client.py --host 192.168.0.50:8080 --code 123456 send musicas/*.mp3 --playlist "Treino"
    python pish_client.py --host 192.168.0.50:8080 --code 123456 list
    python pish_client.py --host 192.168.0.50:8080 --code 123456 rm <item_id>
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
import json
import os
import secrets
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import quote


def pairing_key_from_code(code: str) -> bytes:
    return hashlib.sha256(f"soundwatch-pairing:{code}".encode()).digest()


def make_proof(key: bytes, *parts: str) -> str:
    return hmac.new(key, "".join(parts).encode(), hashlib.sha256).hexdigest()


class DeviceError(Exception):
    def __init__(self, status: int, body: dict | None, headers=None):
        self.status, self.body, self.headers = status, body or {}, headers or {}
        super().__init__(f"HTTP {status}: {self.body.get('message') or self.body}")


class PishClient:
    def __init__(self, host: str, code: str, client_id: str = "c-script", transport=None):
        self.base = f"http://{host}/api/v1"
        self.key = pairing_key_from_code(code)
        self.client_id = client_id
        self.token: str | None = None
        # transport(method, url, headers, body) -> (status, headers, bytes); trocável nos testes.
        self.transport = transport or _urllib_transport

    def _req(self, method: str, path: str, json_body=None, data: bytes | None = None, headers=None, auth=True):
        hdrs = dict(headers or {})
        if json_body is not None:
            data = json.dumps(json_body).encode()
            hdrs["Content-Type"] = "application/json"
        if auth and self.token:
            hdrs["Authorization"] = f"Bearer {self.token}"
        status, rhdrs, body = self.transport(method, self.base + path, hdrs, data)
        parsed = None
        if body:
            try:
                parsed = json.loads(body)
            except ValueError:
                parsed = None
        if status >= 400:
            raise DeviceError(status, parsed, rhdrs)
        return status, rhdrs, parsed

    # Sessão (§5.3) --------------------------------------------------------

    def info(self) -> dict:
        return self._req("GET", "/info", auth=False)[2]

    def open_session(self) -> None:
        _, _, ch = self._req("POST", "/session/challenge", auth=False)
        device_nonce = ch["device_nonce"]
        client_nonce = base64.urlsafe_b64encode(secrets.token_bytes(16)).rstrip(b"=").decode()
        body = {
            "client_id": self.client_id,
            "client_nonce": client_nonce,
            "device_nonce": device_nonce,
            "client_time": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "proof": make_proof(self.key, "app", device_nonce, client_nonce, self.client_id),
        }
        _, _, resp = self._req("POST", "/session", json_body=body, auth=False)
        expected = make_proof(self.key, "dev", client_nonce, device_nonce)
        if not hmac.compare_digest(expected, resp["device_proof"]):
            raise RuntimeError("O dispositivo não provou que é o seu SoundWatch (device_proof errado)")
        self.token = resp["token"]

    def close_session(self, stop_mode: bool = False) -> None:
        self._req("DELETE", "/session" + ("?stop_mode=true" if stop_mode else ""))
        self.token = None

    # Consultas ------------------------------------------------------------

    def state(self) -> dict:
        return self._req("GET", "/state")[2]

    def items(self) -> list[dict]:
        out, cursor = [], "0"
        while cursor is not None:
            page = self._req("GET", f"/items?cursor={cursor}&limit=200")[2]
            out += page["items"]
            cursor = page.get("next_cursor")
        return out

    def playlists(self) -> list[dict]:
        return self._req("GET", "/playlists")[2]["playlists"]

    def delete_item(self, item_id: str) -> None:
        self._req("DELETE", f"/items/{quote(item_id)}", headers={"X-Change-Id": secrets.token_hex(8)})

    def delete_playlist(self, name: str) -> None:
        self._req("DELETE", f"/playlists/{quote(name, safe='')}", headers={"X-Change-Id": secrets.token_hex(8)})

    # Envio retomável (§5.5) -----------------------------------------------

    def upload(self, path: Path, item_id: str, metadata: dict, retries: int = 5) -> dict:
        data = path.read_bytes()
        sha = hashlib.sha256(data).hexdigest()
        _, _, created = self._req(
            "POST",
            "/uploads",
            json_body={"kind": "media", "item_id": item_id, "size_bytes": len(data), "sha256": sha, "metadata": metadata},
            headers={"X-Change-Id": secrets.token_hex(8)},
        )
        if created.get("status") == "already_present":
            return created["item"]
        upload_id, offset, chunk = created["upload_id"], created["offset"], created["chunk_bytes"]
        failures = 0
        while offset < len(data):
            block = data[offset : offset + chunk]
            try:
                _, hdrs, _ = self._req(
                    "PATCH",
                    f"/uploads/{upload_id}",
                    data=block,
                    headers={"Upload-Offset": str(offset), "Content-Type": "application/offset+octet-stream"},
                )
                offset = int(_header(hdrs, "Upload-Offset"))
                failures = 0
            except (DeviceError, OSError) as exc:
                failures += 1
                if failures > retries or (isinstance(exc, DeviceError) and exc.status not in (409, 503)):
                    raise
                time.sleep(0.2 * failures)
                _, hdrs, _ = self._req("HEAD", f"/uploads/{upload_id}")
                offset = int(_header(hdrs, "Upload-Offset"))
        _, _, done = self._req("POST", f"/uploads/{upload_id}/complete")
        return done["item"]


def _header(headers, name: str) -> str:
    for k, v in headers.items():
        if k.lower() == name.lower():
            return v
    raise KeyError(name)


def _urllib_transport(method, url, headers, body):
    req = urllib.request.Request(url, data=body, method=method, headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=30) as resp:
            return resp.status, dict(resp.headers), resp.read()
    except urllib.error.HTTPError as err:
        return err.code, dict(err.headers), err.read()


def main() -> None:
    p = argparse.ArgumentParser(description="Cliente da API local do SoundWatch")
    p.add_argument("--host", required=True, help="IP:porta da pulseira (ou do simulador)")
    p.add_argument("--code", default=os.environ.get("SOUNDWATCH_PAIRING_CODE"), required=False)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("info")
    sub.add_parser("state")
    sub.add_parser("list")
    s = sub.add_parser("send")
    s.add_argument("files", nargs="+", type=Path)
    s.add_argument("--playlist", default="")
    r = sub.add_parser("rm")
    r.add_argument("item_ids", nargs="+")
    rp = sub.add_parser("rmplaylist")
    rp.add_argument("name")
    args = p.parse_args()

    client = PishClient(args.host, args.code or "")
    if args.cmd == "info":
        print(json.dumps(client.info(), ensure_ascii=False, indent=2))
        return
    if not args.code:
        p.error("--code (código de pareamento) é obrigatório para este comando")
    client.open_session()
    try:
        if args.cmd == "state":
            print(json.dumps(client.state(), ensure_ascii=False, indent=2))
        elif args.cmd == "list":
            for it in client.items():
                print(f"{it['item_id']:<26} {it['playlist'] or '(raiz)':<20} {it['path']}")
        elif args.cmd == "send":
            # Mede o tempo de cada envio: serve para estimar quanto demora uma playlist na pulseira.
            start_all, total = time.monotonic(), 0
            # No Windows, o terminal não expande "*.mp3": o script expande.
            files = []
            for f in args.files:
                files.extend(sorted(Path(f.anchor or ".").glob(str(f.relative_to(f.anchor)))) if "*" in str(f) else [f])
            for f in files:
                artist, _, title = f.stem.partition(" - ")
                if not title:
                    artist, title = "", f.stem
                item_id = "f-" + hashlib.sha256(f"{args.playlist}/{f.name}".encode()).hexdigest()[:24]
                start = time.monotonic()
                item = client.upload(f, item_id, {"title": title, "artist": artist, "playlist": args.playlist, "origin": "manual"})
                secs = max(time.monotonic() - start, 1e-6)
                size = f.stat().st_size
                total += size
                print(f"ok  {item['path']}  ({size / 1024:.0f} KB em {secs:.1f} s, {size / 1024 / secs:.0f} KB/s)")
            secs = max(time.monotonic() - start_all, 1e-6)
            print(f"total: {len(files)} arquivos, {total / 1024 / 1024:.1f} MB em {secs:.1f} s ({total / 1024 / secs:.0f} KB/s)")
        elif args.cmd == "rm":
            for item_id in args.item_ids:
                client.delete_item(item_id)
                print(f"removido {item_id}")
        elif args.cmd == "rmplaylist":
            client.delete_playlist(args.name)
            print(f"playlist removida: {args.name}")
    finally:
        client.close_session()


if __name__ == "__main__":
    main()
