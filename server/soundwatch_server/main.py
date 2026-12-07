"""Servidor de áudio do SoundWatch (protótipo).

Roda no computador da equipe, na mesma rede Wi-Fi do celular. O app pede uma
faixa, o servidor baixa com o provedor configurado (spotDL no protótipo) e o
app busca o MP3 pronto. Contrato em docs/10-interfaces-e-protocolos.md §9.
"""

from __future__ import annotations

import hmac
import logging
from contextlib import asynccontextmanager

from fastapi import Depends, FastAPI, HTTPException, Request, Response
from fastapi.responses import FileResponse
from pydantic import BaseModel, Field, field_validator

from . import __version__
from .config import Settings
from .jobs import JobManager
from .providers import TrackRequest, create_provider
from .providers.base import TRACK_ID_PATTERN

logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(name)s: %(message)s")


class TrackIn(BaseModel):
    track_id: str = Field(description="ID da faixa no Spotify (22 caracteres)")
    title: str = Field(min_length=1, max_length=300)
    artists: list[str] = Field(default_factory=list, max_length=20)
    album: str | None = Field(default=None, max_length=300)
    duration_ms: int | None = Field(default=None, ge=0)
    source_url: str | None = Field(default=None, max_length=300)

    @field_validator("track_id")
    @classmethod
    def _check_id(cls, value: str) -> str:
        if not TRACK_ID_PATTERN.match(value):
            raise ValueError("track_id inválido")
        return value

    @field_validator("source_url")
    @classmethod
    def _check_url(cls, value: str | None) -> str | None:
        # Só links do Spotify: o servidor não baixa URLs arbitrárias.
        if value and not value.startswith("https://open.spotify.com/"):
            raise ValueError("source_url precisa ser um link https://open.spotify.com/")
        return value


class JobsIn(BaseModel):
    tracks: list[TrackIn] = Field(min_length=1, max_length=200)


def create_app(settings: Settings | None = None) -> FastAPI:
    settings = settings or Settings.from_env()
    provider = create_provider(settings.provider, settings)
    manager = JobManager(provider, settings.data_dir)

    @asynccontextmanager
    async def lifespan(_app: FastAPI):
        manager.start()
        yield
        await manager.stop()

    app = FastAPI(title="Servidor de áudio do SoundWatch", version=__version__, lifespan=lifespan)
    app.state.manager = manager
    app.state.settings = settings

    def require_token(request: Request) -> None:
        if not settings.token:
            return
        header = request.headers.get("authorization", "")
        expected = f"Bearer {settings.token}"
        if not hmac.compare_digest(header.encode(), expected.encode()):
            raise HTTPException(status_code=401, detail="Token do servidor ausente ou errado")

    auth = [Depends(require_token)]

    def get_job_or_404(track_id: str):
        job = manager.jobs.get(track_id)
        if job is None:
            raise HTTPException(status_code=404, detail="Faixa não encontrada no servidor")
        return job

    @app.get("/api/v1/health")
    def health() -> dict:
        # Sem token, para o app testar a conexão; não revela nada pessoal.
        return {
            "status": "ok",
            "server_version": __version__,
            "auth_required": bool(settings.token),
            **provider.health(),
        }

    @app.post("/api/v1/jobs", status_code=202, dependencies=auth)
    def create_jobs(body: JobsIn) -> dict:
        jobs = [manager.submit(TrackRequest(**t.model_dump())) for t in body.tracks]
        return {"jobs": [j.to_dict() for j in jobs]}

    @app.get("/api/v1/jobs", dependencies=auth)
    def list_jobs() -> dict:
        jobs = sorted(manager.jobs.values(), key=lambda j: j.created_at)
        return {"jobs": [j.to_dict() for j in jobs]}

    @app.get("/api/v1/jobs/{track_id}", dependencies=auth)
    def get_job(track_id: str) -> dict:
        return get_job_or_404(track_id).to_dict()

    @app.get("/api/v1/files/{track_id}", dependencies=auth)
    def get_file(track_id: str):
        job = get_job_or_404(track_id)
        path = manager.mp3_path(track_id)
        if job.status != "done" or not path.exists():
            raise HTTPException(status_code=409, detail="O MP3 ainda não está pronto")
        return FileResponse(
            path,
            media_type="audio/mpeg",
            filename=f"{track_id}.mp3",
            headers={"X-Content-SHA256": job.sha256 or ""},
        )

    @app.delete("/api/v1/files/{track_id}", status_code=204, dependencies=auth)
    def delete_file(track_id: str) -> Response:
        if not TRACK_ID_PATTERN.match(track_id):
            raise HTTPException(status_code=400, detail="track_id inválido")
        job = manager.jobs.get(track_id)
        if job and job.status in ("queued", "downloading"):
            raise HTTPException(status_code=409, detail="A faixa ainda está sendo baixada")
        manager.delete(track_id)
        return Response(status_code=204)

    return app
