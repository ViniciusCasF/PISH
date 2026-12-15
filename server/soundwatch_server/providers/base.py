"""Interface do provedor de áudio (ADR-002 e ADR-014).

O resto do servidor só conhece esta interface. Trocar o spotDL pelo Jamendo
(ou outra fonte com licença) é escrever outro provedor e mudar a variável
AUDIO_PROVIDER, sem mexer na fila, na API nem no app.
"""

from __future__ import annotations

import re
from abc import ABC, abstractmethod
from dataclasses import dataclass, field
from pathlib import Path

TRACK_ID_PATTERN = re.compile(r"^[A-Za-z0-9_-]{1,64}$")


class ProviderError(Exception):
    """Falha ao obter o áudio. A mensagem vai para o app, então é em pt-BR."""


@dataclass(frozen=True)
class TrackRequest:
    """O que o app pede: a faixa do catálogo, com os metadados que ele já tem."""

    track_id: str
    title: str
    artists: list[str] = field(default_factory=list)
    album: str | None = None
    duration_ms: int | None = None
    source_url: str | None = None

    def display_name(self) -> str:
        artists = ", ".join(self.artists) if self.artists else "Artista desconhecido"
        return f"{artists} - {self.title}"


class AudioProvider(ABC):
    """Obtém o MP3 de uma faixa e grava em `dest` (arquivo .mp3)."""

    name: str = "base"

    @abstractmethod
    async def fetch(self, track: TrackRequest, dest: Path) -> None:
        """Grava o MP3 em `dest`. Levanta ProviderError se não conseguir."""

    def health(self) -> dict:
        """Informações para a rota /health (versão, dependências)."""
        return {"provider": self.name}
