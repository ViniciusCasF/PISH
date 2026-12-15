// Regras do protocolo da API local (docs/10 §5.3 e §5.8), sem dependência do Expo.
import { hmac } from '@noble/hashes/hmac.js';
import { sha256 } from '@noble/hashes/sha2.js';
import { bytesToHex, utf8ToBytes } from '@noble/hashes/utils.js';

/** Chave de pareamento do protótipo, derivada do código mostrado na pulseira (§5.8). */
export function pairingKeyFromCode(code: string): Uint8Array {
  return sha256(utf8ToBytes(`soundwatch-pairing:${code.trim()}`));
}

/** HMAC-SHA256 da concatenação das partes, em hexadecimal minúsculo. */
export function makeProof(key: Uint8Array, ...parts: string[]): string {
  return bytesToHex(hmac(sha256, key, utf8ToBytes(parts.join(''))));
}

/**
 * ID do item na pulseira: a mesma faixa em duas playlists são dois arquivos
 * (cada pasta é uma playlist), então o ID junta a faixa e a pasta.
 */
export function itemIdFor(trackId: string, playlist: string): string {
  return 'sp-' + bytesToHex(sha256(utf8ToBytes(`${trackId}|${playlist}`))).slice(0, 24);
}

/** Nome de pasta aceito no cartão (FAT32). Igual à regra do simulador e do firmware. */
export function safeFolderName(name: string): string {
  const cleaned = name
    .normalize('NFC')
    .replace(/[\\/:*?"<>|\u0000-\u001f]/g, '_')
    .trim()
    .replace(/^\.+|\.+$/g, '')
    .trim()
    .slice(0, 80)
    .replace(/[. ]+$/, '');
  return cleaned;
}

export function constantTimeEqual(a: string, b: string): boolean {
  if (a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return diff === 0;
}
