// Preferidas: faixas e playlists que o usuário marca com a estrela.
// Ficam só no celular (não vão para o Spotify nem para a nuvem).
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import { loadJson, saveJson } from '../lib/storage';
import type { PlaylistRef, TrackRef } from '../spotify/types';

interface Favorites {
  tracks: Record<string, TrackRef>;
  playlists: Record<string, PlaylistRef>;
}

interface FavoritesValue extends Favorites {
  isTrackFav: (id: string) => boolean;
  isPlaylistFav: (id: string) => boolean;
  toggleTrack: (t: TrackRef) => void;
  togglePlaylist: (p: PlaylistRef) => void;
}

const KEY = 'favorites.v1';
const Ctx = createContext<FavoritesValue | null>(null);

export function FavoritesProvider({ children }: { children: ReactNode }) {
  const [fav, setFav] = useState<Favorites>({ tracks: {}, playlists: {} });
  const loaded = useRef(false);

  useEffect(() => {
    loadJson<Favorites>(KEY, { tracks: {}, playlists: {} }).then((f) => {
      loaded.current = true;
      setFav(f);
    });
  }, []);

  useEffect(() => {
    if (loaded.current) saveJson(KEY, fav).catch(() => undefined);
  }, [fav]);

  const toggleTrack = useCallback((t: TrackRef) => {
    setFav((f) => {
      const tracks = { ...f.tracks };
      if (tracks[t.id]) delete tracks[t.id];
      else tracks[t.id] = t;
      return { ...f, tracks };
    });
  }, []);

  const togglePlaylist = useCallback((p: PlaylistRef) => {
    setFav((f) => {
      const playlists = { ...f.playlists };
      if (playlists[p.id]) delete playlists[p.id];
      else playlists[p.id] = p;
      return { ...f, playlists };
    });
  }, []);

  const value = useMemo<FavoritesValue>(
    () => ({
      ...fav,
      isTrackFav: (id) => !!fav.tracks[id],
      isPlaylistFav: (id) => !!fav.playlists[id],
      toggleTrack,
      togglePlaylist,
    }),
    [fav, toggleTrack, togglePlaylist],
  );
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>;
}

export function useFavorites(): FavoritesValue {
  const v = useContext(Ctx);
  if (!v) throw new Error('useFavorites fora do FavoritesProvider');
  return v;
}
