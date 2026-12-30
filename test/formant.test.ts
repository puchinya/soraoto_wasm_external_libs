import assert from "node:assert/strict";
import { test } from "node:test";
import { RATE, change, level, longer } from "./sound.ts";

/** Frequencies and widths of the formants of a vowel. */
const FORMANTS = [[700, 90], [1220, 110], [2600, 160], [3400, 250], [4500, 300]];
function vowel(f0: number, shift: number, n: number) {
  const x = new Float32Array(n);
  for (let h = 1; h * f0 < 16000; h++) {
    const f = (h * f0) / shift, a = FORMANTS.reduce((p, [c, b]) => p / Math.hypot(1 - (f / c) ** 2, (f * b) / c ** 2), 0.02) / (1 + (h * f0) / 500);
    for (let i = 0; i < n; i++) x[i] += a * Math.sin((2 * Math.PI * h * f0 * i) / RATE + h * h * 0.7);
  }
  return x;
}
/** The peaks of the envelope near the first three formants, from the strongest partials there. */
function peaks(x: Float32Array, f0: number, shift: number) {
  const from = (x.length - RATE) >> 1;
  return FORMANTS.slice(0, 3).map(([c]) => {
    const partials: [number, number][] = [];
    for (let h = Math.max(1, Math.ceil((c * shift * 0.8) / f0)); h * f0 < c * shift * 1.25; h++) partials.push([h * f0, Math.log(level(x, h * f0, from, RATE))]);
    let b = 0;
    partials.forEach(([, v], i) => { if (v > partials[b][1]) b = i; });
    if (!b || b === partials.length - 1) return partials[b][0];
    const [l, m, r] = [b - 1, b, b + 1].map((i) => partials[i][1]);
    return partials[b][0] + ((0.5 * (l - r)) / (l - 2 * m + r)) * f0;
  });
}
for (const f0 of [70, 85, 100, 140]) test(`the formants of a voice at ${f0} Hz come within 3 % of where they belong`, () => {
  const n = Math.round(1.4 * RATE), x = vowel(f0, 1, n);
  for (const [transpose, formant, ratio] of [[0, -12, 1], [0, -5, 1], [0, 3, 1], [0, 7, 1], [0, 12, 1], [7, 0, 1], [-7, 0, 1], [-12, 0, 1], [4, 3, 1.25]]) {
    const [t, k] = [2 ** (transpose / 12), 2 ** (formant / 12)], want = peaks(vowel(f0 * t, k, n), f0 * t, k);
    peaks(change([x], { ...longer(n, ratio), transpose: t, formant: k })[0], f0 * t, k).forEach((p, i) => assert(Math.abs(p / want[i] - 1) < 0.03, `${transpose} st, formant ${formant} st, ${i + 1}: ${p} Hz and not ${want[i]} Hz`));
  }
});
