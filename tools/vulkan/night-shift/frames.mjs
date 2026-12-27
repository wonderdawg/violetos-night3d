// Reference pictures of the whole glass, 720x1600, from compare.py's tall build of the reference program.
//   node frames.mjs REFERENCE WASM SESSION OUT FRAME...      each frame goes to OUT/SESSION/NNNNN.ppm
// The harness restores cx and cy after drawing, and so does this. Every frame's state must hash to the recorded one.
import fs from 'node:fs';
import { pathToFileURL } from 'node:url';
const [, , reference, wasm, session, out, ...list] = process.argv;
const { load, reader, start, advance, apply } = await import(pathToFileURL(`${reference}/harness/lib.mjs`));
const places = {};
for (const line of fs.readFileSync(`${wasm}.map`, 'utf8').split('\n')) {
  const m = line.match(/^\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+([\w.]+)$/);
  if (m) places[m[3]] = [parseInt(m[1], 16), parseInt(m[2], 16)];
}
const game = await load(fs.readFileSync(wasm)), read = reader(game, places);
const input = JSON.parse(fs.readFileSync(`${reference}/inputs/${session}.json`)), want = new Set(list.map(Number)), last = Math.max(...want);
const states = fs.readFileSync(`${reference}/build/${session}.state`, 'utf8').split('\n').map(l => l.split(' ')[0]);
fs.mkdirSync(`${out}/${session}`, { recursive: true });
start(game, input);
for (let n = 0; n < last; n++) {
  for (const e of input.events[n] || []) apply(game, e);
  advance(game, n);
  const cx = read.f('cx'), cy = read.f('cy'), at = game.pixels(), memory = new Float32Array(game.memory.buffer);
  memory[places.cx[0] / 4] = cx; memory[places.cy[0] / 4] = cy;
  if (read.core().h.sim !== states[n]) throw Error(`${session} frame ${n + 1}: state differs`);
  if (!want.has(n + 1)) continue;
  const rgba = Buffer.from(game.memory.buffer, at, 720 * 1600 * 4), rgb = Buffer.alloc(720 * 1600 * 3);
  for (let i = 0; i < 720 * 1600; i++) rgba.copy(rgb, i * 3, i * 4, i * 4 + 3);
  fs.writeFileSync(`${out}/${session}/${String(n + 1).padStart(5, '0')}.ppm`, Buffer.concat([Buffer.from('P6\n720 1600\n255\n'), rgb]));
}
