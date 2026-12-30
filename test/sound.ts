// Test sounds, and what the tests measure in them.
import { readFileSync } from "node:fs";
import { Stretcher, type StretchOptions } from "../src/index.ts";

export const RATE = 48000;
const module = new WebAssembly.Module(readFileSync(new URL("../dist/stretch.wasm", import.meta.url)));
export function change(input: Float32Array[], options: Omit<StretchOptions, "sampleRate" | "channels">, block = 65536) {
  const s = new Stretcher(module, { sampleRate: RATE, channels: input.length as 1 | 2, ...options }), parts = [];
  for (let i = 0; i < input[0].length; i += block) parts.push(s.add(input.map((c) => c.subarray(i, i + block))));
  parts.push(s.end());
  return input.map((_, c) => { const out = new Float32Array(parts.reduce((n, p) => n + p[c].length, 0)); let at = 0; for (const p of parts) { out.set(p[c], at); at += p[c].length; } return out; });
}
export const longer = (n: number, ratio: number) => { const frames = Math.round(n * ratio); return { frames, map: [[0, 0], [frames, n]] as const }; };
export const sine = (f: number, n: number) => Float32Array.from({ length: n }, (_, i) => 0.5 * Math.sin((2 * Math.PI * f * i) / RATE));
export function noise(n: number, seed = 1) { const x = new Float32Array(n); for (let i = 0; i < n; i++) x[i] = (seed = (seed * 48271) % 2147483647) / 2147483647 - 0.5; return x; }

/** The amplitude of a partial, seen through a Hann window. */
export function level(x: Float32Array, f: number, from: number, n: number) {
  const k = 2 * Math.cos((2 * Math.PI * f) / RATE);
  let p = 0, q = 0;
  for (let i = 0; i < n; i++) { const v = x[from + i] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / n)) + k * p - q; q = p; p = v; }
  return (Math.sqrt(Math.max(0, p * p + q * q - k * p * q)) * 4) / n;
}
/** Cents by which the strongest partial near `f` is off. */
export function cents(x: Float32Array, f: number) {
  const n = RATE, from = (x.length - n) >> 1, at = (c: number) => level(x, f * 2 ** (c / 1200), from, n), step = Math.min(3, (1200 * Math.log2(1 + 1 / f)) / 2);
  let best = 0, most = 0;
  for (let c = -40; c <= 40; c += step) { const v = at(c); if (v > most) [most, best] = [v, c]; }
  let [a, b] = [best - step, best + step];
  while (b - a > 0.001) { const p = a + (b - a) * 0.382, q = a + (b - a) * 0.618; if (at(p) > at(q)) b = q; else a = p; }
  return (a + b) / 2;
}
