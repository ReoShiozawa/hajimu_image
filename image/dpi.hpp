#pragma once
// ピクセル数と物理的な印刷解像度を分離する。未定義単位を勝手に72dpiとは解釈しない。
namespace dpi {
static Value get(int,Args a){
    auto im=images.get(a[0]).get();
    auto units=MagickGetImageUnits(im);
    if(units==UndefinedResolution)return hajimu_null();
    check(units==PixelsPerInchResolution||units==PixelsPerCentimeterResolution,"画像の解像度単位が未対応です");
    double x=0,y=0;
    check(MagickGetImageResolution(im,&x,&y),"画像DPI取得失敗");
    if(units==PixelsPerCentimeterResolution){x*=2.54;y*=2.54;}
    check(isfinite(x)&&isfinite(y)&&x>0&&y>0,"画像DPI値が不正です");
    auto result=hajimu_array();
    hajimu_array_push(&result,hajimu_number(x));hajimu_array_push(&result,hajimu_number(y));return result;
}
static Value set(int,Args a){
    auto& target=images.get(a[0]);double x=num(a[1]),y=num(a[2]);
    check(x>=1&&x<=2400&&y>=1&&y<=2400,"画像DPIは1〜2400です");
    auto clone=copyImage(a[0]);auto im=clone.get();
    check(MagickSetImageUnits(im,PixelsPerInchResolution)&&MagickSetImageResolution(im,x,y),"画像DPI設定失敗");
    target=std::move(clone);return hajimu_bool(true);
}
}
