// Tipos da API local do dispositivo (docs/10 §5 e §5.8).

export interface DeviceInfo {
  model: string;
  device_id?: string;
  api: number;
  tls: boolean;
  firmware?: string;
}

export interface DeviceState {
  firmware?: string;
  applied_version?: number;
  items_count: number;
  playlists_count?: number;
  storage: { total_bytes: number; used_bytes: number; free_bytes: number };
  battery: number | null;
  charging: boolean | null;
}

export interface DeviceItem {
  item_id: string;
  path: string;
  /** Pasta (playlist). Vazio = raiz, que só aparece em "Todas as músicas". */
  playlist: string;
  title: string;
  artist: string;
  size_bytes: number;
  sha256: string | null;
  origin: string;
  pinned: boolean;
  duration_ms?: number | null;
  source_id?: string | null;
}

export interface DevicePlaylist {
  playlist_id: string;
  name: string;
  item_count: number;
  size_bytes: number;
}

export interface UploadMetadata {
  title: string;
  artist: string;
  playlist: string;
  duration_ms?: number;
  origin: string;
  source_id?: string;
  pinned?: boolean;
}

export class DeviceError extends Error {
  status: number;
  code: string;
  retryAfter?: number;

  constructor(status: number, code: string, message: string, retryAfter?: number) {
    super(message);
    this.status = status;
    this.code = code;
    this.retryAfter = retryAfter;
  }
}

/** Mensagem curta, em pt-BR, para os códigos do §5.6. */
export function describeDeviceError(err: unknown): string {
  if (err instanceof DeviceError) {
    switch (err.status) {
      case 401:
        return 'A pulseira recusou a sessão. Confira o código de pareamento.';
      case 423:
        return 'Outro celular está conectado à pulseira.';
      case 429:
        return `Muitas tentativas. Espere ${err.retryAfter ?? 'alguns'} s.`;
      case 507:
        return 'Sem espaço no cartão da pulseira.';
      case 415:
        return 'A pulseira não aceita esse formato de arquivo.';
      case 422:
        return 'O arquivo chegou corrompido (SHA-256 não confere).';
      default:
        return err.message || `Erro ${err.status} da pulseira.`;
    }
  }
  if (err instanceof Error) {
    if (err.name === 'AbortError') return 'A pulseira não respondeu a tempo.';
    return `Sem conexão com a pulseira (${err.message}).`;
  }
  return String(err);
}
