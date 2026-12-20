// Minimal PDF text extractor (dev tool, not part of the game).
// Usage: node tools/pdf-extract.mjs file.pdf
import { readFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';

const file = process.argv[2];
if (!file) { console.error('usage: node pdf-extract.mjs file.pdf'); process.exit(1); }
const buf = readFileSync(file);
const s = buf.toString('latin1');

// ---- parse objects with strict boundaries ----
const objects = new Map();
{
  const re = /(\d+)\s+(\d+)\s+obj\b/g;
  let m;
  while ((m = re.exec(s))) {
    const end = s.indexOf('endobj', m.index);
    objects.set(parseInt(m[1]), s.slice(m.index, end > 0 ? end : s.length));
  }
}

function objStream(body) {
  let ds = body.search(/stream\r?\n/);
  if (ds < 0) return null;
  ds = body.indexOf('\n', body.indexOf('stream')) + 1;
  const de = body.lastIndexOf('endstream');
  if (de < 0) return null;
  const data = Buffer.from(body.slice(ds, de), 'latin1');
  try { return inflateSync(data); } catch (e) {}
  try { return inflateSync(data, { finishFlush: 2 }); } catch (e) {}
  return data;
}

function hexToStr(hex) {
  let out = '';
  for (let i = 0; i + 4 <= hex.length; i += 4) {
    const code = parseInt(hex.substr(i, 4), 16);
    if (!isNaN(code)) out += String.fromCodePoint(code);
  }
  return out;
}

function parseCMap(text) {
  const map = new Map();
  let m;
  const re = /beginbfchar([\s\S]*?)endbfchar/g;
  while ((m = re.exec(text))) {
    const pair = /<([0-9A-Fa-f]+)>\s*<([0-9A-Fa-f]+)>/g;
    let p;
    while ((p = pair.exec(m[1]))) map.set(parseInt(p[1], 16), hexToStr(p[2]));
  }
  const re2 = /beginbfrange([\s\S]*?)endbfrange/g;
  while ((m = re2.exec(text))) {
    const r1 = /<([0-9A-Fa-f]+)>\s*<([0-9A-Fa-f]+)>\s*<([0-9A-Fa-f]+)>/g;
    let p;
    while ((p = r1.exec(m[1]))) {
      const lo = parseInt(p[1], 16), hi = parseInt(p[2], 16), base = parseInt(p[3], 16);
      for (let c = lo; c <= hi; c++) map.set(c, String.fromCodePoint(base + (c - lo)));
    }
    const r2 = /<([0-9A-Fa-f]+)>\s*<([0-9A-Fa-f]+)>\s*\[([\s\S]*?)\]/g;
    while ((p = r2.exec(m[1]))) {
      const lo = parseInt(p[1], 16);
      const items = p[3].match(/<([0-9A-Fa-f]+)>/g) || [];
      items.forEach((it, i) => map.set(lo + i, hexToStr(it.slice(1, -1))));
    }
  }
  return map;
}

// ---- font name -> cmap ----
const fontMaps = new Map(); // '/F1' -> Map
{
  // collect font objects -> ToUnicode
  const objCMap = new Map(); // font obj id -> cmap
  for (const [id, body] of objects) {
    const tu = body.match(/\/ToUnicode\s+(\d+)\s+0\s+R/);
    if (tu && /\/Type\s*\/Font\b/.test(body)) {
      const cb = objects.get(parseInt(tu[1]));
      if (cb) {
        const data = objStream(cb);
        if (data) {
          const map = parseCMap(data.toString('latin1'));
          if (map.size) objCMap.set(id, map);
        }
      }
    }
  }
  // resource font dicts: inline or indirect
  for (const [, body] of objects) {
    const collect = (dictText) => {
      const frs = /\/(\w+)\s+(\d+)\s+0\s+R/g;
      let f;
      while ((f = frs.exec(dictText))) {
        const oid = parseInt(f[2]);
        if (objCMap.has(oid)) fontMaps.set('/' + f[1], objCMap.get(oid));
      }
    };
    let fr = body.match(/\/Font\s*<<([\s\S]*?)>>/);
    if (fr) collect(fr[1]);
    const ind = body.match(/\/Font\s+(\d+)\s+0\s+R/);
    if (ind) {
      const fb = objects.get(parseInt(ind[1]));
      if (fb) collect(fb);
    }
  }
}

// ---- decode strings ----
function decodeString(tok, fontMap) {
  if (tok.startsWith('(')) {
    const body = tok.slice(1, -1);
    let out = '';
    for (let i = 0; i < body.length; i++) {
      let c = body[i];
      if (c === '\\') {
        const n = body[++i];
        if (n === undefined) break;
        if (n === 'n') out += '\n';
        else if (n === 't') out += ' ';
        else if (n === 'r') { /* skip */ }
        else if (n >= '0' && n <= '7') {
          let oct = n;
          while (i + 1 < body.length && body[i + 1] >= '0' && body[i + 1] <= '7' && oct.length < 3) oct += body[++i];
          out += String.fromCharCode(parseInt(oct, 8));
        } else out += n;
      } else {
        const code = c.charCodeAt(0);
        out += fontMap && fontMap.has(code) ? fontMap.get(code) : (fontMap ? '' : c);
      }
    }
    return out;
  }
  if (tok.startsWith('<')) {
    const hex = tok.slice(1, -1).replace(/\s+/g, '');
    let width = 2;
    if (fontMap) { let mx = 0; for (const k of fontMap.keys()) mx = Math.max(mx, k); if (mx > 255) width = 4; }
    let out = '';
    for (let i = 0; i + width <= hex.length; i += width) {
      const code = parseInt(hex.substr(i, width), 16);
      out += fontMap && fontMap.has(code) ? fontMap.get(code) : (fontMap ? '?' : String.fromCharCode(code));
    }
    return out;
  }
  return '';
}

// ---- extract text ops from a content stream ----
function extractText(content) {
  let out = '';
  let fontMap = null;
  const stack = [];
  const tokenRe = /\((?:\\.|[^\\()])*\)|<[0-9A-Fa-f\s]*>|\[[\s\S]*?\]|\/[^\s\/\[\]<>()]+|-?[\d.]+|[A-Za-z'"*]+/g;
  let t;
  while ((t = tokenRe.exec(content))) {
    const tok = t[0];
    if (tok === 'BT') { out += '\n'; continue; }
    if (tok === 'ET') { out += '\n'; continue; }
    if (tok[0] === '/') { stack.push(tok); continue; }
    if (tok === 'Tf') {
      const fname = stack.find(x => x[0] === '/');
      if (fname && fontMaps.has(fname)) fontMap = fontMaps.get(fname);
      stack.length = 0;
      continue;
    }
    if (tok === 'Tj' || tok === "'" || tok === '"') {
      const str = stack.pop();
      if (str !== undefined) out += decodeString(str, fontMap);
      if (tok === "'" || tok === '"') out += '\n';
      stack.length = 0;
      continue;
    }
    if (tok === 'TJ') {
      const arr = stack.pop();
      if (arr !== undefined) {
        const items = arr.match(/\((?:\\.|[^\\()])*\)|<[0-9A-Fa-f\s]*>|-?[\d.]+/g) || [];
        let line = '';
        for (const it of items) {
          if (/^-?[\d.]+$/.test(it)) { if (parseFloat(it) < -150) line += ' '; }
          else line += decodeString(it, fontMap);
        }
        out += line;
      }
      stack.length = 0;
      continue;
    }
    if (tok === 'Td' || tok === 'TD') {
      const y = parseFloat(stack.pop() ?? '0');
      const x = parseFloat(stack.pop() ?? '0');
      if (y !== 0) out += '\n';
      else if (x < -60) out += ' ';
      stack.length = 0;
      continue;
    }
    if (tok === 'T*') { out += '\n'; continue; }
    if (tok === 'Tm') { out += '\n'; stack.length = 0; continue; }
    if (/^-?[\d.]+$/.test(tok) || tok[0] === '[' || tok[0] === '(' || tok[0] === '<') { stack.push(tok); continue; }
    stack.length = 0;
  }
  return out;
}

// ---- main: process content streams in page order ----
// gather page /Contents object ids in document order
const pageContentIds = [];
{
  const re = /(\d+)\s+0\s+obj\s*<<[\s\S]*?\/Type\s*\/Page\b[\s\S]*?>>/g;
  let m;
  const pages = [];
  for (const [id, body] of objects) {
    if (/\/Type\s*\/Page\b/.test(body) && !/\/Type\s*\/Pages\b/.test(body)) {
      const cm = body.match(/\/Contents\s+(\d+)\s+0\s+R/);
      const cma = body.match(/\/Contents\s*\[([\s\S]*?)\]/);
      if (cm) pageContentIds.push({ id, contents: [parseInt(cm[1])] });
      else if (cma) {
        const ids = [...cma[1].matchAll(/(\d+)\s+0\s+R/g)].map(x => parseInt(x[1]));
        pageContentIds.push({ id, contents: ids });
      }
    }
  }
  pageContentIds.sort((a, b) => a.id - b.id);
}

let all = '';
for (const page of pageContentIds) {
  all += '\n=== PAGE (obj ' + page.id + ') ===\n';
  for (const cid of page.contents) {
    const cb = objects.get(cid);
    if (!cb) continue;
    const data = objStream(cb);
    if (!data) continue;
    all += extractText(data.toString('latin1'));
  }
}

all = all.replace(/[ \t]+\n/g, '\n').replace(/\n{3,}/g, '\n\n');
console.log(all);
