"""Fila de downloads: um por vez, para não estourar os limites do YouTube e do Spotify.

Cada faixa vira um job cujo ID é o próprio ID da faixa. Pedir de novo a mesma
faixa devolve o job que já existe (idempotente). Os MP3 prontos ficam em
`<data_dir>/tracks/<track_id>.mp3`, com os metadados ao lado, em `.json`, e
continuam disponíveis depois de reiniciar o servidor.
"""

from __future__ import annotations

import asyncio
import hashlib
import json
import logging
import time
from dataclasses import asdict, dataclass, field
from pathlib import Path

from .providers import AudioProvider, ProviderError, TrackRequest

log = logging.getLogger("soundwatch.jobs")

QUEUED = "queued"
DOWNLOADING = "downloading"
DONE = "done"
ERROR = "error"


@dataclass
class Job:
    job_id: str
    track: TrackRequest
    status: str = QUEUED
    error: str | None = None
    size_bytes: int | None = None
    sha256: str | None = None
    created_at: float = field(default_factory=time.time)
    updated_at: float = field(default_factory=time.time)

    def to_dict(self) -> dict:
        data = {
            "job_id": self.job_id,
            "track_id": self.track.track_id,
            "status": self.status,
            "error": self.error,
            "title": self.track.title,
            "artists": self.track.artists,
            "created_at": self.created_at,
            "updated_at": self.updated_at,
            "file": None,
        }
        if self.status == DONE:
            data["file"] = {
                "url": f"/api/v1/files/{self.track.track_id}",
                "size_bytes": self.size_bytes,
                "sha256": self.sha256,
                "content_type": "audio/mpeg",
            }
        return data


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


class JobManager:
    def __init__(self, provider: AudioProvider, data_dir: Path) -> None:
        self.provider = provider
        self.tracks_dir = data_dir / "tracks"
        self.tracks_dir.mkdir(parents=True, exist_ok=True)
        self.jobs: dict[str, Job] = {}
        self.queue: asyncio.Queue[str] = asyncio.Queue()
        self._worker: asyncio.Task | None = None
        self._load_existing()

    # Arquivos e metadados -------------------------------------------------

    def mp3_path(self, track_id: str) -> Path:
        return self.tracks_dir / f"{track_id}.mp3"

    def _meta_path(self, track_id: str) -> Path:
        return self.tracks_dir / f"{track_id}.json"

    def _load_existing(self) -> None:
        for meta in self.tracks_dir.glob("*.json"):
            try:
                data = json.loads(meta.read_text(encoding="utf-8"))
                track = TrackRequest(**data["track"])
                mp3 = self.mp3_path(track.track_id)
                if not mp3.exists():
                    continue
                if data.get("provider") != self.provider.name:
                    # Baixado por outro provedor (ex.: o silêncio do "fake"): apaga e baixa de novo se pedirem.
                    log.info("Descartando %s, baixado pelo provedor %r.", mp3.name, data.get("provider"))
                    mp3.unlink()
                    meta.unlink()
                    continue
                self.jobs[track.track_id] = Job(
                    job_id=track.track_id,
                    track=track,
                    status=DONE,
                    size_bytes=data.get("size_bytes") or mp3.stat().st_size,
                    sha256=data.get("sha256") or sha256_of(mp3),
                    created_at=data.get("created_at", time.time()),
                )
            except Exception:  # metadado corrompido: ignora e baixa de novo se pedirem
                log.warning("Metadado inválido: %s", meta)

    def _save_meta(self, job: Job) -> None:
        self._meta_path(job.job_id).write_text(
            json.dumps(
                {
                    "track": asdict(job.track),
                    "size_bytes": job.size_bytes,
                    "sha256": job.sha256,
                    "created_at": job.created_at,
                    "provider": self.provider.name,
                },
                ensure_ascii=False,
                indent=2,
            ),
            encoding="utf-8",
        )

    # Fila -----------------------------------------------------------------

    def start(self) -> None:
        if self._worker is None:
            self._worker = asyncio.create_task(self._run())

    async def stop(self) -> None:
        if self._worker:
            self._worker.cancel()
            try:
                await self._worker
            except asyncio.CancelledError:
                pass
            self._worker = None

    def submit(self, track: TrackRequest) -> Job:
        """Enfileira a faixa. Se ela já está na fila ou pronta, devolve o job atual;
        se o job anterior falhou (ou o MP3 sumiu), tenta de novo."""
        job = self.jobs.get(track.track_id)
        if job and job.status in (QUEUED, DOWNLOADING):
            return job
        if job and job.status == DONE and self.mp3_path(job.job_id).exists():
            return job
        job = Job(job_id=track.track_id, track=track)
        self.jobs[job.job_id] = job
        self.queue.put_nowait(job.job_id)
        return job

    def delete(self, track_id: str) -> bool:
        job = self.jobs.get(track_id)
        if job and job.status in (QUEUED, DOWNLOADING):
            return False
        self.jobs.pop(track_id, None)
        found = False
        for path in (self.mp3_path(track_id), self._meta_path(track_id)):
            if path.exists():
                path.unlink()
                found = True
        return found or job is not None

    async def _run(self) -> None:
        while True:
            job_id = await self.queue.get()
            job = self.jobs.get(job_id)
            if job is None or job.status != QUEUED:
                continue
            job.status = DOWNLOADING
            job.updated_at = time.time()
            dest = self.mp3_path(job_id)
            partial = dest.with_suffix(".part.mp3")
            log.info("Baixando %s (%s)", job.track.display_name(), self.provider.name)
            try:
                await self.provider.fetch(job.track, partial)
                partial.replace(dest)
                job.size_bytes = dest.stat().st_size
                job.sha256 = sha256_of(dest)
                job.status = DONE
                self._save_meta(job)
                log.info("Pronto: %s (%d bytes)", job.track.display_name(), job.size_bytes)
            except ProviderError as exc:
                job.status, job.error = ERROR, str(exc)
                log.warning("Falhou: %s: %s", job.track.display_name(), exc)
            except Exception as exc:  # erro inesperado não pode derrubar a fila
                job.status, job.error = ERROR, f"Erro inesperado: {exc}"
                log.exception("Erro inesperado em %s", job_id)
            finally:
                if partial.exists():
                    partial.unlink()
                job.updated_at = time.time()
