// Génère les icônes PNG de l'application, sans dépendance externe.
// Lancé automatiquement avant `npm run dev`, `npm run build` et les compilations Android / Windows.
// Les fichiers produits dans public/ ne sont pas versionnés.

import { deflateSync } from 'node:zlib';
import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const OUT_DIR = join(dirname(fileURLToPath(import.meta.url)), '..', 'public');

const ICONS = [
  [512, 'icon-512.png'],
  [192, 'icon-192.png'],
  [180, 'apple-touch-icon.png'],
];

// Dégradé violet → magenta → orange.
const STOPS = [
  [0, [109, 40, 217]],
  [0.5, [219, 39, 119]],
  [1, [249, 115, 22]],
];

const clamp01 = (value) => (value < 0 ? 0 : value > 1 ? 1 : value);

function mix(a, b, t) {
  return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
}

function gradient(t) {
  const [t0, c0] = STOPS[0];
  const [t1, c1] = STOPS[1];
  const [t2, c2] = STOPS[2];
  return t <= t1 ? mix(c0, c1, (t - t0) / (t1 - t0)) : mix(c1, c2, (t - t1) / (t2 - t1));
}

// --- Silhouette du micro, en coordonnées 512 × 512 ---

// Distance signée à un rectangle arrondi.
function sdRoundBox(px, py, cx, cy, hx, hy, r) {
  const qx = Math.abs(px - cx) - (hx - r);
  const qy = Math.abs(py - cy) - (hy - r);
  const ax = Math.max(qx, 0);
  const ay = Math.max(qy, 0);
  return Math.hypot(ax, ay) + Math.min(Math.max(qx, qy), 0) - r;
}

// Distance signée à un segment épais, bouts arrondis.
function sdSegment(px, py, ax, ay, bx, by, radius) {
  const pax = px - ax;
  const pay = py - ay;
  const bax = bx - ax;
  const bay = by - ay;
  const h = clamp01((pax * bax + pay * bay) / (bax * bax + bay * bay));
  return Math.hypot(pax - bax * h, pay - bay * h) - radius;
}

// Distance signée à la moitié basse d'un anneau épais (l'anse du micro).
function sdArc(px, py, cx, cy, radius, thickness) {
  const dx = px - cx;
  const dy = py - cy;
  const d =
    dy >= 0 ? Math.abs(Math.hypot(dx, dy) - radius) : Math.hypot(Math.abs(dx) - radius, dy);
  return d - thickness;
}

function micDistance(px, py) {
  return Math.min(
    sdRoundBox(px, py, 256, 213, 50, 87, 50), // capsule
    sdArc(px, py, 256, 226, 104, 13), // anse
    sdSegment(px, py, 256, 340, 256, 400, 13), // tige
    sdSegment(px, py, 204, 402, 308, 402, 14), // socle
  );
}

// --- Rendu ---

function renderRgb(size, withAlpha = false) {
  const channels = withAlpha ? 4 : 3;
  const stride = size * channels + 1;
  const raw = Buffer.alloc(stride * size);
  const scale = 512 / size;

  for (let y = 0; y < size; y++) {
    const row = y * stride;
    raw[row] = 0; // filtre PNG : aucun
    for (let x = 0; x < size; x++) {
      const px = (x + 0.5) * scale;
      const py = (y + 0.5) * scale;

      // Fond en dégradé diagonal.
      let [r, g, b] = gradient(((x + 0.5) + (y + 0.5)) / (2 * size));

      // Halo doux derrière le micro.
      const halo = Math.max(0, 1 - Math.hypot(px - 256, py - 245) / 250);
      const add = 0.2 * halo * halo;
      r += (255 - r) * add;
      g += (255 - g) * add;
      b += (255 - b) * add;

      // Micro blanc, avec lissage sur un pixel.
      const cover = clamp01(0.5 - micDistance(px, py) / scale);
      r += (255 - r) * cover;
      g += (255 - g) * cover;
      b += (255 - b) * cover;

      const out = row + 1 + x * channels;
      raw[out] = Math.round(clamp01(r / 255) * 255);
      raw[out + 1] = Math.round(clamp01(g / 255) * 255);
      raw[out + 2] = Math.round(clamp01(b / 255) * 255);
      if (withAlpha) raw[out + 3] = 255;
    }
  }
  return raw;
}

// --- Encodage PNG (RGB ou RGBA 8 bits) ---

const CRC_TABLE = (() => {
  const table = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    table[n] = c >>> 0;
  }
  return table;
})();

function crc32(buffer) {
  let c = 0xffffffff;
  for (let i = 0; i < buffer.length; i++) c = CRC_TABLE[(c ^ buffer[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(type, data) {
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const typeBuffer = Buffer.from(type, 'ascii');
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(Buffer.concat([typeBuffer, data])));
  return Buffer.concat([length, typeBuffer, data, crc]);
}

function encodePng(size, raw, withAlpha = false) {
  const header = Buffer.alloc(13);
  header.writeUInt32BE(size, 0);
  header.writeUInt32BE(size, 4);
  header[8] = 8; // 8 bits par canal
  header[9] = withAlpha ? 6 : 2; // couleur RGB ou RGBA
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk('IHDR', header),
    chunk('IDAT', deflateSync(raw, { level: 9 })),
    chunk('IEND', Buffer.alloc(0)),
  ]);
}

// Fichier .ico (images PNG) pour l'exécutable Windows.
function encodeIco(entries) {
  const header = Buffer.alloc(6);
  header.writeUInt16LE(0, 0);
  header.writeUInt16LE(1, 2); // type : icône
  header.writeUInt16LE(entries.length, 4);
  const dir = Buffer.alloc(16 * entries.length);
  let offset = 6 + 16 * entries.length;
  entries.forEach((entry, i) => {
    const o = i * 16;
    const dim = entry.size >= 256 ? 0 : entry.size;
    dir[o] = dim;
    dir[o + 1] = dim;
    dir[o + 2] = 0;
    dir[o + 3] = 0;
    dir.writeUInt16LE(1, o + 4);
    dir.writeUInt16LE(32, o + 6);
    dir.writeUInt32LE(entry.png.length, o + 8);
    dir.writeUInt32LE(offset, o + 12);
    offset += entry.png.length;
  });
  return Buffer.concat([header, dir, ...entries.map((entry) => entry.png)]);
}

mkdirSync(OUT_DIR, { recursive: true });
for (const [size, name] of ICONS) {
  const png = encodePng(size, renderRgb(size));
  writeFileSync(join(OUT_DIR, name), png);
  console.log(`icône : public/${name} (${Math.round(png.length / 1024)} Ko)`);
}

const ico = encodeIco(
  [256, 64, 48, 32, 16].map((size) => ({
    size,
    png: encodePng(size, renderRgb(size, true), true),
  })),
);
writeFileSync(join(OUT_DIR, 'icon.ico'), ico);
console.log(`icône : public/icon.ico (${Math.round(ico.length / 1024)} Ko)`);
