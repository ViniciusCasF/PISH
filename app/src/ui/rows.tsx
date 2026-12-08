// Linhas de faixa e de playlist, com a estrela das preferidas.
import { Pressable, StyleSheet, Text, View } from 'react-native';
import { useFavorites } from '../favorites/FavoritesContext';
import type { PlaylistRef, TrackRef } from '../spotify/types';
import { Artwork } from './components';
import { formatDuration, useTheme } from './theme';

function Star({ on, onPress, label }: { on: boolean; onPress: () => void; label: string }) {
  const t = useTheme();
  return (
    <Pressable
      onPress={onPress}
      hitSlop={12}
      accessibilityRole="button"
      accessibilityLabel={on ? `Tirar ${label} das preferidas` : `Marcar ${label} como preferida`}
      style={styles.icon}
    >
      <Text style={{ fontSize: 22, color: on ? t.warn : t.muted }}>{on ? '★' : '☆'}</Text>
    </Pressable>
  );
}

export function TrackRow({ track, onSend }: { track: TrackRef; onSend: (t: TrackRef) => void }) {
  const t = useTheme();
  const fav = useFavorites();
  return (
    <View style={[styles.row, { borderColor: t.border }]}>
      <Artwork uri={track.imageUrl} />
      <View style={styles.text}>
        <Text numberOfLines={1} style={{ color: t.text, fontSize: 15, fontWeight: '600' }}>
          {track.title}
        </Text>
        <Text numberOfLines={1} style={{ color: t.muted, fontSize: 13 }}>
          {track.artists.join(', ')}
          {track.durationMs ? ` · ${formatDuration(track.durationMs)}` : ''}
        </Text>
      </View>
      <Star on={fav.isTrackFav(track.id)} onPress={() => fav.toggleTrack(track)} label={track.title} />
      <Pressable
        onPress={() => onSend(track)}
        hitSlop={12}
        accessibilityRole="button"
        accessibilityLabel={`Enviar ${track.title} à pulseira`}
        style={styles.icon}
      >
        <Text style={{ fontSize: 22, color: t.accent }}>⤓</Text>
      </Pressable>
    </View>
  );
}

export function PlaylistRow({ playlist, onOpen }: { playlist: PlaylistRef; onOpen: (p: PlaylistRef) => void }) {
  const t = useTheme();
  const fav = useFavorites();
  return (
    <Pressable
      onPress={() => onOpen(playlist)}
      accessibilityRole="button"
      style={({ pressed }) => [styles.row, { borderColor: t.border, opacity: pressed ? 0.7 : 1 }]}
    >
      <Artwork uri={playlist.imageUrl} />
      <View style={styles.text}>
        <Text numberOfLines={1} style={{ color: t.text, fontSize: 15, fontWeight: '600' }}>
          {playlist.name}
        </Text>
        <Text numberOfLines={1} style={{ color: t.muted, fontSize: 13 }}>
          {[playlist.owner, playlist.trackCount != null ? `${playlist.trackCount} músicas` : null].filter(Boolean).join(' · ')}
        </Text>
      </View>
      <Star on={fav.isPlaylistFav(playlist.id)} onPress={() => fav.togglePlaylist(playlist)} label={playlist.name} />
    </Pressable>
  );
}

const styles = StyleSheet.create({
  row: { flexDirection: 'row', alignItems: 'center', paddingVertical: 8, paddingHorizontal: 12, borderBottomWidth: StyleSheet.hairlineWidth },
  text: { flex: 1, marginHorizontal: 12 },
  icon: { width: 40, height: 44, alignItems: 'center', justifyContent: 'center' },
});
