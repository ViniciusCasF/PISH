// Fluxo do app sem a interface: servidor de áudio → MP3 → pulseira simulada.
// Precisa do Python com as dependências de server/requirements-dev.txt.
// Rodar em app/: `npm test` (ou SOUNDWATCH_PYTHON=caminho/do/python npm test).
import assert from 'node:assert/strict';
import { createHash, randomBytes } from 'node:crypto';
import { after, before, test } from 'node:test';
import { AudioServerProvider } from '../src/audio/serverProvider.ts';
import { DeviceClient } from '../src/device/client.ts';
import { itemIdFor } from '../src/device/protocol.ts';
import { DeviceError } from '../src/device/types.ts';
import { startAudioServer, startDeviceSim } from './helpers.ts';

const CODE = '424242';
let sim: Awaited<ReturnType<typeof startDeviceSim>>;
let server: Awaited<ReturnType<typeof startAudioServer>>;

before(async () => {
  sim = await startDeviceSim(18080, CODE, ['--fail-every', '3']);
  server = await startAudioServer(18700);
});
after(() => {
  sim?.stop();
  server?.stop();
});

function client(code = CODE, clientId = 'c-teste') {
  return new DeviceClient({ host: '127.0.0.1:18080', pairingCode: code, clientId, randomBytes: (n) => randomBytes(n) });
}

test('código errado não abre sessão', async () => {
  await assert.rejects(client('000000', 'c-intruso').openSession(), (e: unknown) => e instanceof DeviceError && e.status === 401);
});

test('baixa do servidor e envia à pulseira, com quedas no meio', async () => {
  const provider = new AudioServerProvider('127.0.0.1:18700', undefined);
  assert.match(await provider.check(), /fonte: fake/);

  const track = { id: '0VjIjW4GlUZAMYd2vXMi3b', title: 'Canção', artists: ['Banda Ação'], sourceUrl: 'https://open.spotify.com/track/0VjIjW4GlUZAMYd2vXMi3b?si=x' };
  let [job] = await provider.request([track]);
  for (let i = 0; i < 50 && job.status !== 'done'; i++) {
    await new Promise((r) => setTimeout(r, 100));
    job = await provider.status(job.jobId);
  }
  assert.equal(job.status, 'done');
  const resp = await fetch(job.file!.url, { headers: provider.downloadHeaders() });
  const mp3 = new Uint8Array(await resp.arrayBuffer());
  assert.equal(createHash('sha256').update(mp3).digest('hex'), job.file!.sha256);

  const device = client();
  await device.openSession();
  const progress: number[] = [];
  const item = await device.upload({
    itemId: itemIdFor(track.id, 'Músicas: favoritas'),
    sizeBytes: mp3.length,
    sha256: job.file!.sha256,
    metadata: { title: track.title, artist: track.artists.join(', '), playlist: 'Músicas: favoritas', origin: 'manual', source_id: track.id },
    readChunk: async (offset, length) => mp3.slice(offset, offset + length),
    onProgress: (sent) => progress.push(sent),
  });
  assert.equal(item.path, 'Músicas_ favoritas/Banda Ação - Canção.mp3');
  assert.equal(progress.at(-1), mp3.length);

  const items = await device.items();
  assert.equal(items.length, 1);
  const playlists = await device.playlists();
  assert.deepEqual(playlists.map((p) => [p.name, p.item_count]), [['Músicas_ favoritas', 1]]);

  // Outro celular não entra enquanto esta sessão está ativa.
  await assert.rejects(client(CODE, 'c-outro').openSession(), (e: unknown) => e instanceof DeviceError && e.status === 423);

  await device.deleteItem(item.item_id, 'chg-1');
  assert.equal((await device.items()).length, 0);
  await device.closeSession();
});

test('sessão expirada é reaberta sozinha', async () => {
  const device = client(CODE, 'c-reabre');
  await device.openSession();
  // Simula o token perdido (pulseira reiniciou): o cliente reabre e repete a chamada.
  (device as unknown as { token: string }).token = 'token-velho';
  const st = await device.state();
  assert.equal(typeof st.storage.free_bytes, 'number');
  await device.closeSession(true);
});
