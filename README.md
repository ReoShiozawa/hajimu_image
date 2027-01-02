# hajimu_image

Image processing for Hajimu · [v0.5.0](https://github.com/ReoShiozawa/hajimu_image/releases/tag/v0.5.0) · [API](#api) · [技術資料](docs/usage.md) · [変更履歴](CHANGELOG.md)

静止画を読み込み、切り抜き、縮小、形式変換ができます。次の例では画像ファイルを用意せず、単色のPNGを生成します。

## 導入

[はじむ](https://github.com/ReoShiozawa/hajimu) v1.5.2 と最新の署名付き公式レジストリで確認しています。対象は macOS arm64、Ubuntu 24.04 x64、Windows x64 です。

```sh
# 新しいディレクトリでのみ初期化
hajimu pkg init
hajimu pkg add hajimu_image
hajimu pkg audit
```

既存プロジェクトは初期化せず、更新時は `hajimu pkg update hajimu_image` を実行します。名前が見つからない場合は[公式一覧の更新と実行環境の準備](https://github.com/ReoShiozawa/hajimu/blob/main/docs/PACKAGE_MANAGEMENT_V2.md)を確認してください。

| macOS | Ubuntu 24.04 | Windows・MSYS2 UCRT64 |
|---|---|---|
| `brew install imagemagick pango` | `apt install libmagickwand-dev libpango1.0-dev fonts-dejavu-core` | `pacman -S --needed mingw-w64-ucrt-x86_64-imagemagick mingw-w64-ucrt-x86_64-pango` |

ソースビルド用の開発ファイルも含みます。WindowsではUCRT64のbinをPATHに含めてください。

## 最初のプログラム

sample.png に320×180の画像を保存します。操作は原則として画像を直接変更します。原画も残すときは clone で複製します。

[examples/quickstart.jp](examples/quickstart.jp) をプロジェクト直下で `hajimu quickstart.jp` として実行します。

```jp
取り込む "hajimu_image" として P
変数 pic = P["作成"](320, 180, "#217a67")
表示(P["保存"](pic, "sample.png"))
P["閉じる"](pic)
```

出力例：

```text
真
```

## API

日本語名と英語名は同じ関数です。引数の順序も共通です。

| 日本語 | 英語と引数 |
|---|---|
| `作成` | `create(width, height, color)` |
| `読込` | `load(path)` |
| `サイズ` | `size(image)` |
| `拡縮` | `resize(image, width, height)` |
| `保存` | `save(image, path)` |
| `閉じる` | `close(image)` |
| `品質保存` | `save_quality(image, path, quality)` |
| `複製` | `clone(image)` |
| `縮小` | `fit(image, maxWidth, maxHeight)` |
| `切抜` | `crop(image, x, y, width, height)` |
| `回転` | `rotate(image, degrees)` |
| `任意回転` | `rotate_free(image, degrees, background)` |
| `文字描画` | `draw_text(image, x, y, text, sizePx, color)` |
| `二値化` | `threshold(image, level)` |
| `輪郭抽出` | `edge(image, radius)` |
| `色空間変換` | `convert_color(image, space)` |
| `合成` | `composite(image, overlay, x, y)` |
| `左右反転` | `flop(image)` |
| `上下反転` | `flip(image)` |
| `向き補正` | `auto_orient(image)` |
| `明度調整` | `adjust(image, brightness, contrast)` |
| `付加情報削除` | `strip(image)` |
| `グレー` | `grayscale(image)` |
| `ぼかし` | `blur(image, sigma)` |
| `画素` | `pixel(image, x, y)` |
| `画素設定` | `set_pixel(image, x, y, color)` |
| `画素配列作成` | `from_rgba(width, height, bytes)` |
| `画素配列` | `to_rgba(image)` |
| `配列読込` | `load_bytes(bytes)` |
| `配列保存` | `encode(image, format)` |
| `品質配列保存` | `encode_quality(image, format, quality)` |
| `直線` | `line(image, x1, y1, x2, y2, color, thickness)` |
| `矩形` | `rectangle(image, x, y, width, height, color, thickness)` |
| `塗り矩形` | `fill_rectangle(image, x, y, width, height, color)` |
| `円` | `circle(image, x, y, radius, color, thickness)` |
| `塗り円` | `fill_circle(image, x, y, radius, color)` |
| `エラー` | `last_error()` |

失敗時は次の操作の前に `P["エラー"]()` を確認してください。通常の戻り値が偽、空配列、0の場合と区別できます。制限とデータ形式は[技術資料](docs/usage.md)を参照してください。

## 開発とテスト

C++17、make、Python 3を使います。リポジトリ直下で実行してください。 pkg-configも必要です。

```sh
make
make test HAJIMU=/path/to/nihongo
```

`make` の既定は all（ビルドのみ）。`make test` はビルド後、stress.py と tests/regression.py を順に実行します。
The default target only builds. Run `make test` for stress and regression checks.
Override `HAJIMU` and `PYTHON` as needed. The runtime is searched in ../../jp, ../../../jp and the current directory.

修正PRには、変更前に失敗して変更後に成功する最小の例を添えてください。[不具合報告](https://github.com/ReoShiozawa/hajimu_image/issues/new)にはOS、はじむとパッケージの版、期待結果、実際の出力を記載し、認証情報や個人データは除いてください。

## ライセンス
[MIT License](LICENSE) © 2026 Reo Shiozawa。
[第三者の権利表示と再配布条件](THIRD_PARTY_NOTICES.txt)も参照してください。

[RGBA領域の転送](docs/usage.md#アトラスの1タイルだけを転送する)は、行順や行間隔の異なるテクスチャ・バッファと一部分だけを交換できます。

表示用画像の生成を高速化する[サムネイルキャッシュと共有RGBA](docs/usage.md#表示サムネイルの再利用とgpu読戻し)を利用できます。旧RGBA配列APIを維持し、システム共有ABI v2の候補が有効な時だけ、GPU画素の所有バッファとの接続を利用できます。
