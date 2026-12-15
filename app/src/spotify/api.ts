// Cliente da Web API do Spotify, com as regras do modo de desenvolvimento de 2026
// (docs/app/spotify-e-spotdl.md):
// - a busca devolve no máximo 10 resultados por chamada;
// - os itens de playlist vêm de /playlists/{id}/items, com a faixa em "item"
//   (o formato antigo, /tracks com "track", fica como reserva);
// - playlists de outros donos podem vir sem itens ou com 403.
import type { Page, PlaylistRef, TrackRef } from './types.ts';

const API = 'https://api.spotify.com/v1';
export const SEARCH_LIMIT = 10;

export class SpotifyError extends Error {
  status: number;
  retryAfter?: number;

  constructor(status: number, message: string, retryAfter?: number) {
    super(message);
    this.status = status;
    this.retryAfter = retryAfter;
  }
}

type Json = Record<string, any>;

export function parseTrack(raw: Json | null | undefined): TrackRef | null {
  if (!raw || !raw.id || (raw.type && raw.type !== 'track') || raw.is_local) return null;
  const images: Json[] = raw.album?.images ?? [];
  return {
    id: raw.id,
    title: raw.name ?? 'Sem título',
    artists: (raw.artists ?? []).map((a: Json) => a.name).filter(Boolean),
    album: raw.album?.name,
    durationMs: raw.duration_ms,
    imageUrl: images.length ? images[images.length - 1].url : undefined,
    sourceUrl: raw.external_urls?.spotify ?? `https://open.spotify.com/track/${raw.id}`,
  };
}

export function parsePlaylist(raw: Json | null | undefined, myUserId?: string): PlaylistRef | null {
  if (!raw || !raw.id) return null;
  const images: Json[] = raw.images ?? [];
  // Em 2026 o campo "tracks" passou a se chamar "items" no objeto da playlist.
  const counter = raw.items ?? raw.tracks;
  return {
    id: raw.id,
    name: raw.name ?? 'Playlist',
    owner: raw.owner?.display_name ?? raw.owner?.id,
    ownedByMe: myUserId ? raw.owner?.id === myUserId : undefined,
    collaborative: !!raw.collaborative,
    trackCount: typeof counter?.total === 'number' ? counter.total : undefined,
    imageUrl: images.length ? images[0].url : undefined,
  };
}

/** Entrada de lista de faixas (curtidas ou playlist): a faixa vem em "item" ou "track". */
export function parseTrackEntry(entry: Json | null | undefined): TrackRef | null {
  return parseTrack(entry?.item ?? entry?.track);
}

function nextOffset(data: Json, offset: number, received: number): number | null {
  const total = data.total ?? 0;
  const next = offset + received;
  return data.next && next < total ? next : null;
}

export class SpotifyApi {
  private getToken: () => Promise<string>;
  private onUnauthorized: () => Promise<string | null>;
  private fetchFn: typeof fetch;

  constructor(getToken: () => Promise<string>, onUnauthorized: () => Promise<string | null>, fetchFn?: typeof fetch) {
    this.getToken = getToken;
    this.onUnauthorized = onUnauthorized;
    this.fetchFn = fetchFn ?? ((input, init) => fetch(input, init));
  }

  private async get(path: string, retry = true): Promise<Json> {
    const token = await this.getToken();
    const resp = await this.fetchFn(API + path, { headers: { Authorization: `Bearer ${token}` } });
    if (resp.status === 401 && retry) {
      const fresh = await this.onUnauthorized();
      if (fresh) return this.get(path, false);
    }
    if (!resp.ok) {
      let message = `Erro ${resp.status} do Spotify`;
      let reason = '';
      // O Spotify às vezes responde em texto puro (ex.: 403 "the user may not be registered").
      const text = await resp.text().catch(() => '');
      try {
        const body = JSON.parse(text);
        message = body?.error?.message ?? message;
        reason = body?.error?.reason ?? '';
      } catch {
        if (text.trim()) message = text.trim().slice(0, 200);
      }
      const retryAfter = Number(resp.headers.get('Retry-After') ?? '') || undefined;
      const endpoint = path.split('?')[0];
      const detail = `\n(Spotify ${resp.status} em ${endpoint}: ${message}${reason ? `, ${reason}` : ''})`;
      throw new SpotifyError(resp.status, friendlyMessage(resp.status, message, reason, retryAfter) + detail, retryAfter);
    }
    return resp.json();
  }

  async me(): Promise<{ id: string; displayName: string; product?: string }> {
    const data = await this.get('/me');
    return { id: data.id, displayName: data.display_name ?? data.id, product: data.product };
  }

  async savedTracks(offset = 0, limit = 50): Promise<Page<TrackRef>> {
    const data = await this.get(`/me/tracks?limit=${limit}&offset=${offset}`);
    const items = (data.items ?? []).map(parseTrackEntry).filter(Boolean) as TrackRef[];
    return { items, total: data.total ?? items.length, nextOffset: nextOffset(data, offset, (data.items ?? []).length) };
  }

  async myPlaylists(myUserId: string | undefined, offset = 0, limit = 50): Promise<Page<PlaylistRef>> {
    const data = await this.get(`/me/playlists?limit=${limit}&offset=${offset}`);
    const items = (data.items ?? []).map((p: Json) => parsePlaylist(p, myUserId)).filter(Boolean) as PlaylistRef[];
    return { items, total: data.total ?? items.length, nextOffset: nextOffset(data, offset, (data.items ?? []).length) };
  }

  async playlist(id: string, myUserId?: string): Promise<PlaylistRef> {
    const p = parsePlaylist(await this.get(`/playlists/${encodeURIComponent(id)}`), myUserId);
    if (!p) throw new SpotifyError(404, 'Playlist não encontrada.');
    return p;
  }

  async playlistTracks(id: string, offset = 0, limit = 50): Promise<Page<TrackRef>> {
    const q = `?limit=${limit}&offset=${offset}`;
    let data: Json;
    try {
      data = await this.get(`/playlists/${encodeURIComponent(id)}/items${q}`);
    } catch (err) {
      // Reserva para o formato antigo, se /items não existir.
      if (err instanceof SpotifyError && err.status === 404) {
        data = await this.get(`/playlists/${encodeURIComponent(id)}/tracks${q}`);
      } else throw err;
    }
    const raw: Json[] = data.items ?? [];
    const items = raw.map(parseTrackEntry).filter(Boolean) as TrackRef[];
    return { items, total: data.total ?? items.length, nextOffset: nextOffset(data, offset, raw.length) };
  }

  /** Todas as faixas de uma playlist (várias páginas). */
  async allPlaylistTracks(id: string): Promise<TrackRef[]> {
    const all: TrackRef[] = [];
    let offset: number | null = 0;
    while (offset !== null) {
      const page: Page<TrackRef> = await this.playlistTracks(id, offset);
      all.push(...page.items);
      offset = page.nextOffset;
    }
    return all;
  }

  async search(query: string, offset = 0): Promise<{ tracks: Page<TrackRef>; playlists: Page<PlaylistRef> }> {
    const q = encodeURIComponent(query.trim());
    const data = await this.get(`/search?q=${q}&type=track,playlist&limit=${SEARCH_LIMIT}&offset=${offset}`);
    const t = data.tracks ?? {};
    const p = data.playlists ?? {};
    const tracks = (t.items ?? []).map(parseTrack).filter(Boolean) as TrackRef[];
    const playlists = (p.items ?? []).map((x: Json) => parsePlaylist(x)).filter(Boolean) as PlaylistRef[];
    return {
      tracks: { items: tracks, total: t.total ?? 0, nextOffset: nextOffset(t, offset, (t.items ?? []).length) },
      playlists: { items: playlists, total: p.total ?? 0, nextOffset: nextOffset(p, offset, (p.items ?? []).length) },
    };
  }
}

export function friendlyMessage(status: number, message: string, reason: string, retryAfter?: number): string {
  if (status === 403 && /not be registered|not registered/i.test(message)) {
    return (
      'A sua conta do Spotify não está na lista de usuários do app. No Spotify Developer, abra o app > User Management ' +
      'e cadastre o e-mail exato desta conta; depois saia e entre de novo no app.'
    );
  }
  if (status === 403) {
    return (
      'O Spotify negou o acesso. No modo de desenvolvimento, a sua conta precisa estar na lista de usuários do app ' +
      '(Spotify Developer > User Management), e só as suas playlists (ou colaborativas) liberam as faixas.'
    );
  }
  if (status === 429) {
    if (reason === 'QUOTA_EXCEEDED') return 'A cota do app no Spotify acabou por hoje. Tente mais tarde.';
    return `Muitas requisições ao Spotify. Tente de novo em ${retryAfter ?? 'alguns'} s.`;
  }
  if (status === 401) return 'A sessão do Spotify expirou. Entre de novo.';
  return message;
}
