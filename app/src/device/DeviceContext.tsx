// Estado da pulseira (ou do dispositivo simulado) para as telas.
// A última lista conhecida fica salva, para mostrar o que está na pulseira
// mesmo longe dela.
import { bytesToHex } from '@noble/hashes/utils.js';
import { getRandomBytes } from 'expo-crypto';
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import { loadJson, saveJson } from '../lib/storage';
import { useSettings } from '../settings/SettingsContext';
import { DeviceClient } from './client';
import { describeDeviceError, type DeviceInfo, type DeviceItem, type DevicePlaylist, type DeviceState } from './types';

export type ConnectionStatus = 'disconnected' | 'connecting' | 'connected' | 'error';

interface Snapshot {
  state: DeviceState | null;
  items: DeviceItem[];
  playlists: DevicePlaylist[];
  updatedAt: number | null;
}

interface DeviceValue extends Snapshot {
  status: ConnectionStatus;
  info: DeviceInfo | null;
  error: string | null;
  configured: boolean;
  connect: () => Promise<void>;
  disconnect: (stopMode?: boolean) => Promise<void>;
  refresh: () => Promise<void>;
  removeItem: (item: DeviceItem) => Promise<void>;
  removePlaylist: (name: string) => Promise<void>;
  /** Cliente com sessão aberta, ou null se a pulseira não estiver conectada. */
  connectedClient: () => DeviceClient | null;
  /** Chame depois de enviar arquivos, para atualizar a lista. */
  onItemAdded: (item: DeviceItem) => void;
}

const SNAPSHOT_KEY = 'device.snapshot.v1';
const EMPTY: Snapshot = { state: null, items: [], playlists: [], updatedAt: null };
const Ctx = createContext<DeviceValue | null>(null);

const changeId = () => bytesToHex(getRandomBytes(16));

function groupPlaylists(items: DeviceItem[]): DevicePlaylist[] {
  const map = new Map<string, DevicePlaylist>();
  for (const it of items) {
    if (!it.playlist) continue;
    const p = map.get(it.playlist) ?? { playlist_id: it.playlist, name: it.playlist, item_count: 0, size_bytes: 0 };
    p.item_count += 1;
    p.size_bytes += it.size_bytes;
    map.set(it.playlist, p);
  }
  return [...map.values()].sort((a, b) => a.name.localeCompare(b.name, 'pt-BR'));
}

export function DeviceProvider({ children }: { children: ReactNode }) {
  const { settings } = useSettings();
  const [status, setStatus] = useState<ConnectionStatus>('disconnected');
  const [info, setInfo] = useState<DeviceInfo | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [snap, setSnap] = useState<Snapshot>(EMPTY);
  const clientRef = useRef<DeviceClient | null>(null);

  const configured = !!settings.deviceHost.trim() && !!settings.devicePairingCode.trim();

  useEffect(() => {
    loadJson<Snapshot>(SNAPSHOT_KEY, EMPTY).then(setSnap);
  }, []);

  // Mudou o endereço ou o código: a sessão antiga não vale mais.
  useEffect(() => {
    clientRef.current = null;
    setStatus('disconnected');
  }, [settings.deviceHost, settings.devicePairingCode]);

  const save = useCallback((s: Snapshot) => {
    setSnap(s);
    saveJson(SNAPSHOT_KEY, s).catch(() => undefined);
  }, []);

  const refresh = useCallback(async () => {
    const c = clientRef.current;
    if (!c) return;
    try {
      const [state, items] = await Promise.all([c.state(), c.items()]);
      save({ state, items, playlists: groupPlaylists(items), updatedAt: Date.now() });
      setError(null);
    } catch (e) {
      setError(describeDeviceError(e));
      setStatus('error');
    }
  }, [save]);

  const connect = useCallback(async () => {
    if (!configured) {
      setError('Informe o endereço e o código de pareamento da pulseira em Ajustes.');
      setStatus('error');
      return;
    }
    setStatus('connecting');
    setError(null);
    const c = new DeviceClient({
      host: settings.deviceHost,
      pairingCode: settings.devicePairingCode,
      clientId: settings.clientId,
      randomBytes: getRandomBytes,
    });
    try {
      setInfo(await c.info());
      await c.openSession();
      clientRef.current = c;
      setStatus('connected');
      await refresh();
    } catch (e) {
      clientRef.current = null;
      setError(describeDeviceError(e));
      setStatus('error');
    }
  }, [configured, settings.deviceHost, settings.devicePairingCode, settings.clientId, refresh]);

  const disconnect = useCallback(async (stopMode = false) => {
    const c = clientRef.current;
    clientRef.current = null;
    setStatus('disconnected');
    try {
      await c?.closeSession(stopMode);
    } catch {
      // a pulseira pode já ter desligado o Wi-Fi
    }
  }, []);

  const removeItem = useCallback(
    async (item: DeviceItem) => {
      const c = clientRef.current;
      if (!c) throw new Error('Conecte a pulseira para remover músicas.');
      const before = snap;
      const items = snap.items.filter((i) => i.item_id !== item.item_id);
      save({ ...snap, items, playlists: groupPlaylists(items) }); // otimista
      try {
        await c.deleteItem(item.item_id, changeId());
        await refresh();
      } catch (e) {
        save(before);
        throw new Error(describeDeviceError(e));
      }
    },
    [snap, save, refresh],
  );

  const removePlaylist = useCallback(
    async (name: string) => {
      const c = clientRef.current;
      if (!c) throw new Error('Conecte a pulseira para remover playlists.');
      const before = snap;
      const items = snap.items.filter((i) => i.playlist !== name);
      save({ ...snap, items, playlists: groupPlaylists(items) });
      try {
        await c.deletePlaylist(name, changeId());
        await refresh();
      } catch (e) {
        save(before);
        throw new Error(describeDeviceError(e));
      }
    },
    [snap, save, refresh],
  );

  const onItemAdded = useCallback((item: DeviceItem) => {
    setSnap((s) => {
      const items = [...s.items.filter((i) => i.item_id !== item.item_id), item];
      const next = { ...s, items, playlists: groupPlaylists(items), updatedAt: Date.now() };
      saveJson(SNAPSHOT_KEY, next).catch(() => undefined);
      return next;
    });
  }, []);

  const connectedClient = useCallback(() => (status === 'connected' ? clientRef.current : null), [status]);

  const value = useMemo<DeviceValue>(
    () => ({
      ...snap,
      status,
      info,
      error,
      configured,
      connect,
      disconnect,
      refresh,
      removeItem,
      removePlaylist,
      connectedClient,
      onItemAdded,
    }),
    [snap, status, info, error, configured, connect, disconnect, refresh, removeItem, removePlaylist, connectedClient, onItemAdded],
  );
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>;
}

export function useDevice(): DeviceValue {
  const v = useContext(Ctx);
  if (!v) throw new Error('useDevice fora do DeviceProvider');
  return v;
}
