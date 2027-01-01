# Repository Agent Workflow

This is the shared repository entry point for AI agents, including Codex and Claude Code. `CLAUDE.md` is only the Claude Code router and must defer to this file for shared rules.

Use `rtk` before shell commands. Use `rtk gh` for GitHub operations and `rtk git` for local Git operations.

## Scope and authority

`soraoto_wasm_external_libs` builds libraries of other authors as small WebAssembly modules for [Soraoto DSL](https://github.com/puchinya/soraoto_dsl). Audio codecs belong to [soraoto_wasm_codecs](https://github.com/puchinya/soraoto_wasm_codecs).

- Start documentation lookup at [`docs/README.md`](docs/README.md).
- `docs/specs/` owns what can be observed from outside (WHAT). It cannot redefine the Soraoto DSL language, which `soraoto_dsl` owns (`docs/specs/soraotoDSL/`).
- `docs/design/` owns the implementation and the reasons for it (HOW).
- Source code is the implementation, and tests (`test/`) are executable evidence.

## Documents and versions

- Keep only the latest specification and design. Edit them in place; do not add `-v2`, amendment, or review files.
- Put no version number in the filename of a specification, design, source, test, or data file.
- The version of the package is `version` in `package.json` only. A release is a tag `v<version>`.
- The product is unreleased: write no compatibility code, aliases, or migration steps.
- Write Markdown documents in Japanese. Files for AI agents (`AGENTS.md`, `CLAUDE.md`) stay in English.
- Follow the terms and the Japanese wording rules of [`soraoto_dsl`](https://github.com/puchinya/soraoto_dsl/blob/main/AGENTS.md).

## Licenses

- Take only libraries with permissive licenses, such as MIT and BSD. Never add GPL, LGPL, AGPL, or MPL code.
- Copy only the files that are used, unchanged, from an official release. Record the version and the commit in `README.md`.
- When a library is added, updated, or removed, change its license file, [`LICENSE`](LICENSE), the list in `test/licenses.test.ts`, `license` in `package.json`, and `.gitattributes` in the same commit.
- Every module carries the licenses in the custom sections `licenses` and `license-text`. `build.ts` writes them, and the tests check them.

## Engineering rules

- Do not edit the files of a library. Put changes into our own file beside them, such as `stretch/stretch.cpp`.
- `libcxx/` has only what the libraries use, and gives the same result on every machine.
- A change to the processing needs measurements against the accuracy in the specification. Do not loosen a limit to make a test pass.
- Verify with `npm run build` and `npm test`. Report each check as PASS, FAIL, NOT RUN, or BLOCKED with the command and the result.
- Commit no build products (`dist/`, `build/`, `*.tgz`).
