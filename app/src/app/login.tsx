import { Redirect, router } from 'expo-router';
import { useState } from 'react';
import { ScrollView, View } from 'react-native';
import { SafeAreaView } from 'react-native-safe-area-context';
import { useSettings } from '../settings/SettingsContext';
import { useAuth } from '../spotify/AuthContext';
import { Body, Button, Card, ErrorText, Muted, Title } from '../ui/components';
import { useTheme } from '../ui/theme';

export default function Login() {
  const t = useTheme();
  const auth = useAuth();
  const { settings } = useSettings();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);

  if (auth.ready && auth.loggedIn) return <Redirect href="/" />;

  const login = async () => {
    setBusy(true);
    setError(null);
    try {
      await auth.login();
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
    } finally {
      setBusy(false);
    }
  };

  return (
    <SafeAreaView style={{ flex: 1, backgroundColor: t.bg }}>
      <ScrollView contentContainerStyle={{ padding: 20, flexGrow: 1, justifyContent: 'center' }}>
        <View style={{ marginBottom: 24 }}>
          <Title>SoundWatch</Title>
          <Body>Entre com o Spotify para ver as suas curtidas e playlists e mandar músicas para a pulseira.</Body>
        </View>
        <Button title="Entrar com o Spotify" onPress={login} busy={busy || auth.authPending || !auth.ready} disabled={!settings.spotifyClientId} />
        {!settings.spotifyClientId ? (
          <ErrorText>Falta o Client ID do app no Spotify Developer. Informe em Ajustes.</ErrorText>
        ) : null}
        <ErrorText>{error ?? auth.authError}</ErrorText>
        <Button title="Ajustes" kind="secondary" onPress={() => router.push('/ajustes')} />
        <Card>
          <Muted>
            Protótipo: no modo de desenvolvimento do Spotify, só entram as contas cadastradas em User Management (até 5).
            Redirect URI deste app: {auth.redirectUri}
          </Muted>
        </Card>
      </ScrollView>
    </SafeAreaView>
  );
}
