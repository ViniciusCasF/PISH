"""Teste de ponta a ponta da API local: roda com o api_host (firmware) ou com o
device_sim.py (simulador), pelo mesmo pish_client.py do app. Use o run.sh."""
import hashlib, json, os, socket, sys, time
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "device-sim"))
from pish_client import PishClient, DeviceError
H = os.environ.get("SOUNDWATCH_HOST", "127.0.0.1:18080")
CARD = Path(os.environ.get("SOUNDWATCH_CARD", "card"))
WORK = Path(os.environ.get("SOUNDWATCH_WORK", "."))
ok = lambda c, m: print(("ok   " if c else "FALHOU ") + m) or (c or sys.exit(1))

c = PishClient(H, "123456")
info = c.info(); ok(info["api"] == 1 and info["pairing"] == "code", f"info {info}")
# código errado: 401, e depois de 3 erros, 429
bad = PishClient(H, "000000", client_id="c-bad")
codes = []
for _ in range(4):
    try: bad.open_session()
    except DeviceError as e: codes.append(e.status)
ok(codes == [401, 401, 401, 429], f"código errado: {codes}")
time.sleep(1.2); c.open_session(); ok(True, "sessão aberta (device_proof conferida pelo cliente)")
# outro celular com sessão ativa: 423
other = PishClient(H, "123456", client_id="c-outro")
try: other.open_session(); ok(False, "423")
except DeviceError as e: ok(e.status == 423, f"outro celular: {e.status}")

d = WORK / "musicas"; d.mkdir(exist_ok=True)
files = []
for i in range(5):
    p = d / f"Banda {i} - Música Ação {i}.mp3"
    data = b"ID3" + os.urandom(300_000 + i * 50_000)
    p.write_bytes(data); files.append(p)
t0 = time.time(); total = 0
for p in files:
    artist, _, title = p.stem.partition(" - ")
    item = c.upload(p, "f-" + hashlib.sha256(p.name.encode()).hexdigest()[:24], {"title": title, "artist": artist, "playlist": "Treino: Pesado", "duration_ms": 1234})
    total += p.stat().st_size
    ok(item["path"] == f"Treino_ Pesado/{p.stem}.mp3" and item["sha256"] == hashlib.sha256(p.read_bytes()).hexdigest(), f"enviada {item['path']}")
print(f"     {total/1024:.0f} KB em {time.time()-t0:.2f} s (no computador; não vale para o ESP32)")
# mesmo arquivo de novo: already_present
st, _, body = c._req("POST", "/uploads", json_body={"kind": "media", "item_id": "f-" + hashlib.sha256(files[0].name.encode()).hexdigest()[:24], "size_bytes": files[0].stat().st_size, "sha256": hashlib.sha256(files[0].read_bytes()).hexdigest(), "metadata": {}})
ok(body["status"] == "already_present", "already_present")

# queda no meio de um bloco: manda só parte do corpo e fecha a conexão
data = b"ID3" + os.urandom(600_000); sha = hashlib.sha256(data).hexdigest()
_, _, cr = c._req("POST", "/uploads", json_body={"kind": "media", "item_id": "f-queda", "size_bytes": len(data), "sha256": sha, "metadata": {"title": "Queda", "playlist": "Treino: Pesado"}})
uid = cr["upload_id"]
s = socket.create_connection(("127.0.0.1", 18080))
req = (f"PATCH /api/v1/uploads/{uid} HTTP/1.1\r\nHost: x\r\nAuthorization: Bearer {c.token}\r\nUpload-Offset: 0\r\n"
       f"Content-Type: application/offset+octet-stream\r\nContent-Length: 262144\r\n\r\n").encode()
s.sendall(req + data[:100_000]); time.sleep(0.3); s.close(); time.sleep(0.3)
_, hdrs, _ = c._req("HEAD", f"/uploads/{uid}")
off = int({k.lower(): v for k, v in hdrs.items()}["upload-offset"])
ok(off in (0, 100_000), f"depois da queda, o offset salvo é {off}")
# offset errado: 409 com o certo
try: c._req("PATCH", f"/uploads/{uid}", data=data[:10], headers={"Upload-Offset": str(off + 1), "Content-Type": "application/offset+octet-stream"}); ok(False, "409")
except DeviceError as e: ok(e.status == 409 and e.body["offset"] == off, f"offset errado: {e.status} {e.body}")
p = d / "queda.mp3"; p.write_bytes(data)
item = c.upload(p, "f-queda", {"title": "Queda", "playlist": "Treino: Pesado"})  # retoma ("resuming")
ok(item["sha256"] == sha and (CARD / item["path"]).read_bytes() == data, "retomado e conferido depois da queda")
# hash errado
data2 = b"ID3" + os.urandom(1000)
_, _, cr = c._req("POST", "/uploads", json_body={"kind": "media", "item_id": "f-hash", "size_bytes": len(data2), "sha256": "0" * 64, "metadata": {}})
c._req("PATCH", f"/uploads/{cr['upload_id']}", data=data2, headers={"Upload-Offset": "0", "Content-Type": "application/offset+octet-stream"})
try: c._req("POST", f"/uploads/{cr['upload_id']}/complete"); ok(False, "422")
except DeviceError as e: ok(e.status == 422 and e.body["code"] == "hash_mismatch", "hash errado: 422")
# formato errado
_, _, cr = c._req("POST", "/uploads", json_body={"kind": "media", "item_id": "f-txt", "size_bytes": 5, "sha256": hashlib.sha256(b"hello").hexdigest(), "metadata": {}})
try: c._req("PATCH", f"/uploads/{cr['upload_id']}", data=b"hello", headers={"Upload-Offset": "0", "Content-Type": "application/offset+octet-stream"}); ok(False, "415")
except DeviceError as e: ok(e.status == 415, "formato errado: 415")
c._req("DELETE", f"/uploads/{cr['upload_id']}")
# sem espaço
try: c._req("POST", "/uploads", json_body={"kind": "media", "item_id": "f-big", "size_bytes": 1024**3, "sha256": "1"*64, "metadata": {}}); ok(True, "1 GiB cabe no cartão falso")
except DeviceError as e: ok(False, str(e.status))

items = c.items(); ok(len(items) == 7, f"{len(items)} itens: " + ", ".join(i["path"] for i in items))
card = [i for i in items if i["origin"] == "card"]; ok(len(card) == 1 and card[0]["artist"] == "Velha" and card[0]["sha256"] is None, "MP3 copiado pelo computador aparece")
pls = c.playlists(); ok({p["name"]: p["item_count"] for p in pls} == {"Antiga": 1, "Treino_ Pesado": 6}, f"playlists {pls}")
st = c.state(); ok(st["items_count"] == 7 and st["playlists_count"] == 2 and len(st["uploads"]) == 1, f"state: {json.dumps(st)[:160]}")
# paginação
_, _, pg = c._req("GET", "/items?limit=3"); ok(len(pg["items"]) == 3 and pg["next_cursor"] == "3" and pg["total"] == 7, "página 1")
_, _, pg = c._req("GET", "/items?limit=3&cursor=6"); ok(len(pg["items"]) == 1 and pg["next_cursor"] is None, "última página")
_, _, it = c._req("PATCH", f"/items/{card[0]['item_id']}", json_body={"pinned": True}); ok(it["pinned"] is True, "fixar")
c.delete_item(items[-1]["item_id"]); c.delete_item(items[-1]["item_id"]); ok(len(c.items()) == 6, "remover (idempotente)")
c.delete_playlist("Treino_ Pesado"); ok([i["playlist"] for i in c.items()] == ["Antiga"] and not (CARD / "Treino_ Pesado").exists(), "remover playlist")
try: c._req("DELETE", "/playlists/..%2Fx"); ok(False, "400")
except DeviceError as e: ok(e.status == 400, "playlist inválida: 400")
_, _, sc = c._req("POST", "/sync/commit", json_body={"version": 9}); ok(sc["applied_version"] == 9, "sync/commit")
c.close_session(stop_mode=True)
try: c.state(); ok(False, "401")
except DeviceError as e: ok(e.status == 401, "depois de fechar: 401")
print("TUDO CERTO")
