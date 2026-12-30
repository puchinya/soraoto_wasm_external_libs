// Builds dist/<name>.wasm. The libraries of their authors stay as they are, with a small part of the C++ standard library below them.
import { execFile } from "node:child_process";
import { appendFile, mkdir, readFile } from "node:fs/promises";
import path from "node:path";
import { promisify } from "node:util";

const here = import.meta.dirname, run = promisify(execFile);
const MODULES: Record<string, { sources: string[]; flags: string[] }> = {
  // The mathematics comes from the page, in double precision only.
  stretch: { sources: ["stretch/stretch.cpp"], flags: ["-Istretch", "-ffast-math", ...["sin", "cos", "exp", "log", "pow"].map((f) => `-fno-builtin-${f}`)] },
};

/** Clang of the PATH, or the first named one that knows WebAssembly. Apple's does not. */
async function clang() {
  for (const c of [process.env.WASM_CLANG, "clang++", "/opt/homebrew/opt/llvm/bin/clang++", "/usr/local/opt/llvm/bin/clang++"]) if (c && await run(c, ["--print-targets"]).then(({ stdout }) => /\bwasm32\b/.test(stdout), () => false)) return c;
  throw new Error("The modules need a clang++ that knows wasm32. Install LLVM, or name its clang++ in WASM_CLANG.");
}
async function linker() {
  for (const l of [process.env.WASM_LD, "wasm-ld", "/opt/homebrew/opt/lld/bin/wasm-ld", "/usr/local/opt/lld/bin/wasm-ld"]) if (l && await run(l, ["--version"]).then(() => true, () => false)) return l;
  throw new Error("The modules need wasm-ld. Install LLD, or name it in WASM_LD.");
}

/** A custom section, which a module carries without running it. */
function section(name: string, text: string) {
  const size = (n: number) => { const out = []; do { out.push((n & 127) | (n > 127 ? 128 : 0)); n >>>= 7; } while (n); return Buffer.from(out); };
  const title = Buffer.from(name), body = Buffer.concat([size(title.length), title, Buffer.from(text)]);
  return Buffer.concat([Buffer.from([0]), size(body.length), body]);
}
/** The licenses of one module: the SPDX expression, and the texts of this repository and of its libraries. */
async function licenses(name: string) {
  const [own, ...others] = (await readFile(path.join(here, "LICENSE"), "utf8")).split(/^-{20,}\n/m), parts: string[] = [];
  for (let i = 0; i < others.length; i += 2) if (others[i].includes(`(${name}.wasm)`)) parts.push(others[i].trim(), others[i + 1].trim());
  if (!parts.length) throw new Error(`LICENSE has no part for ${name}.wasm`);
  const { license } = JSON.parse(await readFile(path.join(here, "package.json"), "utf8")) as { license: string };
  return Buffer.concat([section("licenses", license), section("license-text", `soraoto_wasm_external_libs\n\n${own.trim()}\n\n${parts.join("\n\n")}\n`)]);
}

const [cc, ld] = await Promise.all([clang(), linker()]), out = path.join(here, "dist");
await mkdir(out, { recursive: true });
await Promise.all(Object.entries(MODULES).map(async ([name, { sources, flags }]) => {
  const objects = path.join(here, "build", name), file = path.join(out, `${name}.wasm`);
  await mkdir(objects, { recursive: true });
  const made = await Promise.all([...sources, "libcxx/std.cpp"].map(async (s) => {
    const o = path.join(objects, `${s.replace(/\W/g, "_")}.o`);
    await run(cc, ["--target=wasm32-unknown-unknown", "-nostdlibinc", "-Ilibcxx", ...flags, "-std=c++17", "-O3", "-msimd128", "-mbulk-memory", "-fno-exceptions", "-fno-rtti", "-ffunction-sections", "-fdata-sections", "-fvisibility=hidden", "-w", "-c", s, "-o", o], { cwd: here });
    return o;
  }));
  await run(ld, ["--no-entry", "--gc-sections", "--error-limit=0", "--strip-all", "-z", "stack-size=262144", ...made, "-o", file]);
  await appendFile(file, await licenses(name));
}));
