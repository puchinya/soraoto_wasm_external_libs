# `stretch.wasm`の仕様

1つの音の長さ、高さ、フォルマントを、互いに独立に変える。

## できること

| 項目 | 範囲 |
|---|---|
| チャンネル | 1か2 |
| サンプルレート | 8000〜384000 Hz。入力と出力で同じ |
| 長さの比率(作る音 ÷ 元の音) | 0.5〜2。場所ごとに変えられる |
| `transpose` | 高さの倍率。0.5〜2。フォルマントは動かない |
| `formant` | フォルマントの倍率。0.5〜2。高さは動かない |
| `frames` | 作る音の長さ。1〜2^29サンプル |

- `map`は「作る音の位置、元の音の位置」の組の並びである。2組以上で、どちらも増えていくこと。組の間では速さが一定で、最初の組の前と最後の組の後は、隣の速さが続く。
- 元の音の前と後ろは無音とする。
- 作る音の長さは、いつも正確に`frames`になる。

## 結果の決まり

- 入力を何回に分けても、結果はサンプル単位で同じになる。
- 同じWASMと同じJavaScriptエンジンでは、いつも同じ結果になる。
- 何も変えないときは、入力と同じサンプルになる。

## 精度

| 項目 | 条件 | 許す誤差 |
|---|---|---|
| 高さ | 一定の正弦波、55〜8000 Hz | ±2セント |
| フォルマント | 合成した母音(基本周波数70〜140 Hz)の第1〜第3フォルマント | ±3% |
| 位置 | 短いクリック。どこにあってもよい | ±2 ms。ほかの場所に出る音は、クリックの25%まで |

作者によると、長さの比率は0.75〜1.5が最もきれいである。

## 関数

JavaScriptからは`Stretcher`で使う。ほかの言語からは、次の関数を直接呼ぶ。数値の`double`と`float`はWASMの`f64`と`f32`、ポインターは`i32`である。

| 関数 | 働き |
|---|---|
| `void *alloc(size_t n)`、`void release(void *p)` | メモリーの確保と解放 |
| `Stretch *stretch_new(int channels, double rate, double frames, const Point *map, int count, double transpose, double formant)` | 始める。`Point`は`double`2つ(作る音、元の音)。範囲の外では0を返す。どの数も有限であること |
| `float *stretch_room(Stretch *s, int frames)` | 入力を書く場所。チャンネルごとに`frames`サンプルずつ続ける |
| `void stretch_write(Stretch *s, int frames)` | 書いた入力を渡す。`frames`は直前の`stretch_room`と同じにする |
| `void stretch_end(Stretch *s)` | 入力の終わり。1回だけ呼ぶ |
| `int stretch_made(Stretch *s)` | できているサンプルの数 |
| `const float *stretch_samples(Stretch *s, int channel)` | できているサンプル |
| `void stretch_clear(Stretch *s)` | できているサンプルを捨てる。読んだ後に呼ぶ |

- モジュールは、`math`から`sin`、`cos`、`exp`、`log`、`pow`を読み込む。JavaScriptの`Math`でよい。
- 1つのインスタンスは1つの音に使い、終わったら捨てる。メモリーが足りないときは、例外で止まる。

## カスタムセクション

`licenses`にSPDXの式、`license-text`に使っているすべてのライセンスの全文が入る。
