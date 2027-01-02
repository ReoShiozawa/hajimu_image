#pragma once
#include <list>
namespace thumbnails {
constexpr size_t capacity=16u*1024u*1024u;
constexpr size_t entry_limit=64;
struct Entry {
    int source,maxw,maxh;
    size_t width,height;
    vector<unsigned char> pixels;
};
static list<Entry> cache; // 先頭が最新。キャッシュは画像本体と別で、決して直接変更しない。
static size_t used=0;
static uint64_t hits=0,misses=0;
static void forget(int source) {
    for(auto it=cache.begin();it!=cache.end();) {
        if(it->source==source){used-=it->pixels.size();it=cache.erase(it);}
        else ++it;
    }
}
template<Value(*F)(int,Args)> static Value mutate(int n,Args a) {
    int id=integer(a[0]);images.get(a[0]); // 既に閉じたIDは無効
    // 処理失敗時にも既存ライブラリが一部変更している可能性を排除する。
    forget(id);
    return F(n,a);
}
static Entry& get(const Value& image,const Value& maxWidth,const Value& maxHeight) {
    int id=integer(image),mw=integer(maxWidth,1,1024),mh=integer(maxHeight,1,1024);
    images.get(image);
    for(auto it=cache.begin();it!=cache.end();++it) {
        if(it->source==id&&it->maxw==mw&&it->maxh==mh) {
            ++hits;cache.splice(cache.begin(),cache,it);return cache.front();
        }
    }
    ++misses;
    auto clone=copyImage(image);auto* im=clone.get();
    if(MagickGetImageColorspace(im)!=sRGBColorspace)
        check(MagickTransformImageColorspace(im,sRGBColorspace),"サムネイル色空間変換失敗");
    double w=MagickGetImageWidth(im),h=MagickGetImageHeight(im);
    double scale=min({1.0,mw/w,mh/h});
    if(scale<1)
        check(resizeWand(im,max(1L,lround(w*scale)),max(1L,lround(h*scale))),"サムネイル縮小失敗");
    size_t width=MagickGetImageWidth(im),height=MagickGetImageHeight(im);
    check(width>0&&height>0&&width<=size_t(mw)&&height<=size_t(mh),"サムネイル寸法が不正です");
    Entry next{id,mw,mh,width,height,vector<unsigned char>(width*height*4)};
    check(MagickExportImagePixels(im,0,0,width,height,"RGBA",CharPixel,next.pixels.data()),"サムネイルRGBA取得失敗");
    while(!cache.empty()&&(next.pixels.size()>capacity-used||cache.size()>=entry_limit)) {
        used-=cache.back().pixels.size();cache.pop_back();
    }
    cache.push_front(std::move(next));used+=cache.front().pixels.size();
    return cache.front();
}
static Value rgba(int,Args a) {
    auto& t=get(a[0],a[1],a[2]);return byteVector(t.pixels.data(),t.pixels.size());
}
static Value owned_buffer(int,Args a) {
    shared_rgba::Provider p(a[0]);auto& t=get(a[1],a[2],a[3]);
    return hajimu_number(p.publish(t.pixels,t.width,t.height));
}
static Value stats(int,Args) {
    auto result=hajimu_array();
    for(double n:{double(cache.size()),double(used),double(hits),double(misses)})
        hajimu_array_push(&result,hajimu_number(n));
    return result;
}
static Value clear(int,Args) {
    cache.clear();used=0;hits=misses=0;return hajimu_bool(true);
}
}
