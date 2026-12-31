// 座標系は常に画像左上が(0,0)。メモリ上の行順と行間パディングだけを独立に指定する。
// 指定領域だけをtransferするので、全画面のRGBA配列をはじむ側に作る必要がない。
#pragma once
namespace rgba_region {
constexpr size_t limit = 4 * 1024 * 1024;
struct Region {
    size_t x,y,w,h,packedRow,stride,total;
    bool inverted;
    Region(MagickWand* im,Args a):x(integer(a[1])),y(integer(a[2])),w(integer(a[3],1)),h(integer(a[4],1)),
        packedRow(0),stride(integer(a[5],0,limit)),total(0),inverted(false){
        size_t iw=MagickGetImageWidth(im),ih=MagickGetImageHeight(im);
        check(x<iw && y<ih && w<=iw-x && h<=ih-y,"領域が画像の範囲外です");
        check(w<=limit/4,"RGBA領域が大きすぎます");
        packedRow=w*4;
        if(!stride) stride=packedRow; // ゼロはパディングなしの省略指定
        check(stride>=packedRow && h<=limit/stride,"行間隔が短いか、転送量の上限を超えました");
        total=h*stride;
        auto origin=str(a[6]);
        check(origin=="top" || origin=="bottom","行順はtopまたはbottomを指定してください");
        inverted=origin=="bottom";
        check(MagickGetImageColorspace(im)==sRGBColorspace,"先に色空間変換でsrgbにしてください");
    }
    size_t rowOffset(size_t logicalRow) const {
        return (inverted?h-1-logicalRow:logicalRow)*stride;
    }
};
static Value read(int,Args a){
    auto* im=images.get(a[0]).get();
    Region r(im,a);
    // 返すパディングは常に0。画像の隣の画素やメモリ内容を混入させない。
    vector<unsigned char> out(r.total,0);
    bool direct=!r.inverted && r.stride==r.packedRow;
    vector<unsigned char> packed(direct?0:r.packedRow*r.h);
    check(MagickExportImagePixels(im,r.x,r.y,r.w,r.h,"RGBA",CharPixel,
                                  direct?out.data():packed.data()),"RGBA領域の読込に失敗しました");
    if(!direct) for(size_t y=0;y<r.h;++y)
        memcpy(out.data()+r.rowOffset(y),packed.data()+y*r.packedRow,r.packedRow);
    return byteVector(out.data(),out.size());
}
static Value write(int,Args a){
    auto& target=images.get(a[0]);
    Region r(target.get(),a);
    auto data=bytes(a[7],r.total);
    // 範囲・全バイトを検査後、複製に書き、全行が成功したときだけハンドル先を交換する。
    auto next=copyImage(a[0]);
    if(!MagickGetImageAlphaChannel(next.get()))
        check(MagickSetImageAlphaChannel(next.get(),ActivateAlphaChannel),"アルファチャネルを有効にできません");
    bool direct=!r.inverted && r.stride==r.packedRow;
    vector<char> packed(direct?0:r.packedRow*r.h);
    if(!direct) for(size_t y=0;y<r.h;++y)
        memcpy(packed.data()+y*r.packedRow,data.data()+r.rowOffset(y),r.packedRow);
    check(MagickImportImagePixels(next.get(),r.x,r.y,r.w,r.h,"RGBA",CharPixel,
                                  direct?data.data():packed.data()),"RGBA領域の更新に失敗しました");
    target=std::move(next);
    return hajimu_bool(true);
}
}
