// Cache de MP3 no celular (expo-file-system, API nova do SDK 58).
import { Directory, File, FileMode, Paths } from 'expo-file-system';
import type { ChunkReader } from '../device/client';

function cacheDir(): Directory {
  const dir = new Directory(Paths.document, 'audio-cache');
  if (!dir.exists) dir.create({ intermediates: true });
  return dir;
}

export function cacheFileFor(trackId: string): File {
  return new File(cacheDir(), `${trackId}.mp3`);
}

export function fileFromUri(uri: string): File {
  return new File(uri);
}

export async function downloadTo(url: string, headers: Record<string, string>, dest: File): Promise<File> {
  if (dest.exists) dest.delete();
  return File.downloadFileAsync(url, dest, { headers, idempotent: true });
}

export async function sha256Of(file: File): Promise<string> {
  return (await file.digest('SHA-256')).toLowerCase();
}

/** Leitor de blocos para o envio retomável. Chame `close()` no fim. */
export function openChunkReader(file: File): { read: ChunkReader; close: () => void } {
  const handle = file.open(FileMode.ReadOnly);
  return {
    read: async (offset, length) => {
      handle.offset = offset;
      return handle.readBytes(length);
    },
    close: () => handle.close(),
  };
}

export function deleteQuietly(uri: string | undefined): void {
  if (!uri) return;
  try {
    const f = new File(uri);
    if (f.exists) f.delete();
  } catch {
    // já foi apagado
  }
}

export function cacheSizeBytes(): number {
  try {
    return cacheDir().size ?? 0;
  } catch {
    return 0;
  }
}
