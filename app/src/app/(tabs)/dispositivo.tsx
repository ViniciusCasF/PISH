// O que está na pulseira: playlists (pastas) e músicas, com remoção.
import { router } from 'expo-router';
import { useState } from 'react';
import { Alert, Pressable, RefreshControl, SectionList, Text, View } from 'react-native';
import { useDevice } from '../../device/DeviceContext';
import type { DeviceItem } from '../../device/types';
import { Body, Button, Card, Empty, ErrorText, Muted, ProgressBar, Title } from '../../ui/components';
import { formatBytes, useTheme } from '../../ui/theme';

const ROOT = '(fora de playlist)';

export default function DeviceScreen() {
  const t = useTheme();
  const device = useDevice();
  const [open, setOpen] = useState<Record<string, boolean>>({});
  const [refreshing, setRefreshing] = useState(false);
  const connected = device.status === 'connected';

  const sections = (() => {
    const groups = new Map<string, DeviceItem[]>();
    for (const it of device.items) {
      const key = it.playlist || ROOT;
      groups.set(key, [...(groups.get(key) ?? []), it]);
    }
    return [...groups.entries()]
      .sort(([a], [b]) => (a === ROOT ? 1 : b === ROOT ? -1 : a.localeCompare(b, 'pt-BR')))
      .map(([title, items]) => ({
        title,
        size: items.reduce((s, i) => s + i.size_bytes, 0),
        count: items.length,
        data: open[title] ? items.sort((a, b) => a.path.localeCompare(b.path, 'pt-BR')) : [],
      }));
  })();

  const confirmRemoveItem = (item: DeviceItem) =>
    Alert.alert('Remover da pulseira?', `${item.artist ? item.artist + ' - ' : ''}${item.title}`, [
      { text: 'Cancelar', style: 'cancel' },
      {
        text: 'Remover',
        style: 'destructive',
        onPress: () => device.removeItem(item).catch((e) => Alert.alert('Não removeu', e.message)),
      },
    ]);

  const confirmRemovePlaylist = (name: string) =>
    Alert.alert('Remover a playlist inteira?', `A pasta "${name}" e todas as músicas dela saem do cartão.`, [
      { text: 'Cancelar', style: 'cancel' },
      {
        text: 'Remover',
        style: 'destructive',
        onPress: () => device.removePlaylist(name).catch((e) => Alert.alert('Não removeu', e.message)),
      },
    ]);

  const storage = device.state?.storage;
  const header = (
    <View style={{ padding: 12 }}>
      <Card>
        <Title>{device.info?.model ?? 'Pulseira'}</Title>
        <Body>
          {connected ? 'Conectada' : device.status === 'connecting' ? 'Conectando…' : 'Desconectada'}
          {device.info?.firmware ? ` · firmware ${device.info.firmware}` : ''}
        </Body>
        <ErrorText>{device.error}</ErrorText>
        {storage ? (
          <>
            <ProgressBar value={storage.total_bytes ? storage.used_bytes / storage.total_bytes : 0} />
            <Muted style={{ marginTop: 4 }}>
              {formatBytes(storage.used_bytes)} usados de {formatBytes(storage.total_bytes)} · {formatBytes(storage.free_bytes)} livres
              {device.state?.battery != null ? ` · bateria ${device.state.battery}%` : ''}
            </Muted>
          </>
        ) : null}
        {device.updatedAt && !connected ? (
          <Muted style={{ marginTop: 4 }}>Lista de {new Date(device.updatedAt).toLocaleString('pt-BR')} (pode estar desatualizada).</Muted>
        ) : null}
        {!device.configured ? (
          <Button title="Configurar a pulseira" onPress={() => router.push('/ajustes')} />
        ) : connected ? (
          <>
            <Button title="Atualizar" kind="secondary" onPress={device.refresh} />
            <Button title="Desconectar e encerrar o modo de download" kind="secondary" onPress={() => device.disconnect(true)} />
          </>
        ) : (
          <Button title="Conectar" onPress={device.connect} busy={device.status === 'connecting'} />
        )}
      </Card>
      <Muted>
        {device.items.length} músicas em {device.playlists.length} playlists. Cada pasta do cartão é uma playlist. Toque numa playlist para ver as
        músicas.
      </Muted>
    </View>
  );

  return (
    <View style={{ flex: 1, backgroundColor: t.bg }}>
      <SectionList
        sections={sections}
        keyExtractor={(x) => x.item_id}
        ListHeaderComponent={header}
        refreshControl={
          <RefreshControl
            refreshing={refreshing}
            onRefresh={async () => {
              setRefreshing(true);
              await (connected ? device.refresh() : device.connect());
              setRefreshing(false);
            }}
          />
        }
        renderSectionHeader={({ section }) => (
          <Pressable
            onPress={() => setOpen((o) => ({ ...o, [section.title]: !o[section.title] }))}
            onLongPress={() => connected && section.title !== ROOT && confirmRemovePlaylist(section.title)}
            accessibilityRole="button"
            accessibilityHint="Toque para abrir; segure para remover a playlist"
            style={{ flexDirection: 'row', alignItems: 'center', padding: 12, backgroundColor: t.card, borderBottomWidth: 0.5, borderColor: t.border }}
          >
            <Text style={{ color: t.text, fontWeight: '700', flex: 1 }}>
              {open[section.title] ? '▾' : '▸'} {section.title}
            </Text>
            <Muted>
              {section.count} · {formatBytes(section.size)}
            </Muted>
            {connected && section.title !== ROOT ? (
              <Pressable onPress={() => confirmRemovePlaylist(section.title)} hitSlop={10} accessibilityLabel={`Remover a playlist ${section.title}`} style={{ paddingLeft: 12 }}>
                <Text style={{ color: t.danger, fontSize: 16 }}>🗑</Text>
              </Pressable>
            ) : null}
          </Pressable>
        )}
        renderItem={({ item }) => (
          <View style={{ flexDirection: 'row', alignItems: 'center', paddingVertical: 10, paddingHorizontal: 20, borderBottomWidth: 0.5, borderColor: t.border }}>
            <View style={{ flex: 1 }}>
              <Text numberOfLines={1} style={{ color: t.text }}>
                {item.title}
              </Text>
              <Muted>
                {item.artist || 'Artista desconhecido'} · {formatBytes(item.size_bytes)}
                {item.origin === 'card' ? ' · copiada pelo computador' : ''}
              </Muted>
            </View>
            {connected ? (
              <Pressable onPress={() => confirmRemoveItem(item)} hitSlop={10} accessibilityLabel={`Remover ${item.title}`} style={{ padding: 8 }}>
                <Text style={{ color: t.danger, fontSize: 16 }}>✕</Text>
              </Pressable>
            ) : null}
          </View>
        )}
        ListEmptyComponent={<Empty text={connected ? 'O cartão está vazio.' : 'Conecte a pulseira para ver as músicas.'} />}
      />
    </View>
  );
}
