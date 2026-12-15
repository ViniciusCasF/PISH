// Busca no catálogo do Spotify (no modo de desenvolvimento, 10 resultados por página).
import { router } from 'expo-router';
import { useState } from 'react';
import { ActivityIndicator, FlatList, View } from 'react-native';
import { useAuth } from '../../spotify/AuthContext';
import type { PlaylistRef, TrackRef } from '../../spotify/types';
import { Button, Chip, Empty, ErrorText, Field } from '../../ui/components';
import { PlaylistRow, TrackRow } from '../../ui/rows';
import { SendSheet, type SendRequest } from '../../ui/SendSheet';
import { useTheme } from '../../ui/theme';

type Kind = 'tracks' | 'playlists';

export default function Search() {
  const t = useTheme();
  const { api } = useAuth();
  const [query, setQuery] = useState('');
  const [kind, setKind] = useState<Kind>('tracks');
  const [tracks, setTracks] = useState<TrackRef[]>([]);
  const [playlists, setPlaylists] = useState<PlaylistRef[]>([]);
  const [next, setNext] = useState<{ tracks: number | null; playlists: number | null }>({ tracks: null, playlists: null });
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [searched, setSearched] = useState('');
  const [send, setSend] = useState<SendRequest | null>(null);

  const run = async (more = false) => {
    const q = more ? searched : query.trim();
    if (!q) return;
    const offset = more ? (next[kind] ?? 0) : 0;
    setLoading(true);
    setError(null);
    try {
      const r = await api.search(q, offset);
      if (more) {
        if (kind === 'tracks') setTracks((prev) => [...prev, ...r.tracks.items]);
        else setPlaylists((prev) => [...prev, ...r.playlists.items]);
        setNext((n) => ({ ...n, [kind]: kind === 'tracks' ? r.tracks.nextOffset : r.playlists.nextOffset }));
      } else {
        setTracks(r.tracks.items);
        setPlaylists(r.playlists.items);
        setNext({ tracks: r.tracks.nextOffset, playlists: r.playlists.nextOffset });
        setSearched(q);
      }
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
    } finally {
      setLoading(false);
    }
  };

  const header = (
    <View style={{ padding: 12 }}>
      <Field
        label="Buscar no Spotify"
        placeholder="Música, artista ou playlist"
        value={query}
        onChangeText={setQuery}
        onSubmitEditing={() => run()}
        returnKeyType="search"
        autoCapitalize="sentences"
      />
      <View style={{ flexDirection: 'row', marginBottom: 8 }}>
        <Chip label="Músicas" active={kind === 'tracks'} onPress={() => setKind('tracks')} />
        <Chip label="Playlists" active={kind === 'playlists'} onPress={() => setKind('playlists')} />
      </View>
      <Button title="Buscar" onPress={() => run()} busy={loading && !searched} disabled={!query.trim()} />
      <ErrorText>{error}</ErrorText>
    </View>
  );

  const footer = (
    <View style={{ padding: 12 }}>
      {loading ? (
        <ActivityIndicator color={t.accent} />
      ) : next[kind] !== null && searched ? (
        <Button title="Mais resultados" kind="secondary" onPress={() => run(true)} />
      ) : null}
    </View>
  );

  return (
    <View style={{ flex: 1, backgroundColor: t.bg }}>
      {kind === 'tracks' ? (
        <FlatList
          data={tracks}
          keyExtractor={(x, i) => `${x.id}:${i}`}
          keyboardShouldPersistTaps="handled"
          ListHeaderComponent={header}
          ListFooterComponent={footer}
          renderItem={({ item }) => (
            <TrackRow
              track={item}
              onSend={(tr) => setSend({ tracks: [tr], suggestedFolder: 'Busca', label: `${tr.title} — ${tr.artists.join(', ')}` })}
            />
          )}
          ListEmptyComponent={searched && !loading ? <Empty text="Nada encontrado." /> : undefined}
        />
      ) : (
        <FlatList
          data={playlists}
          keyExtractor={(x, i) => `${x.id}:${i}`}
          keyboardShouldPersistTaps="handled"
          ListHeaderComponent={header}
          ListFooterComponent={footer}
          renderItem={({ item }) => (
            <PlaylistRow playlist={item} onOpen={(p) => router.push({ pathname: '/playlist/[id]', params: { id: p.id, name: p.name } })} />
          )}
          ListEmptyComponent={searched && !loading ? <Empty text="Nada encontrado." /> : undefined}
        />
      )}
      <SendSheet request={send} onClose={() => setSend(null)} />
    </View>
  );
}
