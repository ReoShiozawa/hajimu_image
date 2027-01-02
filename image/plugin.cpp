#define PACKAGE_VERSION "0.5.0"
#include <unistd.h>
#include <cerrno>
#include <cctype>
#include "common.hpp"
#include "files.hpp"
#include <filesystem>
#include <pango/pangocairo.h>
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
static Value decode(const string& data){
    auto im=makeImage();
    auto size=data.size();
    check(data.compare(0,8,"\x89PNG\r\n\x1a\n")==0 || data.compare(0,3,"\xff\xd8\xff")==0 || (size>=12 && data.compare(0,4,"RIFF")==0 && data.compare(8,4,"WEBP")==0),"PNG/JPEG/WebPのみ対応");
    check(MagickPingImageBlob(im.get(),data.data(),data.size()),"画像形式が不正です");
    bounds(MagickGetImageWidth(im.get()),MagickGetImageHeight(im.get()));
    check(MagickGetNumberImages(im.get())==1,"静止画のみ対応");
    ClearMagickWand(im.get());
    check(MagickReadImageBlob(im.get(),data.data(),data.size()),"デコード失敗");
    check(MagickGetNumberImages(im.get())==1,"静止画のみ対応");
    bounds(MagickGetImageWidth(im.get()),MagickGetImageHeight(im.get()));
    if(MagickGetImageColorspace(im.get())!=sRGBColorspace){
        check(MagickTransformImageColorspace(im.get(),sRGBColorspace),"RGB色空間への変換失敗");
        size_t length=0;
        auto profile=MagickRemoveImageProfile(im.get(),"icc",&length);
        if(profile) MagickRelinquishMemory(profile);
    }
    return images.add(im);
}
static Value loadImage(int,Args a){
    ifstream file(std::filesystem::u8path(str(a[0])),ios::binary|ios::ate);
    auto size=file.tellg();
    check(size>=8 && size<=64000000,"ファイルを確認してください");
    string data(size,'\0');
    check(bool(file.seekg(0).read(data.data(),size)),"読み込み失敗");
    return decode(data);
}
static string bytes(const Value& v,size_t expected=0){
    bool numeric=v.type==VALUE_NUMERIC_ARRAY;
    auto& array=v.numeric_array;
    int n=numeric?array.length:len(v);
    check(n>0 && n<=64000000 && (!expected || size_t(n)==expected),"バッファ長が不正です");
    string out(n,'\0');
    for(int i=0;i<n;i++){
        double x;
        if(!numeric) x=num(v.array.elements[i]);
        else switch(array.dtype){
            case NUMERIC_DTYPE_I32:x=static_cast<int32_t*>(array.data)[i];break;
            case NUMERIC_DTYPE_I64:x=static_cast<int64_t*>(array.data)[i];break;
            case NUMERIC_DTYPE_F32:x=static_cast<float*>(array.data)[i];break;
            case NUMERIC_DTYPE_F64:x=static_cast<double*>(array.data)[i];break;
            default:throw runtime_error("数値配列が必要です");
        }
        if(!(x>=0 && x<=255 && trunc(x)==x)) throw runtime_error("0..255の整数が必要です");
        out[i]=char(static_cast<unsigned char>(x));
    }
    return out;
}
static Value loadBytes(int,Args a){return decode(bytes(a[0]));}
static Value fromRGBA(int,Args a){
    size_t w=integer(a[0],1),h=integer(a[1],1);
    bounds(w,h);
    auto data=bytes(a[2],w*h*4);
    auto im=makeImage();
    check(MagickConstituteImage(im.get(),w,h,"RGBA",CharPixel,data.data()),"RGBA変換失敗");
    return images.add(im);
}
static Value toRGBA(int,Args a){
    auto im=images.get(a[0]).get();
    auto w=MagickGetImageWidth(im),h=MagickGetImageHeight(im);
    check(w*h<=16000000,"RGBAバッファ上限です");
    vector<unsigned char> data(w*h*4);
    check(MagickExportImagePixels(im,0,0,w,h,"RGBA",CharPixel,data.data()),"RGBA取得失敗");
    return byteVector(data.data(),data.size());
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
static Value rotateFree(int,Args a){
    auto& target=images.get(a[0]);
    double degrees=remainder(num(a[1]),360.0);
    double rad=degrees*acos(-1.0)/180;
    double w=MagickGetImageWidth(target.get()),h=MagickGetImageHeight(target.get());
    if(fmod(degrees,90)!=0){
        double c=abs(cos(rad)),s=abs(sin(rad));
        bounds(size_t(ceil(w*c+h*s))+4,size_t(ceil(w*s+h*c))+4);
    }
    shared_ptr<PixelWand> bg(NewPixelWand(),DestroyPixelWand);
    check(PixelSetColor(bg.get(),str(a[2]).c_str()),"背景色が不正です");
    auto out=copyImage(a[0]);
    check(MagickRotateImage(out.get(),bg.get(),degrees) &&
          MagickResetImagePage(out.get(),"0x0+0+0"),"回転失敗");
    bounds(MagickGetImageWidth(out.get()),MagickGetImageHeight(out.get()));
    target=std::move(out);
    return hajimu_bool(true);
}
static Value overlay(MagickWand* dest,MagickWand* src,int x,int y){
#if MagickLibVersion < 0x700
    check(MagickCompositeImage(dest,src,OverCompositeOp,x,y),"合成失敗");
#else
    check(MagickCompositeImage(dest,src,OverCompositeOp,MagickTrue,x,y),"合成失敗");
#endif
    return hajimu_bool(true);
}
static Value composite(int,Args a){
    auto dest=images.get(a[0]).get(),src=images.get(a[1]).get();
    check(src!=dest,"合成元は別の画像を指定してください");
    return overlay(dest,src,integer(a[2],-32000000,32000000),integer(a[3],-32000000,32000000));
}
static Value drawText(int,Args a){
    auto im=images.get(a[0]).get();
    int x=integer(a[1],0,int(MagickGetImageWidth(im))-1);
    int y=integer(a[2],0,int(MagickGetImageHeight(im))-1);
    auto text=str(a[3]);
    check(!text.empty() && text.size()<=4096 && g_utf8_validate(text.data(),text.size(),nullptr),"UTF-8文字列が必要です");
    int size=integer(a[4],1,512);
    shared_ptr<PixelWand> color(NewPixelWand(),DestroyPixelWand);
    check(PixelSetColor(color.get(),str(a[5]).c_str()),"色が不正です");
    // Render only an alpha mask. User text never reaches a markup or Magick parser.
    shared_ptr<PangoContext> context(pango_font_map_create_context(pango_cairo_font_map_get_default()),g_object_unref);
    shared_ptr<PangoLayout> layout(pango_layout_new(context.get()),g_object_unref);
    shared_ptr<PangoFontDescription> font(pango_font_description_new(),pango_font_description_free);
    pango_font_description_set_family(font.get(),"Sans");
    pango_font_description_set_absolute_size(font.get(),size*PANGO_SCALE);
    pango_layout_set_font_description(layout.get(),font.get());
    pango_layout_set_text(layout.get(),text.data(),int(text.size()));
    PangoRectangle ink;
    pango_layout_get_pixel_extents(layout.get(),&ink,nullptr);
    int w=min(int(MagickGetImageWidth(im))-x,ink.x+ink.width);
    int h=min(int(MagickGetImageHeight(im))-y,ink.y+ink.height);
    if(w<=0 || h<=0) return hajimu_bool(true);
    check(w<=32767 && h<=32767 && w*h<=16000000,"文字領域が大きすぎます");
    shared_ptr<cairo_surface_t> mask(cairo_image_surface_create(CAIRO_FORMAT_A8,w,h),cairo_surface_destroy);
    shared_ptr<cairo_t> cr(cairo_create(mask.get()),cairo_destroy);
    pango_cairo_show_layout(cr.get(),layout.get());
    cairo_surface_flush(mask.get());
    check(!cairo_status(cr.get()) && !cairo_surface_status(mask.get()),"文字描画失敗");
    auto pixels=cairo_image_surface_get_data(mask.get());
    int stride=cairo_image_surface_get_stride(mask.get());
    double alpha=PixelGetAlpha(color.get());
    vector<unsigned char> rgba(w*h*4);
    auto channel=[](double v){return static_cast<unsigned char>(round(clamp(v,0.0,1.0)*255));};
    auto r=channel(PixelGetRed(color.get())),g=channel(PixelGetGreen(color.get())),b=channel(PixelGetBlue(color.get()));
    for(int i=0;i<w*h;i++){
        rgba[4*i]=r; rgba[4*i+1]=g; rgba[4*i+2]=b;
        rgba[4*i+3]=channel(alpha*pixels[(i/w)*stride+i%w]/255.0);
    }
    auto layer=makeImage();
    check(MagickConstituteImage(layer.get(),w,h,"RGBA",CharPixel,rgba.data()),"文字合成失敗");
    if(MagickGetImageColorspace(im)!=sRGBColorspace)
        check(MagickTransformImageColorspace(im,sRGBColorspace),"RGB色空間への変換失敗");
    return overlay(im,layer.get(),x,y);
}
static Value strip(int,Args a){
    check(MagickStripImage(images.get(a[0]).get()),"メタデータ削除失敗");
    return hajimu_bool(true);
}
static Value gray(int,Args a){
    check(MagickTransformImageColorspace(images.get(a[0]).get(),GRAYColorspace),"グレー変換失敗");
    return hajimu_bool(true);
}
static Value convertColor(int,Args a){
    string name=str(a[1]);
    for(char& c:name) c=char(tolower((unsigned char)c));
    ColorspaceType space;
    if(name=="gray") space=GRAYColorspace;
    else if(name=="srgb") space=sRGBColorspace;
    else if(name=="linear-rgb") space=RGBColorspace;
    else throw runtime_error("gray / srgb / linear-rgb を指定してください");
    auto im=images.get(a[0]).get();
    check(MagickTransformImageColorspace(im,space),"色空間変換失敗");
    return hajimu_bool(true);
}
template<bool edge> static Value filterGray(int,Args a){
    double level=edge?num(a[1]):integer(a[1],0,255);
    if(edge) check(level>0 && level<=10,"輪郭半径は0より大きく10以下です");
    auto out=copyImage(a[0]);
    auto im=out.get();
    check(MagickTransformImageColorspace(im,GRAYColorspace),"グレー変換失敗");
    if(edge) check(MagickEdgeImage(im,level),"輪郭抽出失敗");
    else check(MagickThresholdImage(im,level*QuantumRange/255.0),"二値化失敗");
    images.get(a[0])=std::move(out);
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
template<bool memory> static Value save(int argc,Args a){
    string path=str(a[1]),ext=path;
    if(!memory){
        auto dot=path.find_last_of('.');
        check(dot!=string::npos,"拡張子が必要です");
        ext=path.substr(dot+1);
    }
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
    if(memory) return byteVector(data.get(),n);
    replaceFile(path,data.get(),n);
    return hajimu_bool(true);
}
enum class Shape {Line,Rect,Circle};
template<Shape shape,bool fill=false> static Value draw(int argc,Args a){
    auto im=images.get(a[0]).get();
    int w=int(MagickGetImageWidth(im)),h=int(MagickGetImageHeight(im));
    int x=integer(a[1],0,w-1),y=integer(a[2],0,h-1);
    int stroke=fill?0:integer(a[argc-1],1,256);
    shared_ptr<PixelWand> color(NewPixelWand(),DestroyPixelWand);
    shared_ptr<PixelWand> none(NewPixelWand(),DestroyPixelWand);
    check(PixelSetColor(color.get(),str(a[argc-(fill?1:2)]).c_str()) &&
          PixelSetColor(none.get(),"none"),"色が不正です");
    shared_ptr<DrawingWand> pen(NewDrawingWand(),DestroyDrawingWand);
    DrawSetFillColor(pen.get(),fill?color.get():none.get());
    DrawSetStrokeColor(pen.get(),fill?none.get():color.get());
    DrawSetStrokeWidth(pen.get(),stroke);
    if(shape==Shape::Circle){
        int r=integer(a[3],1,min({x,y,w-1-x,h-1-y}));
        DrawCircle(pen.get(),x,y,x+r,y);
    }else if(shape==Shape::Line){
        DrawLine(pen.get(),x,y,integer(a[3],0,w-1),integer(a[4],0,h-1));
    }else{
        DrawRectangle(pen.get(),x,y,x+integer(a[3],1,w-x)-1,y+integer(a[4],1,h-y)-1);
    }
    if(MagickGetImageColorspace(im)!=sRGBColorspace)
        check(MagickTransformImageColorspace(im,sRGBColorspace),"RGB色空間への変換失敗");
    check(MagickDrawImage(im,pen.get()),"描画失敗");
    return hajimu_bool(true);
}
static Value closeImage(int,Args a){return images.close(a[0]);}
#include "rgba_region.hpp"
#include "dpi.hpp"
#include "system_v2.hpp"
#include "thumbnail.hpp"
#define MAPI(j,e,f,n) API(j,e,thumbnails::mutate<f>,n)
PLUGIN("hajimu_image",API("RGBA共有画像作成","from_rgba_buffer",shared_rgba::import_image,2),
    API("サムネイルRGBA","thumbnail_rgba",thumbnails::rgba,3),
    API("サムネイル共有バッファ","thumbnail_buffer",thumbnails::owned_buffer,4),
    API("サムネイル統計","thumbnail_stats",thumbnails::stats,0),
    API("サムネイル解放","thumbnail_clear",thumbnails::clear,0),
    API("解像度DPI","get_dpi",dpi::get,1),MAPI("解像度DPI設定","set_dpi",dpi::set,3),API("RGBA領域読込","read_rgba_region",rgba_region::read,7),
    MAPI("RGBA領域更新","write_rgba_region",rgba_region::write,8),
    MAPI("二値化","threshold",filterGray<false>,2),MAPI("輪郭抽出","edge",filterGray<true>,2),
    MAPI("色空間変換","convert_color",convertColor,2),
    MAPI("文字描画","draw_text",drawText,6),MAPI("任意回転","rotate_free",rotateFree,3),
    MAPI("直線","line",draw<Shape::Line>,7),
    MAPI("矩形","rectangle",draw<Shape::Rect>,7),
    MAPI("塗り矩形","fill_rectangle",(draw<Shape::Rect,true>),6),
    MAPI("円","circle",draw<Shape::Circle>,6),
    MAPI("塗り円","fill_circle",(draw<Shape::Circle,true>),5),
    API("作成","create",create,3),API("読込","load",loadImage,1),API("サイズ","size",dimensions,1),
    API("配列読込","load_bytes",loadBytes,1),API("配列保存","encode",save<true>,2),
    API("品質配列保存","encode_quality",save<true>,3),
    API("画素配列","to_rgba",toRGBA,1),API("画素配列作成","from_rgba",fromRGBA,3),
    MAPI("拡縮","resize",resizeImage,3),API("保存","save",save<false>,2),MAPI("閉じる","close",closeImage,1),
    API("品質保存","save_quality",save<false>,3),API("複製","clone",duplicate,1),MAPI("縮小","fit",fit,3),
    MAPI("切抜","crop",crop,5),MAPI("回転","rotate",rotateImage,2),MAPI("合成","composite",composite,4),
    MAPI("左右反転","flop",mirror<true>,1),MAPI("上下反転","flip",mirror<false>,1),
    MAPI("向き補正","auto_orient",orient,1),MAPI("明度調整","adjust",adjust,3),
    MAPI("付加情報削除","strip",strip,1),
    MAPI("グレー","grayscale",gray,1),MAPI("ぼかし","blur",blur,2),
    API("画素","pixel",pixel<false>,3),MAPI("画素設定","set_pixel",pixel<true>,4))
