// Ajustes do app: Client ID do Spotify, servidor de áudio e pulseira.
import { bytesToHex } from '@noble/hashes/utils.js';
import { getRandomBytes } from 'expo-crypto';
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import { loadJson, loadSecret, saveJson, saveSecret } from '../lib/storage';

export interface Settings {
  spotifyClientId: string;
  /** Ex.: http://192.168.0.10:8700 */
  audioServerUrl: string;
  audioServerToken: string;
  /** Ex.: 192.168.0.50:8080 (IP e porta que a pulseira ou o simulador mostram). */
  deviceHost: string;
  devicePairingCode: string;
  /** Envia à pulseira assim que o MP3 chega, se ela estiver conectada. */
  autoSend: boolean;
  /** Identifica este celular na sessão com a pulseira. */
  clientId: string;
}

const DEFAULTS: Settings = {
  spotifyClientId: process.env.EXPO_PUBLIC_SPOTIFY_CLIENT_ID ?? '',
  audioServerUrl: process.env.EXPO_PUBLIC_AUDIO_SERVER_URL ?? '',
  audioServerToken: '',
  deviceHost: process.env.EXPO_PUBLIC_DEVICE_HOST ?? '',
  devicePairingCode: '',
  autoSend: true,
  clientId: '',
};

const PUBLIC_KEY = 'settings.v1';
const SECRET_KEYS = { audioServerToken: 'audioServerToken', devicePairingCode: 'devicePairingCode' } as const;

interface SettingsValue {
  settings: Settings;
  loaded: boolean;
  update: (patch: Partial<Settings>) => Promise<void>;
}

const Ctx = createContext<SettingsValue | null>(null);

export function SettingsProvider({ children }: { children: ReactNode }) {
  const [settings, setSettings] = useState<Settings>(DEFAULTS);
  const [loaded, setLoaded] = useState(false);

  useEffect(() => {
    (async () => {
      const stored = await loadJson<Partial<Settings>>(PUBLIC_KEY, {});
      const merged: Settings = { ...DEFAULTS, ...stored };
      // Campos vazios voltam ao padrão do .env (útil ao trocar de computador).
      for (const k of ['spotifyClientId', 'audioServerUrl', 'deviceHost'] as const) {
        if (!merged[k]) merged[k] = DEFAULTS[k];
      }
      merged.audioServerToken = (await loadSecret(SECRET_KEYS.audioServerToken)) ?? '';
      merged.devicePairingCode = (await loadSecret(SECRET_KEYS.devicePairingCode)) ?? '';
      if (!merged.clientId) {
        merged.clientId = 'c-' + bytesToHex(getRandomBytes(6));
        await saveJson(PUBLIC_KEY, { ...stored, clientId: merged.clientId });
      }
      setSettings(merged);
      setLoaded(true);
    })();
  }, []);

  const current = useRef(settings);
  current.current = settings;

  const update = useCallback(async (patch: Partial<Settings>) => {
    const next: Settings = { ...current.current, ...patch };
    current.current = next;
    setSettings(next);
    const { audioServerToken, devicePairingCode, ...pub } = next;
    await saveJson(PUBLIC_KEY, pub);
    if ('audioServerToken' in patch) await saveSecret(SECRET_KEYS.audioServerToken, audioServerToken);
    if ('devicePairingCode' in patch) await saveSecret(SECRET_KEYS.devicePairingCode, devicePairingCode);
  }, []);

  const value = useMemo(() => ({ settings, loaded, update }), [settings, loaded, update]);
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>;
}

export function useSettings(): SettingsValue {
  const v = useContext(Ctx);
  if (!v) throw new Error('useSettings fora do SettingsProvider');
  return v;
}
