// Destino do redirect do Spotify (soundwatch://spotify-auth ou exp://.../--/spotify-auth).
// No Android, o retorno pode chegar só por aqui; então esta rota conclui o login.
import { Redirect, router, useLocalSearchParams } from 'expo-router';
import { useEffect } from 'react';
import { ActivityIndicator, View } from 'react-native';
import { useAuth } from '../spotify/AuthContext';
import { Body, Button, ErrorText } from '../ui/components';
import { useTheme } from '../ui/theme';

export default function SpotifyAuthCallback() {
  const t = useTheme();
  const auth = useAuth();
  const params = useLocalSearchParams<{ code?: string; state?: string; error?: string }>();

  useEffect(() => {
    auth.completeFromRedirect({ code: params.code, state: params.state, error: params.error });
    // Só uma vez por retorno do navegador.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [params.code, params.error]);

  if (auth.loggedIn) return <Redirect href="/" />;
  if (!params.code && !params.error) return <Redirect href="/login" />;
  return (
    <View style={{ flex: 1, alignItems: 'center', justifyContent: 'center', padding: 24, backgroundColor: t.bg }}>
      {auth.authError ? (
        <>
          <ErrorText>{auth.authError}</ErrorText>
          <Button title="Voltar" onPress={() => router.replace('/login')} />
        </>
      ) : (
        <>
          <ActivityIndicator color={t.accent} />
          <Body style={{ marginTop: 12 }}>Concluindo o login…</Body>
        </>
      )}
    </View>
  );
}
