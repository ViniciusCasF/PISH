// Fila de transferências: pede o áudio ao provedor, baixa o MP3 para o celular
// e envia à pulseira (pasta = playlist). Uma etapa por vez, na ordem da fila.
//
//   waiting → server (o provedor está obtendo o áudio) → fetching (baixando
//   para o celular) → ready (no celular) → sending → done
//
// A fila fica salva: o que já está no celular continua lá depois de fechar o app.
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import type { AudioProvider } from '../audio/provider';
import { AudioServerProvider } from '../audio/serverProvider';
import { useDevice } from '../device/DeviceContext';
import { itemIdFor, safeFolderName } from '../device/protocol';
import { describeDeviceError } from '../device/types';
import { loadJson, saveJson } from '../lib/storage';
import { useSettings } from '../settings/SettingsContext';
import type { TrackRef } from '../spotify/types';
import { cacheFileFor, deleteQuietly, downloadTo, fileFromUri, openChunkReader, sha256Of } from './files';

export type TransferState = 'waiting' | 'server' | 'fetching' | 'ready' | 'sending' | 'done' | 'error';

export interface TransferTask {
  /** Igual ao item_id na pulseira (faixa + pasta). */
  id: string;
  track: TrackRef;
  playlist: string;
  state: TransferState;
  progress: number;
  message?: string;
  fileUri?: string;
  sha256?: string;
  sizeBytes?: number;
  createdAt: number;
}

interface TransfersValue {
  tasks: TransferTask[];
  providerName: string | null;
  /** Põe as faixas na fila, para a pasta (playlist) `folder` da pulseira. Devolve quantas entraram. */
  enqueue: (tracks: TrackRef[], folder: string) => number;
  retry: (id: string) => void;
  remove: (id: string) => void;
  clearFinished: () => void;
  /** Envia já tudo o que está pronto no celular (quando o envio automático está desligado). */
  sendReady: () => void;
  checkProvider: () => Promise<string>;
}

const KEY = 'transfers.v1';
const POLL_MS = 2000;
const SERVER_TIMEOUT_MS = 15 * 60 * 1000;
const Ctx = createContext<TransfersValue | null>(null);
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

export function TransfersProvider({ children }: { children: ReactNode }) {
  const { settings } = useSettings();
  const device = useDevice();
  const [tasks, setTasks] = useState<TransferTask[]>([]);
  const tasksRef = useRef<TransferTask[]>([]);
  const loaded = useRef(false);
  const busy = useRef(false);
  const sendNow = useRef(false);
  const [wake, setWake] = useState(0);

  const provider = useMemo<AudioProvider | null>(
    () => (settings.audioServerUrl.trim() ? new AudioServerProvider(settings.audioServerUrl, settings.audioServerToken) : null),
    [settings.audioServerUrl, settings.audioServerToken],
  );

  const commit = useCallback((next: TransferTask[]) => {
    tasksRef.current = next;
    setTasks(next);
    if (loaded.current) saveJson(KEY, next).catch(() => undefined);
  }, []);

  const patch = useCallback(
    (id: string, p: Partial<TransferTask>) => commit(tasksRef.current.map((t) => (t.id === id ? { ...t, ...p } : t))),
    [commit],
  );

  useEffect(() => {
    loadJson<TransferTask[]>(KEY, []).then((saved) => {
      // Etapas interrompidas (app fechado no meio) recomeçam.
      const fixed = saved.map((t) =>
        t.state === 'server' || t.state === 'fetching'
          ? { ...t, state: 'waiting' as const, progress: 0 }
          : t.state === 'sending'
            ? { ...t, state: 'ready' as const, progress: 0 }
            : t,
      );
      loaded.current = true;
      commit(fixed);
    });
  }, [commit]);

  const exists = (id: string) => tasksRef.current.some((t) => t.id === id);

  const download = useCallback(
    async (task: TransferTask, p: AudioProvider) => {
      patch(task.id, { state: 'server', progress: 0, message: undefined });
      let [job] = await p.request([task.track]);
      const started = Date.now();
      while (job.status === 'queued' || job.status === 'downloading') {
        if (!exists(task.id)) return;
        if (Date.now() - started > SERVER_TIMEOUT_MS) throw new Error('O servidor de áudio demorou demais.');
        patch(task.id, { message: job.status === 'queued' ? 'Na fila do servidor' : 'Servidor baixando o áudio' });
        await sleep(POLL_MS);
        job = await p.status(job.jobId);
      }
      if (job.status === 'error' || !job.file) throw new Error(job.error ?? 'O servidor não conseguiu o áudio.');

      patch(task.id, { state: 'fetching', message: 'Baixando para o celular' });
      const file = cacheFileFor(task.track.id);
      let sha = file.exists ? await sha256Of(file) : '';
      if (sha !== job.file.sha256) {
        await downloadTo(job.file.url, p.downloadHeaders(), file);
        sha = await sha256Of(file);
        if (sha !== job.file.sha256) {
          deleteQuietly(file.uri);
          throw new Error('O MP3 chegou corrompido ao celular. Tente de novo.');
        }
      }
      if (!exists(task.id)) return;
      patch(task.id, {
        state: 'ready',
        progress: 0,
        fileUri: file.uri,
        sha256: sha,
        sizeBytes: job.file.sizeBytes,
        message: 'No celular, esperando a pulseira',
      });
    },
    [patch],
  );

  const send = useCallback(
    async (task: TransferTask) => {
      const client = device.connectedClient();
      if (!client || !task.fileUri || !task.sha256 || !task.sizeBytes) return;
      const file = fileFromUri(task.fileUri);
      if (!file.exists) {
        // Outro envio da mesma faixa já apagou o cache: baixa de novo.
        patch(task.id, { state: 'waiting', fileUri: undefined, message: undefined });
        return;
      }
      patch(task.id, { state: 'sending', progress: 0, message: 'Enviando à pulseira' });
      const reader = openChunkReader(file);
      let lastUpdate = 0;
      try {
        const item = await client.upload({
          itemId: task.id,
          sizeBytes: task.sizeBytes,
          sha256: task.sha256,
          metadata: {
            title: task.track.title,
            artist: task.track.artists.join(', '),
            playlist: task.playlist,
            duration_ms: task.track.durationMs,
            origin: 'manual',
            source_id: task.track.id,
          },
          readChunk: reader.read,
          onProgress: (sent, total) => {
            const now = Date.now();
            if (now - lastUpdate > 250 || sent === total) {
              lastUpdate = now;
              patch(task.id, { progress: total ? sent / total : 0 });
            }
          },
        });
        device.onItemAdded(item);
        patch(task.id, { state: 'done', progress: 1, message: `Na pulseira: ${item.path}` });
      } finally {
        reader.close();
      }
      // Apaga o MP3 do celular se nenhuma outra tarefa precisa dele (docs/06 §7.4).
      const stillNeeded = tasksRef.current.some(
        (t) => t.id !== task.id && t.track.id === task.track.id && t.state !== 'done' && t.state !== 'error',
      );
      if (!stillNeeded) deleteQuietly(task.fileUri);
    },
    [device, patch],
  );

  // Motor da fila: uma etapa por vez.
  useEffect(() => {
    if (busy.current || !loaded.current) return;
    const list = tasksRef.current;
    const canSend = !!device.connectedClient() && (settings.autoSend || sendNow.current);
    const next =
      list.find((t) => t.state === 'waiting') ?? (canSend ? list.find((t) => t.state === 'ready') : undefined);
    if (!next) {
      if (!list.some((t) => t.state === 'ready')) sendNow.current = false;
      return;
    }
    if (next.state === 'waiting' && !provider) {
      patch(next.id, { state: 'error', message: 'Configure o servidor de áudio em Ajustes.' });
      return;
    }
    busy.current = true;
    (async () => {
      try {
        if (next.state === 'waiting') await download(next, provider!);
        else await send(next);
      } catch (e) {
        const msg = next.state === 'ready' ? describeDeviceError(e) : e instanceof Error ? e.message : String(e);
        if (exists(next.id)) patch(next.id, { state: 'error', message: msg });
      } finally {
        busy.current = false;
        setWake((n) => n + 1);
      }
    })();
  }, [tasks, wake, device, settings.autoSend, provider, download, send, patch]);

  const enqueue = useCallback(
    (tracks: TrackRef[], folder: string) => {
      const playlist = safeFolderName(folder);
      const onDevice = new Set(device.items.map((i) => i.item_id));
      const current = new Map(tasksRef.current.map((t) => [t.id, t]));
      let added = 0;
      for (const track of tracks) {
        const id = itemIdFor(track.id, playlist);
        const existing = current.get(id);
        if (existing && existing.state !== 'error') continue;
        const task: TransferTask = {
          id,
          track,
          playlist,
          state: onDevice.has(id) ? 'done' : 'waiting',
          progress: onDevice.has(id) ? 1 : 0,
          message: onDevice.has(id) ? 'Já está na pulseira' : undefined,
          createdAt: Date.now(),
        };
        current.set(id, task);
        if (task.state === 'waiting') added++;
      }
      commit([...current.values()]);
      return added;
    },
    [device.items, commit],
  );

  const retry = useCallback(
    (id: string) => {
      const t = tasksRef.current.find((x) => x.id === id);
      if (!t) return;
      const hasFile = !!t.fileUri && fileFromUri(t.fileUri).exists;
      patch(id, { state: hasFile ? 'ready' : 'waiting', progress: 0, message: undefined });
      if (hasFile) sendNow.current = true;
    },
    [patch],
  );

  const remove = useCallback(
    (id: string) => {
      const t = tasksRef.current.find((x) => x.id === id);
      const others = tasksRef.current.filter((x) => x.id !== id);
      if (t?.fileUri && !others.some((o) => o.track.id === t.track.id && o.fileUri)) deleteQuietly(t.fileUri);
      commit(others);
    },
    [commit],
  );

  const clearFinished = useCallback(() => commit(tasksRef.current.filter((t) => t.state !== 'done')), [commit]);

  const sendReady = useCallback(() => {
    sendNow.current = true;
    setWake((n) => n + 1);
  }, []);

  const checkProvider = useCallback(async () => {
    if (!provider) throw new Error('Informe o endereço do servidor de áudio.');
    return provider.check();
  }, [provider]);

  const value = useMemo<TransfersValue>(
    () => ({
      tasks,
      providerName: provider?.name ?? null,
      enqueue,
      retry,
      remove,
      clearFinished,
      sendReady,
      checkProvider,
    }),
    [tasks, provider, enqueue, retry, remove, clearFinished, sendReady, checkProvider],
  );
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>;
}

export function useTransfers(): TransfersValue {
  const v = useContext(Ctx);
  if (!v) throw new Error('useTransfers fora do TransfersProvider');
  return v;
}
