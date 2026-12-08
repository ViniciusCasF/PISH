// Destino do redirect do Spotify (soundwatch://spotify-auth). O expo-auth-session
// trata o código; esta rota só existe para o Expo Router não mostrar "página não encontrada".
import { Redirect } from 'expo-router';

export default function SpotifyAuthCallback() {
  return <Redirect href="/" />;
}
