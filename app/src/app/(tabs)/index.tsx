// Biblioteca do Spotify: curtidas, playlists e preferidas.
import { router } from 'expo-router';
import { useCallback, useEffect, useState } from 'react';
import { ActivityIndicator, Alert, FlatList, RefreshControl, ScrollView, View } from 'react-native';
import { useFavorites } from '../../favorites/FavoritesContext';
import { useAuth } from '../../spotify/AuthContext';
import type { PlaylistRef, TrackRef } from '../../spotify/types';
import { useTransfers } from '../../transfers/TransfersContext';
import { Button, Chip, Empty, ErrorText, Muted } from '../../ui/components';
import { PlaylistRow, TrackRow } from '../../ui/rows';
import { SendSheet, type SendRequest } from '../../ui/SendSheet';
import { useTheme } from '../../ui/theme';

type Tab = 'liked' | 'playlists' | 'favorites';

function usePaged<T>(load: (offset: number) => Promise<{ items: T[]; nextOffset: number | null; total: number }>, enabled: boolean) {
  const [items, setItems] = useState<T[]>([]);
  const [next, setNext] = useState<number | null>(0);
  const [total, setTotal] = useState<number | null>(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);

  const fetchMore = useCallback(
    async (reset = false) => {
      const offset = reset ? 0 : next;
      if (offset === null || loading) return;
      setLoading(true);
      setError(null);
      try {
        const page = await load(offset);
        setItems((prev) => (reset ? page.items : [...prev, ...page.items]));
        setNext(page.nextOffset);
        setTotal(page.total);
      } catch (e) {
        setError(e instanceof Error ? e.message : String(e));
      } finally {
        setLoading(false);
      }
    },
    [load, next, loading],
  );

  useEffect(() => {
    if (enabled && total === null && !loading && !error) fetchMore(true);
  }, [enabled, total, loading, error, fetchMore]);

  return { items, total, loading, error, more: () => fetchMore(false), reload: () => fetchMore(true), hasMore: next !== null };
}

export default function Library() {
  const t = useTheme();
  const { api, user } = useAuth();
  const fav = useFavorites();
  const transfers = useTransfers();
  const [tab, setTab] = useState<Tab>('liked');
  const [send, setSend] = useState<SendRequest | null>(null);

  const liked = usePaged<TrackRef>(useCallback((o) => api.savedTracks(o), [api]), tab === 'liked');
  const lists = usePaged<PlaylistRef>(useCallback((o) => api.myPlaylists(user?.id, o), [api, user?.id]), tab === 'playlists');

  const sendTrack = (track: TrackRef, folder = 'Curtidas') =>
    setSend({ tracks: [track], suggestedFolder: folder, label: `${track.title} — ${track.artists.join(', ')}` });
  const openPlaylist = (p: PlaylistRef) => router.push({ pathname: '/playlist/[id]', params: { id: p.id, name: p.name } });

  const favTracks = Object.values(fav.tracks);
  const favLists = Object.values(fav.playlists);

  const sendFavorites = async () => {
    if (!favTracks.length && !favLists.length) return;
    let queued = 0;
    try {
      if (favTracks.length) queued += transfers.enqueue(favTracks, 'Preferidas');
      for (const p of favLists) queued += transfers.enqueue(await api.allPlaylistTracks(p.id), p.name);
      Alert.alert('Na fila', `${queued} música(s) na fila. Acompanhe na aba Downloads.`);
    } catch (e) {
      Alert.alert('Não deu para pôr tudo na fila', e instanceof Error ? e.message : String(e));
    }
  };

  const header = (
    <View style={{ padding: 12 }}>
      <ScrollView horizontal showsHorizontalScrollIndicator={false}>
        <Chip label="Curtidas" active={tab === 'liked'} onPress={() => setTab('liked')} />
        <Chip label="Playlists" active={tab === 'playlists'} onPress={() => setTab('playlists')} />
        <Chip label={`Preferidas (${favTracks.length + favLists.length})`} active={tab === 'favorites'} onPress={() => setTab('favorites')} />
      </ScrollView>
      {tab === 'liked' && liked.total !== null ? (
        <View style={{ marginTop: 8 }}>
          <Muted>{liked.total} músicas curtidas. Toque em ⤓ para enviar uma, ou envie as carregadas de uma vez.</Muted>
          <Button
            title={`Enviar as ${liked.items.length} carregadas para "Curtidas"`}
            kind="secondary"
            disabled={!liked.items.length}
            onPress={() => setSend({ tracks: liked.items, suggestedFolder: 'Curtidas', label: `${liked.items.length} músicas curtidas` })}
          />
        </View>
      ) : null}
      {tab === 'favorites' ? (
        <View style={{ marginTop: 8 }}>
          <Muted>
            As preferidas ficam só neste celular. As faixas vão para a pasta "Preferidas" e cada playlist para uma pasta com o nome dela.
          </Muted>
          <Button title="Enviar todas as preferidas" onPress={sendFavorites} disabled={!favTracks.length && !favLists.length} />
        </View>
      ) : null}
      <ErrorText>{tab === 'liked' ? liked.error : tab === 'playlists' ? lists.error : null}</ErrorText>
    </View>
  );

  const footer = (loading: boolean) => (loading ? <ActivityIndicator style={{ margin: 16 }} color={t.accent} /> : undefined);

  return (
    <View style={{ flex: 1, backgroundColor: t.bg }}>
      {tab === 'liked' ? (
        <FlatList
          data={liked.items}
          keyExtractor={(x) => x.id}
          ListHeaderComponent={header}
          renderItem={({ item }) => <TrackRow track={item} onSend={(tr) => sendTrack(tr)} />}
          onEndReached={() => liked.hasMore && liked.more()}
          onEndReachedThreshold={0.5}
          ListFooterComponent={footer(liked.loading)}
          ListEmptyComponent={liked.loading ? undefined : <Empty text="Nenhuma música curtida." />}
          refreshControl={<RefreshControl refreshing={false} onRefresh={liked.reload} />}
        />
      ) : tab === 'playlists' ? (
        <FlatList
          data={lists.items}
          keyExtractor={(x) => x.id}
          ListHeaderComponent={header}
          renderItem={({ item }) => <PlaylistRow playlist={item} onOpen={openPlaylist} />}
          onEndReached={() => lists.hasMore && lists.more()}
          onEndReachedThreshold={0.5}
          ListFooterComponent={footer(lists.loading)}
          ListEmptyComponent={lists.loading ? undefined : <Empty text="Nenhuma playlist." />}
          refreshControl={<RefreshControl refreshing={false} onRefresh={lists.reload} />}
        />
      ) : (
        <FlatList
          data={[...favLists.map((p) => ({ kind: 'p' as const, p })), ...favTracks.map((tr) => ({ kind: 't' as const, tr }))]}
          keyExtractor={(x) => (x.kind === 'p' ? `p:${x.p.id}` : `t:${x.tr.id}`)}
          ListHeaderComponent={header}
          renderItem={({ item }) =>
            item.kind === 'p' ? (
              <PlaylistRow playlist={item.p} onOpen={openPlaylist} />
            ) : (
              <TrackRow track={item.tr} onSend={(tr) => sendTrack(tr, 'Preferidas')} />
            )
          }
          ListEmptyComponent={<Empty text="Marque músicas e playlists com ☆ para elas aparecerem aqui." />}
        />
      )}
      <SendSheet request={send} onClose={() => setSend(null)} />
    </View>
  );
}
