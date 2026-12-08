"""Configuração por variáveis de ambiente (ver server/README.md)."""

from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path


def _env(name: str, default: str | None = None) -> str | None:
    value = os.environ.get(name)
    return value if value not in (None, "") else default


@dataclass
class Settings:
    provider: str = "spotdl"
    data_dir: Path = Path("data")
    token: str | None = None
    spotdl_bitrate: str = "128k"
    spotdl_timeout_s: int = 600
    spotdl_audio: str | None = None
    spotify_client_id: str | None = None
    spotify_client_secret: str | None = None
    fake_delay_s: float = 1.0

    @classmethod
    def from_env(cls) -> "Settings":
        return cls(
            provider=_env("AUDIO_PROVIDER", "spotdl"),
            data_dir=Path(_env("SOUNDWATCH_DATA_DIR", "data")),
            token=_env("SOUNDWATCH_TOKEN"),
            spotdl_bitrate=_env("SPOTDL_BITRATE", "128k"),
            spotdl_timeout_s=int(_env("SPOTDL_TIMEOUT_S", "600")),
            spotdl_audio=_env("SPOTDL_AUDIO"),
            spotify_client_id=_env("SPOTIFY_CLIENT_ID"),
            spotify_client_secret=_env("SPOTIFY_CLIENT_SECRET"),
            fake_delay_s=float(_env("FAKE_DELAY_S", "1.0")),
        )
