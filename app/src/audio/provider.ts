// Provedor de áudio trocável (ADR-002 e ADR-014).
// O resto do app só conhece esta interface: não sabe se o MP3 vem do spotDL,
// do Jamendo ou de outra fonte. No protótipo, a implementação é o servidor de
// áudio do computador da equipe (serverProvider.ts), que usa o spotDL.
import type { TrackRef } from '../spotify/types.ts';

export type AudioJobStatus = 'queued' | 'downloading' | 'done' | 'error';

export interface AudioJob {
  jobId: string;
  trackId: string;
  status: AudioJobStatus;
  error?: string;
  /** Preenchidos quando status = 'done'. */
  file?: { url: string; sizeBytes: number; sha256: string };
}

export interface AudioProvider {
  readonly name: string;
  /** Confere se a fonte está acessível. Devolve uma descrição curta. */
  check(): Promise<string>;
  /** Pede o áudio das faixas (idempotente: pedir de novo devolve o mesmo job). */
  request(tracks: TrackRef[]): Promise<AudioJob[]>;
  status(jobId: string): Promise<AudioJob>;
  /** Cabeçalhos para baixar `job.file.url` (ex.: o token do servidor). */
  downloadHeaders(): Record<string, string>;
}
