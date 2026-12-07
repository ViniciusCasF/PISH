// Provedor de áudio que fala com o servidor do computador da equipe (server/).
// Contrato em docs/10 §9. O servidor escolhe a fonte (spotDL no protótipo).
import type { TrackRef } from '../spotify/types.ts';
import type { AudioJob, AudioProvider } from './provider.ts';

interface ServerJob {
  job_id: string;
  track_id: string;
  status: AudioJob['status'];
  error?: string | null;
  file?: { url: string; size_bytes: number; sha256: string } | null;
}

export class AudioServerProvider implements AudioProvider {
  readonly name = 'servidor de áudio';
  private base: string;
  private token: string | undefined;
  private fetchFn: typeof fetch;

  constructor(baseUrl: string, token: string | undefined, fetchFn?: typeof fetch) {
    this.token = token || undefined;
    this.fetchFn = fetchFn ?? ((input, init) => fetch(input, init));
    const trimmed = baseUrl.trim().replace(/\/+$/, '');
    this.base = /^https?:\/\//.test(trimmed) ? trimmed : `http://${trimmed}`;
  }

  private headers(json = false): Record<string, string> {
    const h: Record<string, string> = {};
    if (this.token) h.Authorization = `Bearer ${this.token}`;
    if (json) h['Content-Type'] = 'application/json';
    return h;
  }

  private async call(method: string, path: string, body?: unknown): Promise<any> {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 15000);
    let resp: Response;
    try {
      resp = await this.fetchFn(this.base + path, {
        method,
        headers: this.headers(body !== undefined),
        body: body !== undefined ? JSON.stringify(body) : undefined,
        signal: controller.signal,
      });
    } catch (err) {
      throw new Error(`Servidor de áudio fora do ar ou endereço errado (${this.base}).`);
    } finally {
      clearTimeout(timer);
    }
    if (resp.status === 401) throw new Error('O servidor de áudio pediu o token: confira em Ajustes.');
    if (!resp.ok) {
      let detail = `HTTP ${resp.status}`;
      try {
        const data = await resp.json();
        detail = typeof data.detail === 'string' ? data.detail : JSON.stringify(data.detail ?? data);
      } catch {
        // sem corpo
      }
      throw new Error(`Servidor de áudio: ${detail}`);
    }
    return resp.json();
  }

  private toJob(j: ServerJob): AudioJob {
    return {
      jobId: j.job_id,
      trackId: j.track_id,
      status: j.status,
      error: j.error ?? undefined,
      file: j.file ? { url: this.base + j.file.url, sizeBytes: j.file.size_bytes, sha256: j.file.sha256 } : undefined,
    };
  }

  async check(): Promise<string> {
    const h = await this.call('GET', '/api/v1/health');
    const parts = [`fonte: ${h.provider}`];
    if (h.spotdl_version) parts.push(`spotDL ${h.spotdl_version}`);
    if (h.ffmpeg === false) parts.push('ffmpeg NÃO encontrado');
    return parts.join(' · ');
  }

  async request(tracks: TrackRef[]): Promise<AudioJob[]> {
    const body = {
      tracks: tracks.map((t) => ({
        track_id: t.id,
        title: t.title,
        artists: t.artists,
        album: t.album ?? null,
        duration_ms: t.durationMs ?? null,
        source_url: t.sourceUrl?.startsWith('https://open.spotify.com/') ? t.sourceUrl.split('?')[0] : null,
      })),
    };
    const data = await this.call('POST', '/api/v1/jobs', body);
    return (data.jobs as ServerJob[]).map((j) => this.toJob(j));
  }

  async status(jobId: string): Promise<AudioJob> {
    return this.toJob(await this.call('GET', `/api/v1/jobs/${encodeURIComponent(jobId)}`));
  }

  downloadHeaders(): Record<string, string> {
    return this.headers();
  }
}
