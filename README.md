# hajimu_image 0.3.1

PNG/JPEGの作成・変換・拡縮

Build: `make` (C++17). Linux: `libmagickwand-dev`. Windows: MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-imagemagick`.

macOS: ImageMagick 7 (pkg-config)。依存ライブラリは実行時も必要です。

失敗時は直後に エラー/last_error() で確認。単一スレッド向け。

| 名前 | 基本API | 制約 |
|---|---|---|
| image | 作成/create(幅,高さ,色)、読込/load(path)、拡縮/resize(id,幅,高さ)、サイズ/size(id)、保存/save(id,path)、閉じる/close | ImageMagick 7 MagickWand。png/jpg/jpeg/webp、3200万画素まで |

## API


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
取り込む "./hajimu_image.hjp" として 画像
変数 写真 = 画像["読込"]("photo.jpg")
画像["向き補正"](写真)
画像["縮小"](写真, 640, 480)
画像["付加情報削除"](写真)
画像["品質保存"](写真, "thumb.webp", 85)
画像["閉じる"](写真)
```

読込時のピクセルは sRGB にそろえます。CMYK JPEG も画素取得は RGBA 順です。色付きの画素をグレー画像に書き込む場合は RGB に戻します。印刷用 CMYK 分版や ICC 校正を維持する API ではありません。
