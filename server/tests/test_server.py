"""Testes do servidor com o provedor falso (sem spotDL nem internet).

Rodar dentro de server/: `python -m pytest`
"""

from __future__ import annotations

import hashlib
import time

import pytest
from fastapi.testclient import TestClient

from soundwatch_server.config import Settings
from soundwatch_server.main import create_app
from soundwatch_server.providers.spotdl_provider import SpotdlProvider
from soundwatch_server.providers.base import TrackRequest

TRACK = {
    "track_id": "4uLU6hMCjMI75M1A2tKUQC",
    "title": "Faixa de teste",
    "artists": ["Artista"],
    "source_url": "https://open.spotify.com/track/4uLU6hMCjMI75M1A2tKUQC",
}


def make_client(tmp_path, token=None):
    settings = Settings(provider="fake", data_dir=tmp_path, token=token, fake_delay_s=0.05)
    return TestClient(create_app(settings))


def wait_done(client, track_id, headers=None, timeout=5.0):
    end = time.time() + timeout
    while time.time() < end:
        job = client.get(f"/api/v1/jobs/{track_id}", headers=headers).json()
        if job["status"] in ("done", "error"):
            return job
        time.sleep(0.05)
    raise AssertionError("job não terminou")


def test_download_flow(tmp_path):
    with make_client(tmp_path) as client:
        health = client.get("/api/v1/health").json()
        assert health["provider"] == "fake" and health["auth_required"] is False

        resp = client.post("/api/v1/jobs", json={"tracks": [TRACK]})
        assert resp.status_code == 202
        assert resp.json()["jobs"][0]["status"] in ("queued", "downloading", "done")

        job = wait_done(client, TRACK["track_id"])
        assert job["status"] == "done"
        file_info = job["file"]

        mp3 = client.get(file_info["url"])
        assert mp3.status_code == 200
        assert mp3.headers["content-type"] == "audio/mpeg"
        assert mp3.content[:2] == b"\xff\xfb"
        assert hashlib.sha256(mp3.content).hexdigest() == file_info["sha256"]
        assert len(mp3.content) == file_info["size_bytes"]

        # Pedir de novo não baixa outra vez.
        again = client.post("/api/v1/jobs", json={"tracks": [TRACK]}).json()["jobs"][0]
        assert again["status"] == "done"

        assert client.delete(f"/api/v1/files/{TRACK['track_id']}").status_code == 204
        assert client.get(f"/api/v1/jobs/{TRACK['track_id']}").status_code == 404


def test_files_survive_restart(tmp_path):
    with make_client(tmp_path) as client:
        client.post("/api/v1/jobs", json={"tracks": [TRACK]})
        first = wait_done(client, TRACK["track_id"])
    with make_client(tmp_path) as client:
        job = client.get(f"/api/v1/jobs/{TRACK['track_id']}").json()
        assert job["status"] == "done"
        assert job["file"]["sha256"] == first["file"]["sha256"]


def test_token_required(tmp_path):
    with make_client(tmp_path, token="segredo") as client:
        assert client.get("/api/v1/health").status_code == 200
        assert client.get("/api/v1/jobs").status_code == 401
        ok = client.get("/api/v1/jobs", headers={"Authorization": "Bearer segredo"})
        assert ok.status_code == 200


@pytest.mark.parametrize(
    "bad",
    [
        {**TRACK, "track_id": "../etc/passwd"},
        {**TRACK, "source_url": "https://example.com/x"},
        {**TRACK, "title": ""},
    ],
)
def test_rejects_bad_input(tmp_path, bad):
    with make_client(tmp_path) as client:
        assert client.post("/api/v1/jobs", json={"tracks": [bad]}).status_code == 422


def test_spotdl_command_line():
    provider = SpotdlProvider(client_id="id", client_secret="secret")
    cmd = provider._command("https://open.spotify.com/track/abc", __import__("pathlib").Path("/tmp/x"))
    assert cmd[1:4] == ["-m", "spotdl", "download"]
    assert "--use-official-api" in cmd and "--format" in cmd
    assert cmd[cmd.index("--ffmpeg-args") + 1] == "-ar 44100 -ac 2"
    no_keys = SpotdlProvider()._command("q", __import__("pathlib").Path("/tmp/x"))
    assert "--use-official-api" not in no_keys
    assert TrackRequest(track_id="a", title="T", artists=["A", "B"]).display_name() == "A, B - T"


def test_switching_provider_discards_old_files(tmp_path):
    with make_client(tmp_path) as client:
        client.post("/api/v1/jobs", json={"tracks": [TRACK]})
        assert wait_done(client, TRACK["track_id"])["status"] == "done"
    # Outro provedor (aqui simulado mudando o nome gravado): o MP3 antigo não vale mais.
    meta = tmp_path / "tracks" / f"{TRACK['track_id']}.json"
    meta.write_text(meta.read_text(encoding="utf-8").replace('"provider": "fake"', '"provider": "spotdl"'), encoding="utf-8")
    with make_client(tmp_path) as client:
        assert client.get(f"/api/v1/jobs/{TRACK['track_id']}").status_code == 404
        assert not (tmp_path / "tracks" / f"{TRACK['track_id']}.mp3").exists()

