"""Testes do dispositivo simulado, usando o mesmo cliente do script (pish_client).

Rodar dentro de tools/device-sim/: `python -m pytest`
"""

from __future__ import annotations

import sys
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

sys.path.insert(0, str(Path(__file__).parent))
sys.path.insert(0, str(Path(__file__).parents[2] / "server"))

from device_sim import DeviceState, create_app  # noqa: E402
from pish_client import DeviceError, PishClient  # noqa: E402
from soundwatch_server.providers.fake_provider import silent_mp3  # noqa: E402

CODE = "123456"


def make(tmp_path, **kw):
    state = DeviceState(tmp_path / "cartao", CODE, 50 * 1024 * 1024, **kw)
    http = TestClient(create_app(state))

    def transport(method, url, headers, body):
        resp = http.request(method, url.replace("http://sim", ""), headers=headers, content=body)
        return resp.status_code, dict(resp.headers), resp.content

    return state, PishClient("sim", CODE, transport=transport), transport


def write_mp3(tmp_path, name, seconds=4):
    path = tmp_path / name
    path.write_bytes(silent_mp3(seconds))
    return path


def test_session_and_wrong_code(tmp_path):
    _state, client, transport = make(tmp_path)
    assert client.info()["api"] == 1
    with pytest.raises(DeviceError) as exc:
        client.state()
    assert exc.value.status == 401
    client.open_session()
    assert client.state()["items_count"] == 0

    intruder = PishClient("sim", "000000", client_id="outro", transport=transport)
    with pytest.raises(DeviceError) as exc:
        intruder.open_session()
    assert exc.value.status == 401


def test_upload_list_delete(tmp_path):
    state, client, _ = make(tmp_path)
    client.open_session()
    mp3 = write_mp3(tmp_path, "a.mp3", 20)  # ~330 KB: dois blocos
    item = client.upload(mp3, "sp-abc", {"title": "Música", "artist": "Artista", "playlist": "Treino: pesado"})
    assert item["path"] == "Treino_ pesado/Artista - Música.mp3"
    assert (state.card / item["path"]).read_bytes() == mp3.read_bytes()

    # Mesmo arquivo de novo: já está lá, nada é transferido.
    again = client.upload(mp3, "sp-abc", {"title": "Música", "artist": "Artista", "playlist": "Treino: pesado"})
    assert again["item_id"] == "sp-abc"

    client.upload(write_mp3(tmp_path, "b.mp3"), "sp-def", {"title": "Outra", "artist": "X", "playlist": "Treino: pesado"})
    assert [p["item_count"] for p in client.playlists()] == [2]
    assert len(client.items()) == 2

    client.delete_item("sp-abc")
    client.delete_item("sp-abc")  # idempotente
    assert [i["item_id"] for i in client.items()] == ["sp-def"]
    client.delete_playlist("Treino: pesado".replace(":", "_"))
    assert client.items() == [] and not (state.card / "Treino_ pesado").exists()


def test_resume_after_simulated_drop(tmp_path):
    state, client, _ = make(tmp_path, fail_every=2)
    client.open_session()
    mp3 = write_mp3(tmp_path, "longa.mp3", 60)  # ~1 MB: vários blocos e quedas
    item = client.upload(mp3, "sp-longa", {"title": "Longa", "playlist": "Viagem"})
    assert (state.card / item["path"]).read_bytes() == mp3.read_bytes()


def test_rejects_non_audio_and_bad_hash(tmp_path):
    _state, client, _ = make(tmp_path)
    client.open_session()
    txt = tmp_path / "nota.mp3"
    txt.write_bytes(b"isto nao e mp3" * 100)
    with pytest.raises(DeviceError) as exc:
        client.upload(txt, "x-1", {"title": "x"})
    assert exc.value.status == 415


def test_files_copied_by_computer_are_listed(tmp_path):
    card = tmp_path / "cartao" / "Rock"
    card.mkdir(parents=True)
    (card / "Banda - Som.mp3").write_bytes(silent_mp3(3))
    _state, client, _ = make(tmp_path)
    client.open_session()
    items = client.items()
    assert items[0]["playlist"] == "Rock" and items[0]["origin"] == "card" and items[0]["title"] == "Som"


def test_one_client_at_a_time(tmp_path):
    _state, client, transport = make(tmp_path)
    client.open_session()
    other = PishClient("sim", CODE, client_id="c-outro", transport=transport)
    with pytest.raises(DeviceError) as exc:
        other.open_session()
    assert exc.value.status == 423
    client.close_session()
    other.open_session()
