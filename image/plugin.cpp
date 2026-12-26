#define PACKAGE_VERSION "0.3.2"
#include <unistd.h>
#include <cerrno>
#include <cctype>
#include "common.hpp"
#include "files.hpp"
#include <filesystem>
#if __has_include(<MagickWand/MagickWand.h>)
#include <MagickWand/MagickWand.h>
#else
#include <wand/MagickWand.h>
#endif

static bool resizeWand(MagickWand* im,size_t w,size_t h){
#if MagickLibVersion < 0x700
    return MagickResizeImage(im,w,h,LanczosFilter,1.0);
#else
    return MagickResizeImage(im,w,h,LanczosFilter);
#endif
}
static Handles<shared_ptr<MagickWand>> images;
static shared_ptr<MagickWand> makeImage(){
    static bool ready=(MagickWandGenesis(),true);
    (void)ready;
    return shared_ptr<MagickWand>(NewMagickWand(),DestroyMagickWand);
}
static void bounds(size_t w,size_t h){check(w && h && w<=32000000/h,"画像サイズが範囲外です");}
static Value create(int,Args a){
    auto im=makeImage();
    int w=integer(a[0]),h=integer(a[1]);
    bounds(w,h);
    shared_ptr<PixelWand> color(NewPixelWand(),DestroyPixelWand);
    check(PixelSetColor(color.get(),str(a[2]).c_str()),"色が不正です");
    check(MagickNewImage(im.get(),w,h,color.get()),"画像作成失敗");
    return images.add(im);
}
static Value loadImage(int,Args a){
    auto im=makeImage();
    ifstream file(std::filesystem::u8path(str(a[0])),ios::binary|ios::ate);
    auto size=file.tellg();
    check(size>=8 && size<=64000000,"ファイルを確認してください");
    string data(size,'\0');
    check(bool(file.seekg(0).read(data.data(),size)),"読み込み失敗");
    check(data.compare(0,8,"\x89PNG\r\n\x1a\n")==0 || data.compare(0,3,"\xff\xd8\xff")==0 || (size>=12 && data.compare(0,4,"RIFF")==0 && data.compare(8,4,"WEBP")==0),"PNG/JPEG/WebPのみ対応");
    check(MagickPingImageBlob(im.get(),data.data(),data.size()),"画像形式が不正です");
    bounds(MagickGetImageWidth(im.get()),MagickGetImageHeight(im.get()));
    check(MagickGetNumberImages(im.get())==1,"静止画のみ対応");
    ClearMagickWand(im.get());
    check(MagickReadImageBlob(im.get(),data.data(),data.size()),"デコード失敗");
    check(MagickGetNumberImages(im.get())==1,"静止画のみ対応");
    bounds(MagickGetImageWidth(im.get()),MagickGetImageHeight(im.get()));
    // pixel() の契約は RGBA。CMYK の C/M/Y をそのまま R/G/B として
    // 返さないよう、読み込み時に実ピクセルを sRGB に変換する。
    if(MagickGetImageColorspace(im.get())!=sRGBColorspace){
        check(MagickTransformImageColorspace(im.get(),sRGBColorspace),"RGB色空間への変換失敗");
        // 元のCMYK等のICCをそのまま付けたsRGB画像として保存しない。
        size_t length=0;
        auto profile=MagickRemoveImageProfile(im.get(),"icc",&length);
        if(profile) MagickRelinquishMemory(profile);
    }
    return images.add(im);
}
static Value resizeImage(int,Args a){
    int w=integer(a[1]),h=integer(a[2]);
    bounds(w,h);
    check(resizeWand(images.get(a[0]).get(),w,h),"リサイズ失敗");
    return hajimu_bool(true);
}
static Value dimensions(int,Args a){
    auto im=images.get(a[0]).get();
    auto out=hajimu_array();
    hajimu_array_push(&out,hajimu_number(MagickGetImageWidth(im)));
    hajimu_array_push(&out,hajimu_number(MagickGetImageHeight(im)));
    return out;
}
static shared_ptr<MagickWand> copyImage(const Value& id){
    auto im=CloneMagickWand(images.get(id).get());
    check(im,"画像の複製に失敗しました");
    return shared_ptr<MagickWand>(im,DestroyMagickWand);
}
static Value duplicate(int,Args a){return images.add(copyImage(a[0]));}
static Value fit(int,Args a){
    auto im=images.get(a[0]).get();
    double w=MagickGetImageWidth(im),h=MagickGetImageHeight(im);
    double scale=min({1.0,integer(a[1],1)/w,integer(a[2],1)/h});
    if(scale<1) check(resizeWand(im,max(1L,lround(w*scale)),max(1L,lround(h*scale))),"縮小失敗");
    return hajimu_bool(true);
}
static Value crop(int,Args a){
    auto im=images.get(a[0]).get();
    size_t x=integer(a[1]),y=integer(a[2]),w=integer(a[3],1),h=integer(a[4],1);
    check(x+w<=MagickGetImageWidth(im) && y+h<=MagickGetImageHeight(im),"切り抜き範囲が画像外です");
    check(MagickCropImage(im,w,h,x,y) && MagickResetImagePage(im,"0x0+0+0"),"切り抜き失敗");
    return hajimu_bool(true);
}
static Value rotateImage(int,Args a){
    int angle=integer(a[1],-360,360);
    check(angle%90==0,"90度単位で指定してください");
    auto im=images.get(a[0]).get();
    shared_ptr<PixelWand> background(NewPixelWand(),DestroyPixelWand);
    check(MagickRotateImage(im,background.get(),angle) && MagickResetImagePage(im,"0x0+0+0"),"回転失敗");
    return hajimu_bool(true);
}
static Value composite(int,Args a){
    auto dest=images.get(a[0]).get(),src=images.get(a[1]).get();
    check(src!=dest,"合成元は別の画像を指定してください");
    int x=integer(a[2],-32000000,32000000),y=integer(a[3],-32000000,32000000);
#if MagickLibVersion < 0x700
    check(MagickCompositeImage(dest,src,OverCompositeOp,x,y),"合成失敗");
#else
    check(MagickCompositeImage(dest,src,OverCompositeOp,MagickTrue,x,y),"合成失敗");
#endif
    return hajimu_bool(true);
}
static Value strip(int,Args a){
    check(MagickStripImage(images.get(a[0]).get()),"メタデータ削除失敗");
    return hajimu_bool(true);
}
static Value gray(int,Args a){
    check(MagickTransformImageColorspace(images.get(a[0]).get(),GRAYColorspace),"グレー変換失敗");
    return hajimu_bool(true);
}
static Value blur(int,Args a){
    double sigma=num(a[1]);
    check(sigma>0 && sigma<=30,"ぼかしは0より大きく30以下にしてください");
    check(MagickGaussianBlurImage(images.get(a[0]).get(),0,sigma),"ぼかし失敗");
    return hajimu_bool(true);
}
template<bool horizontal> static Value mirror(int,Args a){
    auto im=images.get(a[0]).get();
    check(horizontal?MagickFlopImage(im):MagickFlipImage(im),"反転失敗");
    return hajimu_bool(true);
}
static Value orient(int,Args a){
    auto im=images.get(a[0]).get();
    check(MagickAutoOrientImage(im),"向き補正失敗");
    return hajimu_bool(true);
}
static Value adjust(int,Args a){
    double brightness=num(a[1]),contrast=num(a[2]);
    check(abs(brightness)<=100 && abs(contrast)<=100,"明度・コントラストは-100から100です");
    check(MagickBrightnessContrastImage(images.get(a[0]).get(),brightness,contrast),"明度補正失敗");
    return hajimu_bool(true);
}
template<bool set> static Value pixel(int,Args a){
    auto im=images.get(a[0]).get();
    size_t x=integer(a[1]),y=integer(a[2]);
    check(x<MagickGetImageWidth(im) && y<MagickGetImageHeight(im),"画像外の座標です");
    shared_ptr<PixelWand> p(NewPixelWand(),DestroyPixelWand);
    if(set){
        check(PixelSetColor(p.get(),str(a[3]).c_str()),"色が不正です");
        // グレー画像は単一チャネルのため、色を書き込む前に RGB の領域に戻す。
        if(MagickGetImageColorspace(im)!=sRGBColorspace)
            check(MagickTransformImageColorspace(im,sRGBColorspace),"RGB色空間への変換失敗");
        if(PixelGetAlpha(p.get())<1 && !MagickGetImageAlphaChannel(im))
            check(MagickSetImageAlphaChannel(im,ActivateAlphaChannel),"透過設定失敗");
        check(MagickSetImagePixelColor(im,x,y,p.get()),"画素設定失敗");
        return hajimu_bool(true);
    }
    check(MagickGetImagePixelColor(im,x,y,p.get()),"画素取得失敗");
    auto rgba=hajimu_array();
    for(double v:{PixelGetRed(p.get()),PixelGetGreen(p.get()),PixelGetBlue(p.get()),PixelGetAlpha(p.get())})
        hajimu_array_push(&rgba,hajimu_number(round(clamp(v,0.0,1.0)*255)));
    return rgba;
}
// 同じディレクトリで書き終えてから置換し、途中の失敗で旧ファイルを失わない。
static void replaceFile(const string& path,const unsigned char* data,size_t size){
    string tmp=(std::filesystem::u8path(path).parent_path()/".hajimu-XXXXXX").u8string();
    int fd=createTemp(tmp);
    check(fd>=0,"一時ファイルを作成できません");
    try {
        while(size){
            auto written=write(fd,data,size);
            if(written<0 && errno==EINTR) continue;
            check(written>0,"画像書き込み失敗");
            size-=written;
            data+=written;
        }
        check(syncTemp(fd)==0,"画像の同期失敗");
        int rc=close(fd);
        fd=-1;
        check(rc==0 && publishTemp(tmp,path,true),"画像の置換失敗");
    } catch(...){
        if(fd>=0) close(fd);
        removeTemp(tmp);
        throw;
    }
}
static Value save(int argc,Args a){
    string path=str(a[1]);
    auto dot=path.find_last_of('.');
    check(dot!=string::npos,"拡張子が必要です");
    string ext=path.substr(dot+1);
    for(char& c:ext) c=char(tolower((unsigned char)c));
    check(ext=="png" || ext=="jpg" || ext=="jpeg" || ext=="webp","拡張子はpng/jpg/jpeg/webp");
    auto image=copyImage(a[0]);
    auto im=image.get();
    check(MagickSetImageFormat(im,ext=="png"?"PNG":ext=="webp"?"WEBP":"JPEG"),"変換失敗");
    if(argc==3){
        check(ext!="png","品質指定はJPEG/WebPのみです");
        check(MagickSetImageCompressionQuality(im,integer(a[2],1,100)),"品質設定失敗");
    }
    size_t n=0;
    unique_ptr<unsigned char,decltype(&MagickRelinquishMemory)> data(MagickGetImageBlob(im,&n),MagickRelinquishMemory);
    check(data && n,"変換失敗");
    replaceFile(path,data.get(),n);
    return hajimu_bool(true);
}
static Value closeImage(int,Args a){return images.close(a[0]);}
PLUGIN("hajimu_image",
    API("作成","create",create,3),API("読込","load",loadImage,1),API("サイズ","size",dimensions,1),
    API("拡縮","resize",resizeImage,3),API("保存","save",save,2),API("閉じる","close",closeImage,1),
    API("品質保存","save_quality",save,3),API("複製","clone",duplicate,1),API("縮小","fit",fit,3),
    API("切抜","crop",crop,5),API("回転","rotate",rotateImage,2),API("合成","composite",composite,4),
    API("左右反転","flop",mirror<true>,1),API("上下反転","flip",mirror<false>,1),
    API("向き補正","auto_orient",orient,1),API("明度調整","adjust",adjust,3),
    API("付加情報削除","strip",strip,1),
    API("グレー","grayscale",gray,1),API("ぼかし","blur",blur,2),
    API("画素","pixel",pixel<false>,3),API("画素設定","set_pixel",pixel<true>,4))
