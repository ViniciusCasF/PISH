import { DarkTheme, DefaultTheme, Stack, ThemeProvider } from 'expo-router';
import { StatusBar } from 'expo-status-bar';
import { useColorScheme } from 'react-native';
import { SafeAreaProvider } from 'react-native-safe-area-context';
import { DeviceProvider } from '../device/DeviceContext';
import { FavoritesProvider } from '../favorites/FavoritesContext';
import { SettingsProvider } from '../settings/SettingsContext';
import { AuthProvider } from '../spotify/AuthContext';
import { TransfersProvider } from '../transfers/TransfersContext';

export default function RootLayout() {
  const scheme = useColorScheme();
  return (
    <SafeAreaProvider>
      <ThemeProvider value={scheme === 'dark' ? DarkTheme : DefaultTheme}>
        <SettingsProvider>
          <AuthProvider>
            <FavoritesProvider>
              <DeviceProvider>
                <TransfersProvider>
                  <StatusBar style="auto" />
                  <Stack>
                    <Stack.Screen name="(tabs)" options={{ headerShown: false }} />
                    <Stack.Screen name="login" options={{ headerShown: false }} />
                    <Stack.Screen name="ajustes" options={{ title: 'Ajustes' }} />
                    <Stack.Screen name="playlist/[id]" options={{ title: 'Playlist' }} />
                    <Stack.Screen name="spotify-auth" options={{ headerShown: false }} />
                  </Stack>
                </TransfersProvider>
              </DeviceProvider>
            </FavoritesProvider>
          </AuthProvider>
        </SettingsProvider>
      </ThemeProvider>
    </SafeAreaProvider>
  );
}
