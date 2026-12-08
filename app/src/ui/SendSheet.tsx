// Janela "Enviar à pulseira": escolhe a pasta (playlist) e põe as faixas na fila.
import { useEffect, useState } from 'react';
import { Alert, Modal, ScrollView, StyleSheet, View } from 'react-native';
import { useDevice } from '../device/DeviceContext';
import { safeFolderName } from '../device/protocol';
import type { TrackRef } from '../spotify/types';
import { useTransfers } from '../transfers/TransfersContext';
import { Body, Button, Chip, Field, Muted, Title } from './components';
import { useTheme } from './theme';

export interface SendRequest {
  /** Faixas já carregadas, ou uma função que carrega (ex.: playlist inteira). */
  tracks: TrackRef[] | (() => Promise<TrackRef[]>);
  suggestedFolder: string;
  label: string;
}

export function SendSheet({ request, onClose }: { request: SendRequest | null; onClose: () => void }) {
  const t = useTheme();
  const device = useDevice();
  const transfers = useTransfers();
  const [folder, setFolder] = useState('');
  const [busy, setBusy] = useState(false);

  useEffect(() => {
    if (request) setFolder(request.suggestedFolder);
  }, [request]);

  if (!request) return null;
  const existing = device.playlists.map((p) => p.name);
  const finalName = safeFolderName(folder);

  const confirm = async () => {
    if (!finalName) {
      Alert.alert('Nome da pasta', 'Escreva o nome da playlist (pasta) na pulseira.');
      return;
    }
    setBusy(true);
    try {
      const tracks = typeof request.tracks === 'function' ? await request.tracks() : request.tracks;
      const n = transfers.enqueue(tracks, finalName);
      onClose();
      Alert.alert('Na fila', n ? `${n} música(s) na fila para "${finalName}". Acompanhe na aba Downloads.` : 'Essas músicas já estão na fila ou na pulseira.');
    } catch (e) {
      Alert.alert('Não deu para enviar', e instanceof Error ? e.message : String(e));
    } finally {
      setBusy(false);
    }
  };

  return (
    <Modal visible transparent animationType="slide" onRequestClose={onClose}>
      <View style={styles.backdrop}>
        <View style={[styles.sheet, { backgroundColor: t.bg }]}>
          <Title>Enviar à pulseira</Title>
          <Body style={{ marginBottom: 12 }}>{request.label}</Body>
          <Field label="Playlist (pasta no cartão)" value={folder} onChangeText={setFolder} autoCapitalize="sentences" />
          {finalName && finalName !== folder.trim() ? <Muted>Vai ser gravada como "{finalName}".</Muted> : null}
          {existing.length ? (
            <>
              <Muted style={{ marginVertical: 6 }}>Playlists na pulseira:</Muted>
              <ScrollView horizontal showsHorizontalScrollIndicator={false} style={{ marginBottom: 12 }}>
                {existing.map((name) => (
                  <Chip key={name} label={name} active={name === finalName} onPress={() => setFolder(name)} />
                ))}
              </ScrollView>
            </>
          ) : null}
          <Button title="Pôr na fila" onPress={confirm} busy={busy} />
          <Button title="Cancelar" kind="secondary" onPress={onClose} disabled={busy} />
        </View>
      </View>
    </Modal>
  );
}

const styles = StyleSheet.create({
  backdrop: { flex: 1, justifyContent: 'flex-end', backgroundColor: 'rgba(0,0,0,0.4)' },
  sheet: { padding: 20, borderTopLeftRadius: 16, borderTopRightRadius: 16 },
});
