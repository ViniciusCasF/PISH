// Faixa e playlist no formato que o app usa (independente do Spotify).
// O TrackRef também é o que vai ao provedor de áudio (ADR-002 e ADR-014).

export interface TrackRef {
  /** ID na fonte (no protótipo, o ID do Spotify). */
  id: string;
  title: string;
  artists: string[];
  album?: string;
  durationMs?: number;
  imageUrl?: string;
  /** Link público da faixa (https://open.spotify.com/track/...). */
  sourceUrl?: string;
}

export interface PlaylistRef {
  id: string;
  name: string;
  owner?: string;
  ownedByMe?: boolean;
  collaborative?: boolean;
  trackCount?: number;
  imageUrl?: string;
}

export interface Page<T> {
  items: T[];
  total: number;
  nextOffset: number | null;
}
