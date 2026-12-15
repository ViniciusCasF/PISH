import { Stack, useLocalSearchParams } from 'expo-router';
import { useEffect, useState } from 'react';
import { ActivityIndicator, FlatList, View } from 'react-native';
import { useFavorites } from '../../favorites/FavoritesContext';
import { useAuth } from '../../spotify/AuthContext';
import type { PlaylistRef, TrackRef } from '../../spotify/types';
import { Button, Empty, ErrorText, Muted } from '../../ui/components';
import { TrackRow } from '../../ui/rows';
import { SendSheet, type SendRequest } from '../../ui/SendSheet';
import { useTheme } from '../../ui/theme';

export default function PlaylistScreen() {
  const t = useTheme();
  const { id, name } = useLocalSearchParams<{ id: string; name?: string }>();
  const { api, user } = useAuth();
  const fav = useFavorites();
  const [playlist, setPlaylist] = useState<PlaylistRef | null>(null);
  const [tracks, setTracks] = useState<TrackRef[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [send, setSend] = useState<SendRequest | null>(null);

  useEffect(() => {
    let alive = true;
    (async () => {
      try {
        const [p, all] = await Promise.all([api.playlist(id, user?.id), api.allPlaylistTracks(id)]);
        if (!alive) return;
        setPlaylist(p);
        setTracks(all);
      } catch (e) {
        if (alive) setError(e instanceof Error ? e.message : String(e));
      } finally {
        if (alive) setLoading(false);
      }
    })();
    return () => {
      alive = false;
    };
  }, [api, id, user?.id]);

  const title = playlist?.name ?? name ?? 'Playlist';

  return (
    <View style={{ flex: 1, backgroundColor: t.bg }}>
      <Stack.Screen options={{ title }} />
      <FlatList
        data={tracks}
        keyExtractor={(x, i) => `${x.id}:${i}`}
        ListHeaderComponent={
          <View style={{ padding: 12 }}>
            {playlist ? (
              <Muted>
                {[playlist.owner, `${tracks.length} músicas`, playlist.ownedByMe === false ? 'de outro usuário' : null].filter(Boolean).join(' · ')}
              </Muted>
            ) : null}
            <ErrorText>{error}</ErrorText>
            {playlist ? (
              <>
                <Button
                  title={`Enviar a playlist inteira (${tracks.length})`}
                  disabled={!tracks.length}
                  onPress={() => setSend({ tracks, suggestedFolder: title, label: `Playlist "${title}"` })}
                />
                <Button
                  title={fav.isPlaylistFav(playlist.id) ? '★ Nas preferidas' : '☆ Marcar como preferida'}
                  kind="secondary"
                  onPress={() => fav.togglePlaylist(playlist)}
                />
              </>
            ) : null}
          </View>
        }
        renderItem={({ item }) => (
          <TrackRow track={item} onSend={(tr) => setSend({ tracks: [tr], suggestedFolder: title, label: `${tr.title} — ${tr.artists.join(', ')}` })} />
        )}
        ListEmptyComponent={loading ? <ActivityIndicator style={{ margin: 24 }} color={t.accent} /> : <Empty text="Nenhuma faixa disponível." />}
      />
      <SendSheet request={send} onClose={() => setSend(null)} />
    </View>
  );
}
