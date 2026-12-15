// Cliente da API local do modo de download (docs/10 §5).
// Não importa nada do Expo: o acesso a arquivos e o sorteio de bytes vêm de fora,
// para o mesmo código rodar no app e nos testes em Node (tests/device-client.test.ts).
import { bytesToHex } from '@noble/hashes/utils.js';
import { constantTimeEqual, makeProof, pairingKeyFromCode } from './protocol.ts';
import {
  DeviceError,
  type DeviceInfo,
  type DeviceItem,
  type DevicePlaylist,
  type DeviceState,
  type UploadMetadata,
} from './types.ts';

/** Lê `length` bytes do arquivo a partir de `offset`. */
export type ChunkReader = (offset: number, length: number) => Promise<Uint8Array>;

export interface DeviceClientOptions {
  /** "192.168.0.50:8080" (sem http://). */
  host: string;
  pairingCode: string;
  clientId: string;
  randomBytes: (n: number) => Uint8Array;
  fetchFn?: typeof fetch;
  timeoutMs?: number;
}

export interface UploadParams {
  itemId: string;
  sizeBytes: number;
  sha256: string;
  metadata: UploadMetadata;
  readChunk: ChunkReader;
  onProgress?: (sent: number, total: number) => void;
  signal?: { cancelled: boolean };
}

const MAX_RETRIES = 5;

export class DeviceClient {
  private base: string;
  private key: Uint8Array;
  private token: string | null = null;
  private fetchFn: typeof fetch;
  private timeoutMs: number;
  private opts: DeviceClientOptions;

  constructor(opts: DeviceClientOptions) {
    this.opts = opts;
    const host = opts.host.trim().replace(/^https?:\/\//, '').replace(/\/+$/, '');
    this.base = `http://${host}/api/v1`;
    this.key = pairingKeyFromCode(opts.pairingCode);
    this.fetchFn = opts.fetchFn ?? ((input, init) => fetch(input, init));
    this.timeoutMs = opts.timeoutMs ?? 15000;
  }

  get hasSession(): boolean {
    return this.token !== null;
  }

  private async request(
    method: string,
    path: string,
    init: { json?: unknown; body?: Uint8Array; headers?: Record<string, string>; auth?: boolean; retryAuth?: boolean } = {},
  ): Promise<Response> {
    const headers: Record<string, string> = { ...(init.headers ?? {}) };
    let body: BodyInit | undefined;
    if (init.json !== undefined) {
      headers['Content-Type'] = 'application/json';
      body = JSON.stringify(init.json);
    } else if (init.body) {
      body = init.body as unknown as BodyInit;
    }
    if (init.auth !== false && this.token) headers.Authorization = `Bearer ${this.token}`;

    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), this.timeoutMs);
    let resp: Response;
    try {
      resp = await this.fetchFn(this.base + path, { method, headers, body, signal: controller.signal });
    } finally {
      clearTimeout(timer);
    }

    // Token expirado (15 min sem uso, ou a pulseira reiniciou): abre outra sessão e repete uma vez.
    if (resp.status === 401 && init.auth !== false && init.retryAuth !== false && this.token) {
      this.token = null;
      await this.openSession();
      return this.request(method, path, { ...init, retryAuth: false });
    }
    if (resp.status >= 400) {
      let data: { code?: string; message?: string; detail?: string } = {};
      try {
        data = await resp.json();
      } catch {
        // corpo vazio (ex.: HEAD)
      }
      const retry = Number(resp.headers.get('Retry-After') ?? '') || undefined;
      throw new DeviceError(resp.status, data.code ?? 'error', data.message ?? data.detail ?? `HTTP ${resp.status}`, retry);
    }
    return resp;
  }

  // Sessão (§5.3) -------------------------------------------------------

  async info(): Promise<DeviceInfo> {
    return (await this.request('GET', '/info', { auth: false })).json();
  }

  async openSession(): Promise<void> {
    const challenge = await (await this.request('POST', '/session/challenge', { auth: false })).json();
    const deviceNonce: string = challenge.device_nonce;
    const clientNonce = bytesToHex(this.opts.randomBytes(16));
    const proof = makeProof(this.key, 'app', deviceNonce, clientNonce, this.opts.clientId);
    const resp = await (
      await this.request('POST', '/session', {
        auth: false,
        json: {
          client_id: this.opts.clientId,
          client_nonce: clientNonce,
          device_nonce: deviceNonce,
          client_time: new Date().toISOString().replace(/\.\d{3}Z$/, 'Z'),
          proof,
        },
      })
    ).json();
    const expected = makeProof(this.key, 'dev', clientNonce, deviceNonce);
    if (!constantTimeEqual(expected, String(resp.device_proof ?? ''))) {
      throw new DeviceError(0, 'bad_device_proof', 'Esse aparelho não provou que é a sua pulseira.');
    }
    this.token = resp.token;
  }

  async closeSession(stopMode = false): Promise<void> {
    if (!this.token) return;
    try {
      await this.request('DELETE', `/session${stopMode ? '?stop_mode=true' : ''}`, { retryAuth: false });
    } finally {
      this.token = null;
    }
  }

  private async ensureSession(): Promise<void> {
    if (!this.token) await this.openSession();
  }

  // Consultas -----------------------------------------------------------

  async state(): Promise<DeviceState> {
    await this.ensureSession();
    return (await this.request('GET', '/state')).json();
  }

  async items(): Promise<DeviceItem[]> {
    await this.ensureSession();
    const all: DeviceItem[] = [];
    let cursor: string | null = '0';
    while (cursor !== null) {
      const page: { items: DeviceItem[]; next_cursor: string | null } = await (
        await this.request('GET', `/items?cursor=${encodeURIComponent(cursor)}&limit=200`)
      ).json();
      all.push(...page.items);
      cursor = page.next_cursor ?? null;
    }
    return all;
  }

  async playlists(): Promise<DevicePlaylist[]> {
    await this.ensureSession();
    return (await (await this.request('GET', '/playlists')).json()).playlists;
  }

  async deleteItem(itemId: string, changeId: string): Promise<void> {
    await this.ensureSession();
    await this.request('DELETE', `/items/${encodeURIComponent(itemId)}`, { headers: { 'X-Change-Id': changeId } });
  }

  async deletePlaylist(name: string, changeId: string): Promise<void> {
    await this.ensureSession();
    await this.request('DELETE', `/playlists/${encodeURIComponent(name)}`, { headers: { 'X-Change-Id': changeId } });
  }

  // Envio retomável (§5.5) ----------------------------------------------

  async upload(p: UploadParams): Promise<DeviceItem> {
    await this.ensureSession();
    const created = await (
      await this.request('POST', '/uploads', {
        headers: { 'X-Change-Id': bytesToHex(this.opts.randomBytes(16)) },
        json: { kind: 'media', item_id: p.itemId, size_bytes: p.sizeBytes, sha256: p.sha256, metadata: p.metadata },
      })
    ).json();
    if (created.status === 'already_present') {
      p.onProgress?.(p.sizeBytes, p.sizeBytes);
      return created.item;
    }
    const uploadId: string = created.upload_id;
    const chunk: number = created.chunk_bytes ?? 262144;
    let offset: number = created.offset ?? 0;
    let failures = 0;
    p.onProgress?.(offset, p.sizeBytes);

    while (offset < p.sizeBytes) {
      if (p.signal?.cancelled) {
        // Fica o parcial na pulseira: a próxima tentativa continua de onde parou.
        throw new DeviceError(0, 'cancelled', 'Envio cancelado.');
      }
      try {
        const bytes = await p.readChunk(offset, Math.min(chunk, p.sizeBytes - offset));
        const resp = await this.request('PATCH', `/uploads/${uploadId}`, {
          body: bytes,
          headers: { 'Upload-Offset': String(offset), 'Content-Type': 'application/offset+octet-stream' },
        });
        offset = Number(resp.headers.get('Upload-Offset') ?? offset + bytes.length);
        failures = 0;
      } catch (err) {
        const retriable = !(err instanceof DeviceError) || err.status === 409 || err.status === 503;
        failures += 1;
        if (!retriable || failures > MAX_RETRIES) throw err;
        const wait = err instanceof DeviceError && err.retryAfter ? err.retryAfter * 1000 : 500 * failures;
        await new Promise((r) => setTimeout(r, wait));
        offset = await this.uploadOffset(uploadId);
      }
      p.onProgress?.(offset, p.sizeBytes);
    }
    const done = await (await this.request('POST', `/uploads/${uploadId}/complete`)).json();
    return done.item;
  }

  private async uploadOffset(uploadId: string): Promise<number> {
    const resp = await this.request('HEAD', `/uploads/${uploadId}`);
    return Number(resp.headers.get('Upload-Offset') ?? '0');
  }
}
