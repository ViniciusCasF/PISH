"""Provedores de áudio. Para trocar a fonte, mude AUDIO_PROVIDER (ver config.py)."""

from __future__ import annotations

from .base import AudioProvider, ProviderError, TrackRequest

__all__ = ["AudioProvider", "ProviderError", "TrackRequest", "create_provider"]


def create_provider(name: str, settings) -> AudioProvider:
    if name == "spotdl":
        from .spotdl_provider import SpotdlProvider

        return SpotdlProvider(
            bitrate=settings.spotdl_bitrate,
            timeout_s=settings.spotdl_timeout_s,
            client_id=settings.spotify_client_id,
            client_secret=settings.spotify_client_secret,
            audio_sources=settings.spotdl_audio,
        )
    if name == "fake":
        from .fake_provider import FakeProvider

        return FakeProvider(delay_s=settings.fake_delay_s)
    # Próximo passo, se o produto for vendido: "jamendo" (ADR-014).
    raise ValueError(f"Provedor de áudio desconhecido: {name!r} (use 'spotdl' ou 'fake')")
