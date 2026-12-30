/** A place in the sound that is made, and the place of the sound that comes in which is heard there. Both count samples. */
export type Place = readonly [made: number, taken: number];
export interface StretchOptions {
  sampleRate: number;
  channels: 1 | 2;
  /** The exact length of what is made, in samples. */
  frames: number;
  /** At least two places, both numbers rising. Between them the speed stays the same. Without it nothing changes its time. */
  map?: readonly Place[];
  /** The factor of the pitch, 0.5 to 2. The voice keeps its character. */
  transpose?: number;
  /** The factor of the formants, 0.5 to 2. The pitch stays. */
  formant?: number;
}

interface Exports {
  memory: WebAssembly.Memory;
  alloc(n: number): number;
  release(at: number): void;
  stretch_new(channels: number, rate: number, frames: number, map: number, count: number, transpose: number, formant: number): number;
  stretch_room(s: number, frames: number): number;
  stretch_write(s: number, frames: number): void;
  stretch_end(s: number): void;
  stretch_made(s: number): number;
  stretch_samples(s: number, channel: number): number;
  stretch_clear(s: number): void;
}

/** Changes the length, the pitch and the formants of one sound, which comes in portions. The portions change nothing about the result. */
export class Stretcher {
  #x: Exports; #s: number; #channels: number; #over = false;
  /** `module` is `stretch.wasm`. */
  constructor(module: WebAssembly.Module, { sampleRate, channels, frames, map = [[0, 0], [1, 1]], transpose = 1, formant = 1 }: StretchOptions) {
    // A memory of its own, which goes away with it.
    const x = this.#x = new WebAssembly.Instance(module, { math: Math as unknown as WebAssembly.ModuleImports }).exports as unknown as Exports, at = x.alloc(16 * map.length);
    new Float64Array(x.memory.buffer, at, 2 * map.length).set(map.flat());
    // The module is built without a care for what is no number.
    this.#s = Number.isInteger(frames) && [sampleRate, transpose, formant, ...map.flat()].every(Number.isFinite) ? x.stretch_new(channels, sampleRate, frames, at, map.length, transpose, formant) : 0;
    x.release(at);
    if (!this.#s) throw new RangeError("the sound cannot be changed like this");
    this.#channels = channels;
  }
  #made() {
    const x = this.#x, n = x.stretch_made(this.#s), out = Array.from({ length: this.#channels }, (_, c) => new Float32Array(x.memory.buffer, x.stretch_samples(this.#s, c), n).slice());
    x.stretch_clear(this.#s);
    return out;
  }
  /** Takes the next samples of each channel, and gives what is ready. */
  add(block: readonly Float32Array[]): Float32Array<ArrayBuffer>[] {
    if (this.#over) throw new Error("the sound is over");
    const n = block[0]?.length ?? 0;
    if (block.length !== this.#channels || block.some((b) => b.length !== n)) throw new RangeError("the channels do not fit");
    const x = this.#x, PART = 65536, parts: Float32Array<ArrayBuffer>[][] = [];
    for (let i = 0; i < n; i += PART) {
      const m = Math.min(PART, n - i), at = x.stretch_room(this.#s, m), room = new Float32Array(x.memory.buffer, at, m * this.#channels);
      block.forEach((b, c) => room.set(b.subarray(i, i + m), c * m));
      x.stretch_write(this.#s, m);
      parts.push(this.#made());
    }
    if (parts.length === 1) return parts[0];
    return block.map((_, c) => { const all = new Float32Array(parts.reduce((k, p) => k + p[c].length, 0)); let k = 0; for (const p of parts) { all.set(p[c], k); k += p[c].length; } return all; });
  }
  /** The rest, up to `frames`. */
  end(): Float32Array<ArrayBuffer>[] {
    if (this.#over) throw new Error("the sound is over");
    this.#over = true;
    this.#x.stretch_end(this.#s);
    return this.#made();
  }
}
