#pragma once
// 明示import済みのsystemだけから共有ABIを借りる。任意のパスからロードしない。
#include "hajimu_system_buffer_v2.h"
#include <limits>
#if defined(__APPLE__) || defined(__unix__)
#include <dlfcn.h>
#endif
namespace shared_rgba {
static constexpr uint64_t max_bytes=16u*1024u*1024u;
struct Provider {
#ifdef _WIN32
    HMODULE module=nullptr;
#else
    void* module=nullptr;
#endif
    HsbApiV2 api{};
    explicit Provider(const Value& value) {
        auto path=str(value);check(!path.empty()&&path.size()<4096,"systemのパスが不正です");
#ifdef _WIN32
        wchar_t wide[4096],full[4096];
        check(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path.c_str(),-1,wide,4096)>0,
              "systemのパスが不正です");
        DWORD n=GetFullPathNameW(wide,4096,full,nullptr);
        check(n>0&&n<4096&&GetModuleHandleExW(0,full,&module),"先にsystemを取り込んでください");
        auto query=reinterpret_cast<int(*)(uint32_t,size_t,HsbApiV2*)>(
            GetProcAddress(module,"hajimu_system_buffer_api_v2"));
#elif defined(RTLD_NOLOAD)
        unique_ptr<char,decltype(&free)> full(realpath(path.c_str(),nullptr),free);
        check(bool(full),"systemのパスが不正です");
        module=dlopen(full.get(),RTLD_NOLOAD|RTLD_LAZY|RTLD_LOCAL);
        check(module,"先にsystemを取り込んでください");
        auto query=reinterpret_cast<int(*)(uint32_t,size_t,HsbApiV2*)>(dlsym(module,"hajimu_system_buffer_api_v2"));
#else
        int(*query)(uint32_t,size_t,HsbApiV2*)=nullptr;
#endif
        if(!query || query(HSB_V2,sizeof(api),&api)!=1 || api.abi_version!=HSB_V2 ||
           api.struct_size<sizeof(api)||!api.max_batch||!api.acquire_many||!api.release_many||
           !api.publish_copy||!api.close_handle) {
            release();check(false,"system共有ABI v2 がありません");
        }
    }
    Provider(const Provider&)=delete;
    void release() noexcept {
#ifdef _WIN32
        if(module)FreeLibrary(module);
#elif defined(RTLD_NOLOAD)
        if(module)dlclose(module);
#endif
        module=nullptr;
    }
    ~Provider(){release();}
    uint64_t publish(const vector<unsigned char>& data,size_t w,size_t h) {
        check(w&&h&&w<=4096&&h<=4096&&data.size()==w*h*4&&data.size()<=max_bytes,
              "共有RGBAのサイズ上限です");
        HsbLayout layout{};layout.dtype=HSB_U8;layout.endian=HSB_LITTLE;layout.rank=3;
        layout.shape[0]=h;layout.shape[1]=w;layout.shape[2]=4;
        uint64_t handle=0;check(api.publish_copy(&layout,data.data(),data.size(),&handle)==HSB_OK,
                               "共有RGBAの作成に失敗しました");
        if(!handle||handle>9007199254740991ULL) {
            if(handle)api.close_handle(handle);
            check(false,"無効な共有ID");
        }
        return handle;
    }
};
struct Lease {
    Provider& provider;
    HsbRead read{};
    explicit Lease(Provider& p,const Value& value):provider(p) {
        double number=num(value);
        check(number>=1&&number<=9007199254740991.0&&trunc(number)==number,"共有IDが不正です");
        uint64_t id=static_cast<uint64_t>(number);
        check(provider.api.acquire_many(&id,1,&read)==HSB_OK,"共有RGBAを取得できません");
    }
    Lease(const Lease&)=delete;
    ~Lease(){if(read.view.token) provider.api.release_many(&read.view.token,1);}
    void close() {
        check(provider.api.release_many(&read.view.token,1)==HSB_OK,"共有RGBAの解放に失敗しました");
        read.view.token=0;
    }
    void validate() {
        const auto& v=read.view;
        check(v.abi_version==HAJIMU_SYSTEM_BUFFER_ABI&&v.struct_size==sizeof(v)&&v.data&&v.token&&
              v.dtype==HSB_U8&&v.rank==3&&v.item_bytes==1&&v.stride_bytes==1&&
              (v.endian==HSB_LITTLE||v.endian==HSB_BIG)&&
              v.shape[0]>=1&&v.shape[0]<=4096&&v.shape[1]>=1&&v.shape[1]<=4096&&v.shape[2]==4&&
              v.axis_stride_bytes[2]==1&&v.axis_stride_bytes[1]==4&&v.axis_stride_bytes[0]==v.shape[1]*4&&
              v.elements==v.shape[0]*v.shape[1]*4&&v.elements<=max_bytes,"密なU8[h,w,4] RGBAが必要です");
    }
};
static Value import_image(int,Args a) {
    Provider p(a[0]); Lease lease(p,a[1]);lease.validate();
    const auto& v=lease.read.view;
    auto im=makeImage();
    check(MagickConstituteImage(im.get(),v.shape[1],v.shape[0],"RGBA",CharPixel,v.data),"RGBA変換失敗");
    check(MagickGetImageColorspace(im.get())==sRGBColorspace,"RGBAはsRGBとして取り込む必要があります");
    lease.close();
    return images.add(im);
}
}
