import assert from "node:assert/strict";
import { test } from "node:test";
import { RATE, cents, change, level, longer, sine } from "./sound.ts";

for (const f of [55, 110, 441.3, 3000, 8000]) test(`a tone of ${f} Hz is transposed within 2 cents and stays as loud`, () => {
  const n = 2 * RATE, x = sine(f, n);
  for (const [semitones, ratio] of [[-12, 1], [-5, 1], [0.3, 1], [7, 1], [12, 1], [0, 0.5], [0, 2], [-12, 0.5], [7, 2], [4, 1.25]]) {
    const t = 2 ** (semitones / 12), [out] = change([x], { ...longer(n, Math.max(ratio, 0.5)), transpose: t }), off = cents(out, f * t);
    assert(Math.abs(off) < 0.5, `${semitones} st, ${ratio}: ${off} cents`);
    const loud = level(out, f * t, (out.length - RATE) >> 1, RATE);
    assert(Math.abs(loud - 0.5) < 0.05, `${semitones} st, ${ratio}: ${loud}`);
  }
});
