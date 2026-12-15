// Fila de downloads e envios: servidor de áudio → celular → pulseira.
import { Alert, FlatList, Pressable, Text, View } from 'react-native';
import { useDevice } from '../../device/DeviceContext';
import { useSettings } from '../../settings/SettingsContext';
import { useTransfers, type TransferState, type TransferTask } from '../../transfers/TransfersContext';
import { Artwork, Button, Card, Empty, Muted, ProgressBar } from '../../ui/components';
import { formatBytes, useTheme } from '../../ui/theme';

const LABEL: Record<TransferState, string> = {
  waiting: 'Na fila',
  server: 'No servidor',
  fetching: 'Baixando para o celular',
  ready: 'No celular',
  sending: 'Enviando à pulseira',
  done: 'Na pulseira',
  error: 'Falhou',
};

function TaskRow({ task }: { task: TransferTask }) {
  const t = useTheme();
  const { retry, remove } = useTransfers();
  const color = task.state === 'error' ? t.danger : task.state === 'done' ? t.accent : t.muted;
  const busy = task.state === 'server' || task.state === 'fetching' || task.state === 'sending';
  return (
    <View style={{ flexDirection: 'row', padding: 12, borderBottomWidth: 0.5, borderColor: t.border, alignItems: 'center' }}>
      <Artwork uri={task.track.imageUrl} size={44} />
      <View style={{ flex: 1, marginHorizontal: 12 }}>
        <Text numberOfLines={1} style={{ color: t.text, fontWeight: '600' }}>
          {task.track.title}
        </Text>
        <Text numberOfLines={1} style={{ color: t.muted, fontSize: 13 }}>
          {task.track.artists.join(', ')} · pasta "{task.playlist}"
        </Text>
        <Text numberOfLines={2} style={{ color, fontSize: 13, marginTop: 2 }}>
          {LABEL[task.state]}
          {task.message ? ` · ${task.message}` : ''}
          {task.sizeBytes && task.state !== 'done' ? ` · ${formatBytes(task.sizeBytes)}` : ''}
        </Text>
        {task.state === 'sending' ? <ProgressBar value={task.progress} /> : null}
      </View>
      {task.state === 'error' ? (
        <Pressable onPress={() => retry(task.id)} hitSlop={10} accessibilityLabel="Tentar de novo" style={{ padding: 8 }}>
          <Text style={{ color: t.accent, fontSize: 20 }}>↻</Text>
        </Pressable>
      ) : null}
      {!busy ? (
        <Pressable onPress={() => remove(task.id)} hitSlop={10} accessibilityLabel="Tirar da fila" style={{ padding: 8 }}>
          <Text style={{ color: t.muted, fontSize: 18 }}>✕</Text>
        </Pressable>
      ) : null}
    </View>
  );
}

export default function Downloads() {
  const t = useTheme();
  const { tasks, providerName, clearFinished, sendReady } = useTransfers();
  const device = useDevice();
  const { settings } = useSettings();
  const ready = tasks.filter((x) => x.state === 'ready').length;
  const done = tasks.filter((x) => x.state === 'done').length;
  const failed = tasks.filter((x) => x.state === 'error').length;

  const onSendReady = () => {
    if (device.status !== 'connected') {
      Alert.alert('Pulseira desconectada', 'Conecte a pulseira na aba Pulseira e tente de novo.');
      return;
    }
    sendReady();
  };

  return (
    <View style={{ flex: 1, backgroundColor: t.bg }}>
      <FlatList
        data={[...tasks].sort((a, b) => a.createdAt - b.createdAt)}
        keyExtractor={(x) => x.id}
        ListHeaderComponent={
          <View style={{ padding: 12 }}>
            <Card>
              <Muted>
                Fonte do áudio: {providerName ?? 'não configurada (Ajustes)'} · pulseira:{' '}
                {device.status === 'connected' ? 'conectada' : 'desconectada'}
              </Muted>
              <Muted style={{ marginTop: 4 }}>
                {tasks.length} na lista · {ready} no celular · {done} na pulseira · {failed} com falha
              </Muted>
              {!settings.autoSend || device.status !== 'connected' ? (
                <Muted style={{ marginTop: 4 }}>
                  {settings.autoSend
                    ? 'O que estiver no celular vai sozinho quando a pulseira conectar.'
                    : 'Envio automático desligado: use o botão abaixo.'}
                </Muted>
              ) : null}
              {ready ? <Button title={`Enviar ${ready} à pulseira agora`} onPress={onSendReady} /> : null}
              {done ? <Button title="Limpar concluídas" kind="secondary" onPress={clearFinished} /> : null}
            </Card>
          </View>
        }
        renderItem={({ item }) => <TaskRow task={item} />}
        ListEmptyComponent={<Empty text="Nada na fila. Escolha músicas na Biblioteca ou na Busca e toque em ⤓." />}
      />
    </View>
  );
}
