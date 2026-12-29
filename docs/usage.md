# hajimu_image の仕様と使用例

`エラー情報 / error_info()` はエラーがなければ `[]`、あれば
`["hajimu_image", 種別, コード, 説明]` を返します。種別は "operation"、個別コードのない場合は空文字列です。
通常のAPIを次に呼び出す前に取得してください。`last_error()` と同様、照会だけではエラーは消えません。

[READMEに戻る](../README.md)

## 文字・回転・フィルタ / Text, rotation and filters (v0.4.0)

以下は画像を直接変更し、成功時に真を返します。 / All edit in place and return true on success.

| API | 仕様 / Contract |
|---|---|
| 文字描画 / draw_text(id,x,y,text,sizePx,color) | 左上基準。UTF-8 1～4096 バイト、1～512 px。Pango/Cairo の Sans とシステムの代替フォントを使用。文字領域は最大1600万画素、各辺32767以下。Plain text only: no path lookup, markup, percent expansion or formatting. Coordinates refer to the top left; glyph coverage depends on installed fonts. |
| 任意回転 / rotate_free(id,degrees,background) | 時計回り、小数・負数可。背景色 none で透過。Clockwise fractional degrees, expanded canvas; use "none" for transparency. Conservative 32 MP size check including rotation margins. Existing rotate remains restricted to quarter turns. |
| 二値化 / threshold(id,level) | グレー変換後、整数しきい値 0～255 を超える画素が白。Grayscale, then white above the level, black otherwise. |
| 輪郭抽出 / edge(id,radius) | グレー変換後に輪郭を強調。Grayscale edge filter, 0 < radius ≤ 10 pixels. |
| 色空間変換 / convert_color(id,space) | gray（グレー）、srgb、linear-rgb（線形RGB）。画素取得は現在の空間の値。Pixel values use the current space; convert back to srgb before exchanging standard RGBA. Grayscale conversion loses color. |

```jp
取り込む "hajimu_image" として I
var pic=I["create"](320,100,"white")
I["文字描画"](pic,8,8,"@photo.txt 100% 日本語",24,"black")
I["rotate_free"](pic,12.5,"white")
I["二値化"](pic,128)
I["edge"](pic,1)
I["色空間変換"](pic,"srgb")
I["close"](pic)
```

## 配列と描画 / Buffers and drawing (v0.4.0)

引数一覧は [API](../README.md#api) を参照。返す配列は独立した int32 数値配列で、元画像を閉じても使用可能。
入力は通常配列または数値配列で、各要素は整数 0～255。上限は 64,000,000 要素（出力だけで最大 256 MB）。
画素配列は左上から行順の RGBA、余白なし、アルファ乗算なし。幅×高さ×4 要素が必要。
配列読込・配列保存は圧縮形式の PNG/JPEG/WebP。品質配列保存は JPEG/WebP のみ、1～100。
描画は元画像を更新し成功時は真。矩形は左上と幅・高さ、円は中心と半径で指定。
線幅は整数 1～256。図形本体は画像内に収める（線のはみ出しはクリップ）。

See the [API table](../README.md#api) for both names. Pass arrays or numeric vectors of integers
0..255. Results are independent int32 vectors, up to 64 million samples (256 MB before other copies).
Raw RGBA is tightly packed, top row first, straight alpha, exactly width × height × 4 samples.
Use load_bytes and encode for encoded PNG, JPEG or WebP, not raw pixels. Quality 1..100 applies
only to JPEG/WebP. Drawing updates the image and returns true. Coordinates are zero-based;
keep endpoints, rectangles and circles inside the image. Strokes (1..256 px) clip at edges.
On failure read last_error() before another operation. Close each image handle once.

```jp
取り込む "hajimu_image" として I
var pic = I["作成"](64,48,"white")
I["line"](pic,0,0,63,47,"blue",2)
I["塗り円"](pic,32,24,8,"#ff8800")
var png = I["encode"](pic,"png")
I["閉じる"](pic)
var other = I["配列読込"](png)
print(I["pixel"](other,32,24))
I["close"](other)
```

編集はハンドルの画像を直接更新。元の画像を残す場合は複製する。座標は左上が(0,0)。

| API | 内容 |
|---|---|
| 複製/clone(id) | 独立した画像ハンドルを返す |
| 縮小/fit(id, 幅, 高さ) | 縦横比を保って枠内に収める。拡大しない |
| 切抜/crop(id, x, y, 幅, 高さ) | 範囲外を拒否 |
| 回転/rotate(id, 度) | 時計回り、-360〜360の90度単位 |
| 左右反転/flop(id)、上下反転/flip(id)、向き補正/auto_orient(id) | EXIFによる向き補正は付加情報削除より先に行う |
| 合成/composite(背景id, 前景id, x, y) | 前景を背景に重ねる。負の座標も可 |
| 画素/pixel(id, x, y)、画素設定/set_pixel(id, x, y, 色) | 取得はRGBA各0〜255。設定例 "#ff8800" |
| グレー/grayscale(id)、ぼかし/blur(id, sigma) | sigmaは0より大きく30以下 |
| 明度調整/adjust(id, 明度, コントラスト) | 各-100〜100 |
| 付加情報削除/strip(id) | プロファイル・コメントを削除 |
| 品質保存/save_quality(id, パス, 品質) | JPEG/WebPの品質1〜100 |

読込は64,000,000バイト以内の静止画。保存時は形式変換用に複製するためメモリに余裕を持たせる。
一時ファイルを同期後に同じディレクトリで置換。既存ファイルのアクセス権は継承しない。リンク先を直接更新する処理ではない。

```jp
取り込む "hajimu_image" として 画像
変数 写真 = 画像["読込"]("photo.jpg")
画像["向き補正"](写真)
画像["縮小"](写真, 640, 480)
画像["付加情報削除"](写真)
画像["品質保存"](写真, "thumb.webp", 85)
画像["閉じる"](写真)
```

読込時のピクセルは sRGB にそろえます。CMYK JPEG も画素取得は RGBA 順です。色付きの画素をグレー画像に書き込む場合は RGB に戻します。印刷用 CMYK 分版や ICC 校正を維持する API ではありません。
