"""Provedor falso, para testar o app sem spotDL, ffmpeg nem internet.

Gera um MP3 de silêncio válido (MPEG-1 Layer III, 128 kbps, 44,1 kHz, estéreo
conjunto) com 3 a 8 segundos, conforme o ID da faixa. A pulseira e o
dispositivo simulado reconhecem o arquivo pelo cabeçalho do quadro.
"""

from __future__ import annotations

import asyncio
import hashlib
from pathlib import Path

from .base import AudioProvider, TrackRequest

# Cabeçalho: sincronismo + MPEG-1 Layer III sem CRC (FF FB), 128 kbps e
# 44,1 kHz (90), estéreo conjunto e "original" (64).
_FRAME_HEADER = bytes([0xFF, 0xFB, 0x90, 0x64])
_FRAME_BYTES = 417  # 144 * 128000 / 44100, sem padding
_FRAMES_PER_SECOND = 44100 / 1152


def silent_mp3(seconds: float) -> bytes:
    frame = _FRAME_HEADER + bytes(_FRAME_BYTES - len(_FRAME_HEADER))
    return frame * max(1, round(seconds * _FRAMES_PER_SECOND))


class FakeProvider(AudioProvider):
    name = "fake"

    def __init__(self, delay_s: float = 1.0) -> None:
        self.delay_s = delay_s

    async def fetch(self, track: TrackRequest, dest: Path) -> None:
        await asyncio.sleep(self.delay_s)
        seconds = 3 + hashlib.sha256(track.track_id.encode()).digest()[0] % 6
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(silent_mp3(seconds))
