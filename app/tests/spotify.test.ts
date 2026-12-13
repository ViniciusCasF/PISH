// Leitura das respostas do Spotify, nos formatos de antes e depois de fev/2026.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { SpotifyApi, SpotifyError, parsePlaylist, parseTrackEntry } from '../src/spotify/api.ts';
import { itemIdFor, makeProof, pairingKeyFromCode, safeFolderName } from '../src/device/protocol.ts';

const rawTrack = {
  id: 'abc',
  type: 'track',
  name: 'Faixa',
  duration_ms: 1000,
  artists: [{ name: 'A' }, { name: 'B' }],
  album: { name: 'Disco', images: [{ url: 'grande' }, { url: 'pequena' }] },
  external_urls: { spotify: 'https://open.spotify.com/track/abc' },
};

test('faixa em "item" (2026) ou "track" (antes)', () => {
  assert.equal(parseTrackEntry({ item: rawTrack })?.title, 'Faixa');
  assert.deepEqual(parseTrackEntry({ track: rawTrack })?.artists, ['A', 'B']);
  assert.equal(parseTrackEntry({ item: { ...rawTrack, type: 'episode' } }), null);
  assert.equal(parseTrackEntry({ item: null }), null);
  assert.equal(parseTrackEntry({ track: rawTrack })?.imageUrl, 'pequena');
});

test('contagem da playlist em "items" (2026) ou "tracks"', () => {
  const p = { id: 'p', name: 'Treino', owner: { id: 'eu', display_name: 'Eu' }, images: [] };
  assert.equal(parsePlaylist({ ...p, items: { total: 7 } }, 'eu')?.trackCount, 7);
  assert.equal(parsePlaylist({ ...p, tracks: { total: 3 } }, 'outro')?.ownedByMe, false);
});

test('playlist usa /items e cai para /tracks se não existir', async () => {
  const calls: string[] = [];
  const fake = (async (url: string) => {
    calls.push(String(url));
    if (String(url).includes('/items')) return new Response('{}', { status: 404 });
    return Response.json({ items: [{ track: rawTrack }], total: 1, next: null });
  }) as typeof fetch;
  const api = new SpotifyApi(async () => 't', async () => null, fake);
  const page = await api.playlistTracks('p1');
  assert.equal(page.items.length, 1);
  assert.match(calls[0], /\/playlists\/p1\/items/);
  assert.match(calls[1], /\/playlists\/p1\/tracks/);
});

test('403 vira mensagem sobre a lista de usuários', async () => {
  const fake = (async () => Response.json({ error: { status: 403, message: 'Forbidden' } }, { status: 403 })) as typeof fetch;
  const api = new SpotifyApi(async () => 't', async () => null, fake);
  await assert.rejects(api.me(), (e: unknown) => e instanceof SpotifyError && /User Management/.test(e.message));
});

test('busca pede no máximo 10 resultados', async () => {
  let url = '';
  const fake = (async (u: string) => {
    url = String(u);
    return Response.json({ tracks: { items: [rawTrack], total: 1, next: null }, playlists: { items: [null], total: 0 } });
  }) as typeof fetch;
  const api = new SpotifyApi(async () => 't', async () => null, fake);
  const r = await api.search('rock nacional');
  assert.match(url, /limit=10/);
  assert.equal(r.tracks.items.length, 1);
  assert.equal(r.playlists.items.length, 0);
});

test('protocolo: provas iguais às do simulador em Python', () => {
  // Valores conferidos com device_sim.make_proof(pairing_key_from_code("123456"), ...).
  const key = pairingKeyFromCode('123456');
  assert.equal(makeProof(key, 'app', 'dn', 'cn', 'c-01'), '48df8102d1bd4552ff380582a0c0049c8b3a2e42e7c512188819eff9984f5033');
  assert.notEqual(itemIdFor('abc', 'A'), itemIdFor('abc', 'B'));
  assert.equal(safeFolderName(' ..Treino: <pesado>. '), 'Treino_ _pesado_');
});

test('403 em texto puro (conta fora da lista) vira mensagem clara', async () => {
  const fake = (async () =>
    new Response('Check settings on developer.spotify.com/dashboard, the user may not be registered.', { status: 403 })) as typeof fetch;
  const api = new SpotifyApi(async () => 't', async () => null, fake);
  await assert.rejects(
    api.savedTracks(),
    (e: unknown) => e instanceof SpotifyError && /não está na lista/.test(e.message) && /may not be registered/.test(e.message),
  );
});

