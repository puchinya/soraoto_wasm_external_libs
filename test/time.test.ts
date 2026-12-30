import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { type Place, Stretcher } from "../src/index.ts";
import { RATE, change, longer, noise } from "./sound.ts";

/** Milliseconds between where a click is and where it belongs. */
function late(x: Float32Array, at: number) { let sum = 0, all = 0; for (let i = Math.round(at) - 3000; i < at + 3000; i++) { const e = (x[i] ?? 0) ** 2; sum += e * i; all += e; } return ((sum / all - at) / RATE) * 1000; }
const CLICKS = [0.5, 1.25, 2.4].map((s) => s * RATE);
const clicks = () => { const x = new Float32Array(3 * RATE); for (const c of CLICKS) for (let i = 0; i < 200; i++) x[c + i] = Math.exp(-i / 30) * Math.sin(i); return x; };

test("what sounds at a time sounds at the place that belongs to it", () => {
  for (const [ratio, transpose, formant] of [[1.5, 1, 1], [0.6, 1, 1], [1, 2, 2], [1, 0.5, 1], [1.9, 1.5, 1], [1, 1, 1.5]]) {
    const [out] = change([clicks()], { ...longer(3 * RATE, ratio), transpose, formant });
    for (const c of CLICKS) assert(Math.abs(late(out, c * ratio)) < 2, `${ratio} ${transpose} ${formant}: ${late(out, c * ratio)} ms`);
  }
});
test("the speed changes at the places of the map", () => {
  // 1 s as it is, 1 s twice as long, and the rest shorter.
  const map: Place[] = [[0, 0], [RATE, RATE], [3 * RATE, 2 * RATE], [3.6 * RATE, 3 * RATE]], [out] = change([clicks()], { frames: 3.6 * RATE, map });
  [0.5, 1.5, 3.24].forEach((s) => assert(Math.abs(late(out, s * RATE)) < 2, `${s}: ${late(out, s * RATE)} ms`));
});
test("the length is exact, also for the shortest sounds", () => {
  for (const [n, frames] of [[1, 1], [1, 2], [100, 57], [5000, 9999], [48000, 24001]]) for (const [transpose, formant] of [[1, 1], [2, 1], [0.5, 1.2]]) {
    const out = change([noise(n), noise(n, 2)], { frames, map: [[0, 0], [frames, n]], transpose, formant });
    for (const c of out) { assert.equal(c.length, frames); assert(c.every(Number.isFinite)); }
  }
});
test("without a change the sound is the same", () => {
  const x = [noise(50000), noise(50000, 2)];
  assert.deepEqual(change(x, { frames: 50000 }), x);
});
test("the portions change nothing, and neither does another run", () => {
  const n = RATE, x = [noise(n), noise(n, 2)], how = { ...longer(n, 1.7), transpose: 1.3, formant: 0.8 }, once = change(x, how);
  for (const block of [65536, 1000, 4801]) assert.deepEqual(change(x, how, block), once, `${block}`);
});
test("what cannot be done is refused", () => {
  const module = new WebAssembly.Module(readFileSync(new URL("../dist/stretch.wasm", import.meta.url))), usual = { sampleRate: RATE, channels: 1 as const, frames: 100 };
  for (const bad of [{ frames: 0 }, { frames: 1.5 }, { transpose: 2.1 }, { transpose: NaN }, { formant: 0.4 }, { map: [[0, 0]] as Place[] }, { map: [[0, 0], [100, 10]] as Place[] }, { map: [[0, 0], [100, 100], [90, 110]] as Place[] }, { channels: 3 as 2 }, { sampleRate: 100 }]) assert.throws(() => new Stretcher(module, { ...usual, ...bad }), RangeError, JSON.stringify(bad));
  const s = new Stretcher(module, usual);
  assert.throws(() => s.add([new Float32Array(3), new Float32Array(3)]), RangeError);
  s.end();
  assert.throws(() => s.add([new Float32Array(3)]));
});
