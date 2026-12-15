"""Dispositivo simulado do SoundWatch: imita a API local do modo de download.

Contrato: docs/10-interfaces-e-protocolos.md §5, com as regras do protótipo em
§5.8 (código de pareamento, formato das provas e pastas como playlists).
Serve para testar o app enquanto a Parte 4 do firmware (Wi-Fi) não existe.

O "cartão" é uma pasta do computador: cada subpasta é uma playlist, com
arquivos .mp3, como na pulseira. O índice do app fica em `.soundwatch/`.

Uso:
    python device_sim.py --card ./cartao --pairing-code 123456
"""

from __future__ import annotations

import argparse
import hashlib
import hmac
import json
import os
import re
import secrets
import shutil
import socket
import threading
import time
import unicodedata
from dataclasses import asdict, dataclass, field
from pathlib import Path
from urllib.parse import unquote

from fastapi import FastAPI, Request
from fastapi.responses import JSONResponse, Response

API_VERSION = 1
FIRMWARE = "sim-0.1.0"
DEFAULT_CHUNK = 256 * 1024
MAX_CHUNK = 1024 * 1024
MAX_FILE = 1024 * 1024 * 1024
CHALLENGE_TTL = 30
SESSION_IDLE_TTL = 15 * 60
META_DIR = ".soundwatch"
FAT_FORBIDDEN = re.compile(r'[\\/:*?"<>|\x00-\x1f]')


def pairing_key_from_code(code: str) -> bytes:
    """Chave de pareamento do protótipo, derivada do código mostrado na tela (§5.8)."""
    return hashlib.sha256(f"soundwatch-pairing:{code}".encode()).digest()


def make_proof(key: bytes, *parts: str) -> str:
    return hmac.new(key, "".join(parts).encode(), hashlib.sha256).hexdigest()


def safe_name(name: str, fallback: str, limit: int = 100) -> str:
    """Nome válido no FAT32: sem caracteres proibidos, sem ponto ou espaço no fim."""
    name = unicodedata.normalize("NFC", name)
    name = FAT_FORBIDDEN.sub("_", name).strip().strip(".").strip()
    name = name[:limit].rstrip(". ")
    if not name or name.startswith("."):
        return fallback
    return name


def error(status: int, code: str, message: str, headers: dict | None = None, **extra) -> JSONResponse:
    return JSONResponse({"code": code, "message": message, **extra}, status_code=status, headers=headers)


@dataclass
class Item:
    item_id: str
    path: str  # relativo ao cartão, com "/"
    playlist: str  # pasta (playlist); "" = raiz, só em "Todas as músicas"
    title: str
    artist: str
    size_bytes: int
    sha256: str | None
    origin: str  # "app" (enviada pelo app) ou "card" (copiada pelo computador)
    pinned: bool = False
    duration_ms: int | None = None
    source_id: str | None = None  # ID da faixa na fonte (ex.: Spotify)


@dataclass
class Upload:
    upload_id: str
    item_id: str
    size_bytes: int
    sha256: str
    metadata: dict
    offset: int = 0
    created_at: float = field(default_factory=time.time)


@dataclass
class Session:
    token: str
    client_id: str
    ip: str
    last_used: float = field(default_factory=time.time)


class DeviceState:
    def __init__(self, card: Path, pairing_code: str, capacity_bytes: int, fail_every: int = 0, chunk_delay_ms: int = 0):
        self.card = card.resolve()
        self.meta = self.card / META_DIR
        self.tmp = self.meta / "tmp"
        self.tmp.mkdir(parents=True, exist_ok=True)
        self.key = pairing_key_from_code(pairing_code)
        self.capacity = capacity_bytes
        self.fail_every = fail_every
        self.chunk_delay = chunk_delay_ms / 1000
        self.lock = threading.RLock()
        self.items: dict[str, Item] = {}
        self.uploads: dict[str, Upload] = {}
        self.challenges: dict[str, float] = {}
        self.session: Session | None = None
        self.failures: dict[str, int] = {}
        self.applied_version = 0
        self.patch_count = 0
        self._load()
        self.rescan()

    # Persistência --------------------------------------------------------

    def _load(self) -> None:
        index = self.meta / "index.json"
        if index.exists():
            data = json.loads(index.read_text(encoding="utf-8"))
            self.items = {i["item_id"]: Item(**i) for i in data.get("items", [])}
            self.applied_version = data.get("applied_version", 0)
        uploads = self.meta / "uploads.json"
        if uploads.exists():
            data = json.loads(uploads.read_text(encoding="utf-8"))
            self.uploads = {u["upload_id"]: Upload(**u) for u in data}

    def save(self) -> None:
        (self.meta / "index.json").write_text(
            json.dumps(
                {"applied_version": self.applied_version, "items": [asdict(i) for i in self.items.values()]},
                ensure_ascii=False,
                indent=1,
            ),
            encoding="utf-8",
        )
        (self.meta / "uploads.json").write_text(
            json.dumps([asdict(u) for u in self.uploads.values()], ensure_ascii=False, indent=1),
            encoding="utf-8",
        )

    def rescan(self) -> None:
        """Acerta o índice com o cartão: tira o que sumiu e indexa MP3 copiados pelo computador."""
        with self.lock:
            for item_id, item in list(self.items.items()):
                if not (self.card / item.path).exists():
                    del self.items[item_id]
            known = {i.path for i in self.items.values()}
            for mp3 in self.card.rglob("*.mp3"):
                rel = mp3.relative_to(self.card).as_posix()
                if rel.startswith(META_DIR + "/") or rel in known:
                    continue
                parts = rel.split("/")
                stem = mp3.stem
                artist, _, title = stem.partition(" - ")
                if not title:
                    artist, title = "", stem
                item_id = "c-" + hashlib.sha256(rel.encode()).hexdigest()[:16]
                self.items[item_id] = Item(
                    item_id=item_id,
                    path=rel,
                    playlist=parts[0] if len(parts) > 1 else "",
                    title=title,
                    artist=artist,
                    size_bytes=mp3.stat().st_size,
                    sha256=None,
                    origin="card",
                )
            self.save()

    # Espaço --------------------------------------------------------------

    def used_bytes(self) -> int:
        files = sum(i.size_bytes for i in self.items.values())
        reserved = sum(u.size_bytes for u in self.uploads.values())
        return files + reserved

    def free_bytes(self) -> int:
        return max(0, self.capacity - self.used_bytes())


def create_app(state: DeviceState) -> FastAPI:
    app = FastAPI(title="SoundWatch simulado", version=FIRMWARE)
    app.state.device = state

    def client_ip(request: Request) -> str:
        return request.client.host if request.client else "?"

    def check_session(request: Request) -> JSONResponse | None:
        auth = request.headers.get("authorization", "")
        sess = state.session
        now = time.time()
        if sess and now - sess.last_used > SESSION_IDLE_TTL:
            state.session = sess = None
        if not sess or not auth.startswith("Bearer ") or not hmac.compare_digest(auth[7:], sess.token):
            return error(401, "unauthorized", "Sem sessão ou token expirado")
        if sess.ip != client_ip(request):
            return error(401, "unauthorized", "IP diferente do da sessão")
        sess.last_used = now
        return None

    def item_json(item: Item) -> dict:
        return asdict(item)

    # Sem sessão -----------------------------------------------------------

    @app.get("/api/v1/info")
    def info():
        return {
            "model": "SoundWatch (simulado)",
            "device_id": "7F3A",
            "api": API_VERSION,
            "tls": False,
            "firmware": FIRMWARE,
            "pairing": "code",
        }

    @app.post("/api/v1/session/challenge")
    def challenge():
        now = time.time()
        with state.lock:
            state.challenges = {n: t for n, t in state.challenges.items() if t > now}
            nonce = secrets.token_urlsafe(16)
            state.challenges[nonce] = now + CHALLENGE_TTL
        return {"device_nonce": nonce, "expires_in": CHALLENGE_TTL}

    @app.post("/api/v1/session")
    async def open_session(request: Request):
        ip = client_ip(request)
        fails = state.failures.get(ip, 0)
        if fails >= 3:
            wait = min(60, 2 ** (fails - 3))
            last = state.failures.get(ip + ":t", 0)
            if time.time() - last < wait:
                return error(429, "rate_limited", "Muitas tentativas; espere", {"Retry-After": str(wait)})
        try:
            body = await request.json()
            client_id = str(body["client_id"])
            client_nonce = str(body["client_nonce"])
            device_nonce = str(body["device_nonce"])
            proof = str(body["proof"])
        except Exception:
            return error(400, "bad_request", "Corpo inválido")
        with state.lock:
            expiry = state.challenges.pop(device_nonce, None)
            if expiry is None or expiry < time.time():
                return error(401, "unauthorized", "Desafio inexistente ou expirado")
            expected = make_proof(state.key, "app", device_nonce, client_nonce, client_id)
            if not hmac.compare_digest(expected, proof.lower()):
                state.failures[ip] = fails + 1
                state.failures[ip + ":t"] = time.time()
                return error(401, "unauthorized", "Prova inválida: confira o código de pareamento")
            state.failures.pop(ip, None)
            current = state.session
            if (
                current
                and time.time() - current.last_used <= SESSION_IDLE_TTL
                and current.client_id != client_id
            ):
                return error(423, "locked", "Já existe outra sessão ativa")
            state.session = Session(token=secrets.token_hex(16), client_id=client_id, ip=ip)
            if body.get("client_time"):
                print(f"[sim] relógio acertado pelo app: {body['client_time']}")
            return {
                "token": state.session.token,
                "expires_in": SESSION_IDLE_TTL,
                "device_proof": make_proof(state.key, "dev", client_nonce, device_nonce),
            }

    # Com sessão -----------------------------------------------------------

    @app.delete("/api/v1/session")
    def close_session(request: Request, stop_mode: bool = False):
        if (err := check_session(request)) is not None:
            return err
        state.session = None
        if stop_mode:
            print("[sim] modo de download encerrado pelo app (a pulseira desligaria o Wi-Fi)")
        return Response(status_code=204)

    @app.get("/api/v1/state")
    def get_state(request: Request):
        if (err := check_session(request)) is not None:
            return err
        state.rescan()
        playlists = {i.playlist for i in state.items.values() if i.playlist}
        return {
            "api": API_VERSION,
            "firmware": FIRMWARE,
            "applied_version": state.applied_version,
            "items_count": len(state.items),
            "playlists_count": len(playlists),
            "storage": {
                "total_bytes": state.capacity,
                "used_bytes": state.used_bytes(),
                "free_bytes": state.free_bytes(),
            },
            "battery": None,  # Parte 6
            "charging": None,
            "local_changes": [],
            "uploads": [
                {"upload_id": u.upload_id, "item_id": u.item_id, "offset": u.offset, "size_bytes": u.size_bytes}
                for u in state.uploads.values()
            ],
        }

    @app.get("/api/v1/items")
    def list_items(request: Request, cursor: str = "0", limit: int = 50):
        if (err := check_session(request)) is not None:
            return err
        try:
            start = max(0, int(cursor or "0"))
        except ValueError:
            return error(400, "bad_request", "cursor inválido")
        limit = max(1, min(limit, 200))
        items = sorted(state.items.values(), key=lambda i: (i.playlist.lower(), i.path.lower()))
        page = items[start : start + limit]
        nxt = str(start + limit) if start + limit < len(items) else None
        return {"items": [item_json(i) for i in page], "next_cursor": nxt, "total": len(items)}

    @app.delete("/api/v1/items/{item_id}")
    def delete_item(request: Request, item_id: str):
        if (err := check_session(request)) is not None:
            return err
        with state.lock:
            item = state.items.pop(item_id, None)
            if item:
                path = state.card / item.path
                if path.exists():
                    path.unlink()
                folder = path.parent
                if folder != state.card and folder.exists() and not any(folder.iterdir()):
                    folder.rmdir()  # playlist vazia some
                state.save()
        return Response(status_code=204)  # idempotente

    @app.patch("/api/v1/items/{item_id}")
    async def patch_item(request: Request, item_id: str):
        if (err := check_session(request)) is not None:
            return err
        item = state.items.get(item_id)
        if not item:
            return error(404, "not_found", "Item inexistente")
        body = await request.json()
        if "pinned" in body:
            item.pinned = bool(body["pinned"])
        state.save()
        return item_json(item)

    @app.get("/api/v1/playlists")
    def list_playlists(request: Request):
        if (err := check_session(request)) is not None:
            return err
        groups: dict[str, list[Item]] = {}
        for item in state.items.values():
            if item.playlist:
                groups.setdefault(item.playlist, []).append(item)
        return {
            "playlists": [
                {
                    "playlist_id": name,
                    "name": name,
                    "item_count": len(items),
                    "size_bytes": sum(i.size_bytes for i in items),
                }
                for name, items in sorted(groups.items(), key=lambda kv: kv[0].lower())
            ]
        }

    @app.delete("/api/v1/playlists/{playlist_id:path}")
    def delete_playlist(request: Request, playlist_id: str):
        if (err := check_session(request)) is not None:
            return err
        name = unquote(playlist_id)
        if not name or "/" in name or name.startswith("."):
            return error(400, "bad_request", "Playlist inválida")
        with state.lock:
            for item_id, item in list(state.items.items()):
                if item.playlist == name:
                    del state.items[item_id]
            folder = state.card / name
            if folder.is_dir():
                shutil.rmtree(folder)
            state.save()
        return Response(status_code=204)

    @app.put("/api/v1/playlists/{playlist_id:path}")
    def put_playlist(request: Request, playlist_id: str):
        if (err := check_session(request)) is not None:
            return err
        return error(501, "not_implemented", "No protótipo, a playlist é a pasta; envie e remova as músicas")

    # Envio retomável ------------------------------------------------------

    @app.post("/api/v1/uploads")
    async def create_upload(request: Request):
        if (err := check_session(request)) is not None:
            return err
        try:
            body = await request.json()
            kind = body.get("kind", "media")
            item_id = str(body["item_id"])
            size = int(body["size_bytes"])
            sha = str(body["sha256"]).lower()
            metadata = dict(body.get("metadata") or {})
        except Exception:
            return error(400, "bad_request", "Corpo inválido")
        if kind != "media":
            return error(415, "unsupported", "No simulador, só kind=media")
        if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", item_id) or not re.fullmatch(r"[0-9a-f]{64}", sha):
            return error(400, "bad_request", "item_id ou sha256 inválido")
        if size <= 0 or size > MAX_FILE:
            return error(413, "too_large", "Arquivo acima do limite de 1 GiB")
        with state.lock:
            existing = state.items.get(item_id)
            if existing and existing.sha256 == sha:
                return JSONResponse({"status": "already_present", "item": item_json(existing)}, status_code=200)
            for up in state.uploads.values():
                if up.item_id == item_id and up.sha256 == sha:
                    return JSONResponse(
                        {"status": "resuming", "upload_id": up.upload_id, "offset": up.offset, "chunk_bytes": DEFAULT_CHUNK},
                        status_code=200,
                    )
            if size > state.free_bytes():
                return error(507, "insufficient_storage", "Sem espaço no cartão")
            up = Upload(upload_id="u-" + secrets.token_hex(6), item_id=item_id, size_bytes=size, sha256=sha, metadata=metadata)
            state.uploads[up.upload_id] = up
            (state.tmp / f"{up.upload_id}.part").write_bytes(b"")
            state.save()
        return JSONResponse(
            {"status": "created", "upload_id": up.upload_id, "offset": 0, "chunk_bytes": DEFAULT_CHUNK},
            status_code=201,
        )

    @app.head("/api/v1/uploads/{upload_id}")
    def head_upload(request: Request, upload_id: str):
        if (err := check_session(request)) is not None:
            return Response(status_code=err.status_code)
        up = state.uploads.get(upload_id)
        if not up:
            return Response(status_code=404)
        return Response(status_code=200, headers={"Upload-Offset": str(up.offset), "Upload-Length": str(up.size_bytes)})

    @app.patch("/api/v1/uploads/{upload_id}")
    async def patch_upload(request: Request, upload_id: str):
        if (err := check_session(request)) is not None:
            return err
        up = state.uploads.get(upload_id)
        if not up:
            return error(404, "not_found", "Envio inexistente")
        if request.headers.get("content-type", "").split(";")[0].strip() != "application/offset+octet-stream":
            return error(400, "bad_request", "Content-Type deve ser application/offset+octet-stream")
        try:
            offset = int(request.headers["upload-offset"])
        except (KeyError, ValueError):
            return error(400, "bad_request", "Falta o cabeçalho Upload-Offset")
        if offset != up.offset:
            return error(409, "offset_mismatch", "Upload-Offset diferente do esperado", {"Upload-Offset": str(up.offset)}, offset=up.offset)
        data = await request.body()
        if len(data) > MAX_CHUNK:
            return error(413, "too_large", "Bloco acima de 1 MiB")
        if offset + len(data) > up.size_bytes:
            return error(413, "too_large", "O bloco passa do tamanho declarado")
        if offset == 0 and not is_audio(data):
            return error(415, "unsupported", "Formato não suportado (esperado MP3)")
        if state.chunk_delay:
            time.sleep(state.chunk_delay)
        state.patch_count += 1
        part = state.tmp / f"{upload_id}.part"
        with state.lock:
            if state.fail_every and state.patch_count % state.fail_every == 0 and len(data) > 1:
                # Simula uma queda: grava só metade do bloco e responde "ocupado".
                half = len(data) // 2
                with part.open("ab") as fh:
                    fh.write(data[:half])
                up.offset += half
                state.save()
                print(f"[sim] queda simulada em {upload_id} (offset {up.offset})")
                return error(503, "busy", "Queda simulada; pergunte o offset e continue", {"Retry-After": "1"})
            with part.open("ab") as fh:
                fh.write(data)
            up.offset += len(data)
            state.save()
        return Response(status_code=204, headers={"Upload-Offset": str(up.offset)})

    @app.post("/api/v1/uploads/{upload_id}/complete")
    def complete_upload(request: Request, upload_id: str):
        if (err := check_session(request)) is not None:
            return err
        with state.lock:
            up = state.uploads.get(upload_id)
            if not up:
                return error(404, "not_found", "Envio inexistente")
            if up.offset != up.size_bytes:
                return error(409, "offset_mismatch", "Envio incompleto", offset=up.offset)
            part = state.tmp / f"{upload_id}.part"
            digest = hashlib.sha256(part.read_bytes()).hexdigest()
            if digest != up.sha256:
                part.unlink(missing_ok=True)
                del state.uploads[upload_id]
                state.save()
                return error(422, "hash_mismatch", "SHA-256 não confere; envie o arquivo de novo")
            md = up.metadata
            playlist = safe_name(str(md.get("playlist") or ""), "", 80)
            title = str(md.get("title") or "Sem título")
            artist = str(md.get("artist") or "")
            base = safe_name(f"{artist} - {title}" if artist else title, up.item_id, 120)
            folder = state.card / playlist if playlist else state.card
            folder.mkdir(parents=True, exist_ok=True)
            # Mesmo item_id já presente (com outro conteúdo): substitui o arquivo.
            old = state.items.pop(up.item_id, None)
            if old and (state.card / old.path).exists():
                (state.card / old.path).unlink()
            target = folder / f"{base}.mp3"
            n = 2
            while target.exists():
                target = folder / f"{base} ({n}).mp3"
                n += 1
            shutil.move(str(part), target)
            item = Item(
                item_id=up.item_id,
                path=target.relative_to(state.card).as_posix(),
                playlist=playlist,
                title=title,
                artist=artist,
                size_bytes=up.size_bytes,
                sha256=up.sha256,
                origin="app",
                pinned=bool(md.get("pinned", False)),
                duration_ms=md.get("duration_ms"),
                source_id=md.get("source_id"),
            )
            state.items[item.item_id] = item
            del state.uploads[upload_id]
            state.save()
            print(f"[sim] recebida: {item.path}")
        return JSONResponse({"item": item_json(item)}, status_code=201)

    @app.delete("/api/v1/uploads/{upload_id}")
    def cancel_upload(request: Request, upload_id: str):
        if (err := check_session(request)) is not None:
            return err
        with state.lock:
            if state.uploads.pop(upload_id, None):
                (state.tmp / f"{upload_id}.part").unlink(missing_ok=True)
                state.save()
        return Response(status_code=204)

    # Restante do §5.4 (mínimo, para o app não quebrar) --------------------

    @app.post("/api/v1/sync/commit")
    async def sync_commit(request: Request):
        if (err := check_session(request)) is not None:
            return err
        body = await request.json()
        state.applied_version = int(body.get("version", state.applied_version))
        state.save()
        return {"applied_version": state.applied_version}

    @app.get("/api/v1/events")
    def events(request: Request, after_seq: int = 0, limit: int = 100):
        if (err := check_session(request)) is not None:
            return err
        return {"events": [], "next_seq": after_seq}

    @app.post("/api/v1/events/ack")
    def events_ack(request: Request):
        if (err := check_session(request)) is not None:
            return err
        return Response(status_code=204)

    @app.put("/api/v1/settings")
    def put_settings(request: Request):
        if (err := check_session(request)) is not None:
            return err
        return Response(status_code=204)

    @app.post("/api/v1/firmware/install")
    def firmware_install(request: Request):
        if (err := check_session(request)) is not None:
            return err
        return error(501, "not_implemented", "O simulador não instala firmware")

    return app


def is_audio(data: bytes) -> bool:
    """Confere os primeiros bytes: ID3, quadro MPEG (FF Ex/Fx) ou AAC em ADTS/M4A."""
    if data[:3] == b"ID3":
        return True
    if len(data) >= 2 and data[0] == 0xFF and (data[1] & 0xE0) == 0xE0:
        return True
    return len(data) >= 8 and data[4:8] == b"ftyp"


def local_ip() -> str:
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))
            return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"


def main() -> None:
    import uvicorn

    parser = argparse.ArgumentParser(description="Pulseira SoundWatch simulada (API local do modo de download)")
    parser.add_argument("--card", default="cartao", help="pasta que faz o papel do cartão microSD")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--pairing-code", default=os.environ.get("SOUNDWATCH_PAIRING_CODE"), help="código de pareamento (padrão: 6 dígitos aleatórios)")
    parser.add_argument("--capacity-mb", type=int, default=15000, help="tamanho do cartão simulado")
    parser.add_argument("--fail-every", type=int, default=0, help="simula uma queda a cada N blocos (teste de retomada)")
    parser.add_argument("--chunk-delay-ms", type=int, default=0, help="atraso por bloco, para ver o progresso")
    args = parser.parse_args()

    code = args.pairing_code or f"{secrets.randbelow(10**6):06d}"
    state = DeviceState(Path(args.card), code, args.capacity_mb * 1024 * 1024, args.fail_every, args.chunk_delay_ms)
    print("SoundWatch simulado")
    print(f"  cartão: {state.card}  ({len(state.items)} músicas)")
    print(f"  endereço para o app: {local_ip()}:{args.port}")
    print(f"  código de pareamento: {code}")
    uvicorn.run(create_app(state), host=args.host, port=args.port)


if __name__ == "__main__":
    main()
