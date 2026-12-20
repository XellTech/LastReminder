// Конвертер PPM (P6) -> PNG (dev-инструмент для просмотра скриншотов).
import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';

const [, , inPath, outPath] = process.argv;
if (!inPath || !outPath) { console.error('usage: node ppm2png.mjs in.ppm out.png'); process.exit(1); }
const buf = readFileSync(inPath);
// Разбор заголовка P6
let pos = 0;
const tok = () => {
  while (buf[pos] === 32 || buf[pos] === 10 || buf[pos] === 13 || buf[pos] === 9) pos++;
  const s = pos;
  while (buf[pos] !== 32 && buf[pos] !== 10 && buf[pos] !== 13 && buf[pos] !== 9) pos++;
  return buf.toString('latin1', s, pos);
};
if (tok() !== 'P6') { console.error('not P6'); process.exit(1); }
const w = +tok(), h = +tok();
+tok(); // maxval
pos++; // whitespace
const data = buf.subarray(pos, pos + w * h * 3);

// Сборка PNG
function chunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'latin1'), data]);
  const crcTable = [];
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    crcTable[n] = c >>> 0;
  }
  let crc = 0xffffffff;
  for (const b of td) crc = crcTable[(crc ^ b) & 0xff] ^ (crc >>> 8);
  crc = (crc ^ 0xffffffff) >>> 0;
  const cb = Buffer.alloc(4);
  cb.writeUInt32BE(crc);
  return Buffer.concat([len, td, cb]);
}
const ihdr = Buffer.alloc(13);
ihdr.writeUInt32BE(w, 0);
ihdr.writeUInt32BE(h, 4);
ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;

const raw = Buffer.alloc((w * 3 + 1) * h);
for (let y = 0; y < h; y++) {
  raw[y * (w * 3 + 1)] = 0;
  data.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
}
const png = Buffer.concat([
  Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
  chunk('IHDR', ihdr),
  chunk('IDAT', deflateSync(raw, { level: 6 })),
  chunk('IEND', Buffer.alloc(0)),
]);
writeFileSync(outPath, png);
console.log('ok', w + 'x' + h, '->', outPath);
