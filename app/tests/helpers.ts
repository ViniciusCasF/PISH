// Sobe o dispositivo simulado e o servidor de áudio (Python) para os testes de integração.
import { spawn, type ChildProcess } from 'node:child_process';
import { mkdtempSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';

const ROOT = resolve(import.meta.dirname, '..', '..');
export const PYTHON = process.env.SOUNDWATCH_PYTHON ?? (process.platform === 'win32' ? 'python' : 'python3');

async function waitFor(url: string, proc: ChildProcess, timeoutMs = 15000): Promise<void> {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    if (proc.exitCode !== null) throw new Error(`processo saiu com código ${proc.exitCode}`);
    try {
      const r = await fetch(url);
      if (r.ok) return;
    } catch {
      // ainda subindo
    }
    await new Promise((r) => setTimeout(r, 200));
  }
  throw new Error(`não respondeu: ${url}`);
}

export async function startDeviceSim(port: number, code: string, extra: string[] = []) {
  const card = mkdtempSync(join(tmpdir(), 'sw-cartao-'));
  const proc = spawn(
    PYTHON,
    [join(ROOT, 'tools', 'device-sim', 'device_sim.py'), '--card', card, '--port', String(port), '--host', '127.0.0.1', '--pairing-code', code, ...extra],
    { stdio: 'ignore' },
  );
  await waitFor(`http://127.0.0.1:${port}/api/v1/info`, proc);
  return { proc, card, stop: () => proc.kill() };
}

export async function startAudioServer(port: number) {
  const data = mkdtempSync(join(tmpdir(), 'sw-dados-'));
  const proc = spawn(PYTHON, ['-m', 'soundwatch_server', '--port', String(port), '--host', '127.0.0.1'], {
    cwd: join(ROOT, 'server'),
    env: { ...process.env, AUDIO_PROVIDER: 'fake', FAKE_DELAY_S: '0.1', SOUNDWATCH_DATA_DIR: data },
    stdio: 'ignore',
  });
  await waitFor(`http://127.0.0.1:${port}/api/v1/health`, proc);
  return { proc, stop: () => proc.kill() };
}
