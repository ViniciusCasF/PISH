import * as Clipboard from 'expo-clipboard';
import { useEffect, useState } from 'react';
import { Alert, ScrollView, Switch, View } from 'react-native';
import { useSafeAreaInsets } from 'react-native-safe-area-context';
import { useSettings, type Settings } from '../settings/SettingsContext';
import { runningInExpoGo, useAuth } from '../spotify/AuthContext';
import { useTransfers } from '../transfers/TransfersContext';
import { cacheSizeBytes } from '../transfers/files';
import { Body, Button, Card, Field, Muted, Title } from '../ui/components';
import { formatBytes, useTheme } from '../ui/theme';

export default function SettingsScreen() {
  const t = useTheme();
  const insets = useSafeAreaInsets();
  const { settings, update } = useSettings();
  const auth = useAuth();
  const transfers = useTransfers();
  const [draft, setDraft] = useState<Settings>(settings);
  const [checking, setChecking] = useState(false);

  useEffect(() => setDraft(settings), [settings]);
  const set = (k: keyof Settings) => (v: string) => setDraft((d) => ({ ...d, [k]: v }));

  const save = async () => {
    await update({
      spotifyClientId: draft.spotifyClientId.trim(),
      audioServerUrl: draft.audioServerUrl.trim(),
      audioServerToken: draft.audioServerToken.trim(),
      deviceHost: draft.deviceHost.trim(),
      devicePairingCode: draft.devicePairingCode.trim(),
    });
    Alert.alert('Salvo', 'Ajustes salvos.');
  };

  const testServer = async () => {
    setChecking(true);
    try {
      await save();
      Alert.alert('Servidor de áudio', await transfers.checkProvider());
    } catch (e) {
      Alert.alert('Servidor de áudio', e instanceof Error ? e.message : String(e));
    } finally {
      setChecking(false);
    }
  };

  return (
    <ScrollView style={{ backgroundColor: t.bg }} contentContainerStyle={{ padding: 16, paddingBottom: 16 + insets.bottom + 24 }} keyboardShouldPersistTaps="handled">
      <Card>
        <Title>Spotify</Title>
        <Field
          label="Client ID"
          value={draft.spotifyClientId}
          onChangeText={set('spotifyClientId')}
          hint="Do app criado no Spotify Developer. Não é segredo (o login usa PKCE)."
        />
        <Muted>Redirect URI para cadastrar no Spotify Developer:</Muted>
        <Body style={{ marginVertical: 4 }} selectable>
          {auth.redirectUri}
        </Body>
        <Button title="Copiar o redirect URI" kind="secondary" onPress={() => Clipboard.setStringAsync(auth.redirectUri)} />
        <Muted style={{ marginTop: 4 }}>
          {runningInExpoGo
            ? 'Rodando no Expo Go: este endereço muda quando o IP do computador muda; cadastre de novo se mudar.'
            : 'Rodando na build do app: o endereço é fixo.'}
        </Muted>
        {auth.loggedIn ? (
          <>
            <Muted style={{ marginTop: 8 }}>
              Conta: {auth.user?.displayName ?? '…'}
              {auth.user?.product ? ` (${auth.user.product})` : ''}
            </Muted>
            <Button title="Sair do Spotify" kind="danger" onPress={auth.logout} />
          </>
        ) : null}
      </Card>

      <Card>
        <Title>Servidor de áudio</Title>
        <Field
          label="Endereço"
          placeholder="http://192.168.0.10:8700"
          value={draft.audioServerUrl}
          onChangeText={set('audioServerUrl')}
          keyboardType="url"
          hint="O computador da equipe, na mesma rede Wi-Fi. O servidor mostra o endereço ao iniciar."
        />
        <Field label="Token (se o servidor pedir)" value={draft.audioServerToken} onChangeText={set('audioServerToken')} secureTextEntry />
        <Button title="Salvar e testar" kind="secondary" onPress={testServer} busy={checking} />
      </Card>

      <Card>
        <Title>Pulseira</Title>
        <Field
          label="Endereço (IP:porta)"
          placeholder="192.168.0.50:8080"
          value={draft.deviceHost}
          onChangeText={set('deviceHost')}
          keyboardType="url"
          hint="A pulseira mostra na tela ao entrar no modo de download. O simulador mostra no terminal."
        />
        <Field
          label="Código de pareamento"
          value={draft.devicePairingCode}
          onChangeText={set('devicePairingCode')}
          keyboardType="number-pad"
          secureTextEntry
          hint="Protótipo: código mostrado pela pulseira (ou pelo simulador). Depois virá do pareamento por Bluetooth."
        />
        <View style={{ flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', marginVertical: 8 }}>
          <Body style={{ flex: 1 }}>Enviar à pulseira assim que o MP3 chegar</Body>
          <Switch value={settings.autoSend} onValueChange={(v) => update({ autoSend: v })} />
        </View>
        <Muted>Este celular: {settings.clientId}</Muted>
      </Card>

      <Button title="Salvar" onPress={save} />
      <Muted style={{ marginTop: 12 }}>MP3 guardados no celular: {formatBytes(cacheSizeBytes())}</Muted>
    </ScrollView>
  );
}
