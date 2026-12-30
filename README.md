# soraoto_wasm_external_libs

ほかの作者のライブラリを、ブラウザとNode.jsで動く小さなWebAssemblyにしたもの。[soraoto](https://github.com/puchinya/soraoto_dsl)のために作った。オーディオのコーデックは、別のリポジトリ[soraoto_wasm_codecs](https://github.com/puchinya/soraoto_wasm_codecs)にある。

| モジュール | 働き | 元のライブラリ |
|---|---|---|
| `stretch.wasm` | 音の長さ、高さ、フォルマントを別々に変える | Signalsmith Stretch 1.4.0、Signalsmith Linear 0.6.4 |

## 使い方

リリースにあるパッケージを入れる。

```sh
npm install https://github.com/puchinya/soraoto_wasm_external_libs/releases/download/v0.1.1/soraoto-wasm-external-libs-0.1.1.tgz
```

```ts
import { Stretcher } from "soraoto-wasm-external-libs";

const module = await WebAssembly.compileStreaming(fetch("stretch.wasm"));
// 10秒の音を12秒にし、2半音上げる
const s = new Stretcher(module, { sampleRate: 48000, channels: 2, frames: 576000, map: [[0, 0], [576000, 480000]], transpose: 2 ** (2 / 12) });
for (const block of blocks) use(s.add(block)); // チャンネルごとのFloat32Array。何回に分けても、結果は同じ
use(s.end());
```

処理は呼び出したスレッドで行うので、画面のあるページではWorkerで使う。範囲、精度、誤りの条件は[仕様](docs/specs/stretch-interface.md)にある。

## 作り方

LLVMのclang(`wasm32`に対応したもの)と`wasm-ld`、Node.js 24以上が要る。Xcodeのclangは対応していない。

```sh
npm ci
npm run build
npm test
```

## 構成

- `docs/`: [文書の案内](docs/README.md)
- `stretch/`: 元のライブラリのうち使うファイル(変更なし)と、それを使う`stretch.cpp`
- `libcxx/`: ライブラリが使う、C++の標準ライブラリの一部。このリポジトリで書いた
- `src/`: JavaScriptのインターフェース

元のソースは、公式のリポジトリから取った。

| ライブラリ | 版 | コミット |
|---|---|---|
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | 1.4.0 | `a670068d9aeb64913331d5cc29337b19a457a7df` |
| [Signalsmith Linear](https://github.com/Signalsmith-Audio/linear) | 0.6.4 | `de55e6a50ffcf6f8f43f649692d94691c7025151` |

## リリース

`package.json`の`version`を上げ、同じ番号のタグ(`v0.1.1`など)を付けると、GitHub Actionsが試験し、パッケージをリリースに添付する。

## ライセンス

このリポジトリのコードも、元のライブラリもMITである。[`LICENSE`](LICENSE)にすべてを載せる。配布するときは、これを添える。

どのWASMにも、カスタムセクション`licenses`と`license-text`としてライセンスが入っている。WASMだけを取り出しても、何の条件で使えるかが分かる。
