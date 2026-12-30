// What is taken from others has the licenses that `LICENSE` gives.
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

/** The modules, and the folder of each library in them. */
const MODULES: Record<string, string[]> = { stretch: ["stretch/signalsmith-stretch", "stretch/signalsmith-linear"] };
const root = fileURLToPath(new URL("..", import.meta.url)), read = (file: string) => readFileSync(path.join(root, file), "latin1"), plain = (s: string) => s.replace(/\s+/g, " ").trim();
const COPYLEFT = /\b[AL]?GPL|\bMPL\b|GNU\s+(Affero|Lesser|Library|General)|Free Software Foundation|Mozilla Public/;

test("no file has a copyleft license", () => {
  const files = [...Object.keys(MODULES), "libcxx"].flatMap((folder) => readdirSync(path.join(root, folder), { recursive: true, withFileTypes: true }).filter((f) => f.isFile()).map((f) => path.relative(root, path.join(f.parentPath, f.name))));
  assert(files.length > 10);
  assert.deepEqual(files.filter((f) => COPYLEFT.test(read(f))), []);
});
test("LICENSE and every module have the text of every library", () => {
  const { license } = JSON.parse(read("package.json")) as { license: string }, own = plain(read("LICENSE").split(/^-{20,}$/m)[0]);
  for (const [name, libraries] of Object.entries(MODULES)) {
    const module = new WebAssembly.Module(readFileSync(path.join(root, `dist/${name}.wasm`))), of = (section: string) => WebAssembly.Module.customSections(module, section).map((b) => plain(Buffer.from(b).toString("latin1")));
    assert.deepEqual(of("licenses"), [license]);
    const [text, ...more] = of("license-text");
    assert.equal(more.length, 0);
    for (const part of [own, ...libraries.map((l) => plain(read(`${l}/LICENSE.txt`)))]) { assert(plain(read("LICENSE")).includes(part)); assert(text.includes(part)); }
  }
});
