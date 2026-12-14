"""Provedor de áudio do protótipo: spotDL (ADR-014).

O spotDL pega os dados da faixa no Spotify e baixa o áudio correspondente do
YouTube Music (com o yt-dlp), convertendo para MP3 com o ffmpeg. Ele é usado
como programa de linha de comando (`python -m spotdl`), e não como biblioteca:
a interface de linha de comando muda menos entre versões do que a API interna
(a 4.5.1, por exemplo, passou o downloader para assíncrono).

Uso restrito aos testadores da equipe. Riscos aceitos no ADR-014.
"""

from __future__ import annotations

import asyncio
import os
import shutil
import sys
import tempfile
from pathlib import Path

from .base import AudioProvider, ProviderError, TrackRequest


class SpotdlProvider(AudioProvider):
    name = "spotdl"

    def __init__(
        self,
        bitrate: str = "128k",
        timeout_s: int = 600,
        client_id: str | None = None,
        client_secret: str | None = None,
        audio_sources: str | None = None,
    ) -> None:
        self.bitrate = bitrate
        self.timeout_s = timeout_s
        self.client_id = client_id
        self.client_secret = client_secret
        # Ex.: "youtube-music youtube" (o spotDL tenta na ordem).
        self.audio_sources = audio_sources.split() if audio_sources else None

    def _command(self, query: str, out_dir: Path) -> list[str]:
        cmd = [
            sys.executable,
            "-m",
            "spotdl",
            "download",
            query,
            "--output",
            str(out_dir / "{track-id}.{output-ext}"),
            "--format",
            "mp3",
            "--bitrate",
            self.bitrate,
            # A pulseira prefere 44,1 kHz estéreo (docs/hardware/README.md §5).
            "--ffmpeg-args",
            "-ar 44100 -ac 2",
            "--overwrite",
            "force",
            "--print-errors",
            "--simple-tui",
        ]
        if self.audio_sources:
            cmd += ["--audio", *self.audio_sources]
        if self.client_id and self.client_secret:
            cmd += [
                "--use-official-api",
                "--client-id",
                self.client_id,
                "--client-secret",
                self.client_secret,
            ]
        return cmd

    async def fetch(self, track: TrackRequest, dest: Path) -> None:
        query = track.source_url or f"https://open.spotify.com/track/{track.track_id}"
        with tempfile.TemporaryDirectory(prefix="spotdl-") as tmp:
            out_dir = Path(tmp)
            proc = await asyncio.create_subprocess_exec(
                *self._command(query, out_dir),
                stdout=asyncio.subprocess.PIPE,
                stderr=asyncio.subprocess.STDOUT,
                cwd=tmp,
                env={**os.environ, "PYTHONIOENCODING": "utf-8"},
            )
            try:
                output, _ = await asyncio.wait_for(proc.communicate(), self.timeout_s)
            except asyncio.TimeoutError as exc:
                proc.kill()
                await proc.wait()
                raise ProviderError(
                    f"O spotDL passou de {self.timeout_s} s e foi interrompido."
                ) from exc

            log = output.decode("utf-8", errors="replace")
            files = sorted(out_dir.glob("*.mp3"))
            if not files:
                raise ProviderError(_summarize_error(log, proc.returncode))
            # Com um link de faixa sai um arquivo só; o nome é o ID do Spotify.
            chosen = next((f for f in files if f.stem == track.track_id), files[0])
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(chosen), dest)

    def health(self) -> dict:
        info = {"provider": self.name, "ffmpeg": _ffmpeg_available()}
        try:
            from importlib.metadata import version

            info["spotdl_version"] = version("spotdl")
        except Exception:  # spotDL não instalado
            info["spotdl_version"] = None
        info["official_api"] = bool(self.client_id and self.client_secret)
        return info


def _ffmpeg_available() -> bool:
    """ffmpeg no PATH ou o que o `spotdl --download-ffmpeg` instala na pasta do spotDL."""
    if shutil.which("ffmpeg"):
        return True
    try:
        from spotdl.utils.ffmpeg import get_local_ffmpeg

        return get_local_ffmpeg() is not None
    except Exception:  # spotDL não instalado ou mudou a função
        return False


def _summarize_error(log: str, returncode: int | None) -> str:
    """Pega as últimas linhas úteis da saída do spotDL para mostrar no app."""
    lines = [line.strip() for line in log.splitlines() if line.strip()]
    interesting = [
        line
        for line in lines
        if any(k in line.lower() for k in ("error", "erro", "no results", "lookuperror", "exception"))
    ]
    tail = (interesting or lines)[-3:]
    detail = " | ".join(tail)[:400] if tail else "sem saída"
    return f"O spotDL não gerou o MP3 (código {returncode}): {detail}"
