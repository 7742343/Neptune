// Integration test only: real Win32 heap + complete font pipeline + real D3D11
// WARP upload/readback. Not the reconstructed application's entry point.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "font_cache.hpp"
#include "../resource_core/atlas_d3d11.hpp"
#include <windows.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace F=neptune::font;
namespace R=neptune::resource_core;
namespace {
unsigned checks=0;
void check(bool yes,const char* reason){++checks;if(!yes)throw std::runtime_error(reason);}
void hr(HRESULT v,const char* reason){check(SUCCEEDED(v),reason);}
template<class T>struct Com {T* p=nullptr;~Com(){if(p)p->Release();}};
struct Heap {
    std::map<void*,std::size_t> active;std::size_t allocations=0,releases=0;
    static void* allocate(void* ctx,std::size_t n){auto& self=*static_cast<Heap*>(ctx);void* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)throw std::bad_alloc();std::memset(p,0xa5,n);self.active.emplace(p,n);++self.allocations;return p;}
    static void release(void* ctx,void* p){if(!p)return;auto& self=*static_cast<Heap*>(ctx);check(self.active.erase(p)==1,"Foreign or duplicate heap release");check(HeapFree(GetProcessHeap(),0,p)!=0,"HeapFree");++self.releases;}
    static void fail(void*,const char* reason){throw std::runtime_error(reason);}
    F::RasterMemory api(){return {this,allocate,release,fail};}
    ~Heap(){for(auto entry:active)HeapFree(GetProcessHeap(),0,entry.first);}
};
struct Policy final:R::FailurePolicy{void fail(const R::Failure&) override{throw std::runtime_error("Atlas failure");}};
struct Recorded {unsigned x,y,w,h,pitch;std::vector<std::uint8_t> pixels;};
struct RecordingAtlas final:R::AtlasBackend{
    R::D3D11Atlas& real;std::vector<Recorded> records;
    explicit RecordingAtlas(R::D3D11Atlas& a):real(a){}
    R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return real.reserve(w,h);}
    void upload(const R::RgbaUpload& r) override{real.upload(r);records.push_back({r.position.x,r.position.y,r.width,r.height,r.row_pitch,std::vector<std::uint8_t>(r.rgba,r.rgba+std::size_t(r.height)*r.row_pitch)});}
};
std::uint16_t be16(const std::vector<std::uint8_t>& b,std::size_t o){return static_cast<std::uint16_t>((unsigned(b.at(o))<<8)|b.at(o+1));}
std::uint32_t be32(const std::vector<std::uint8_t>& b,std::size_t o){return (std::uint32_t(be16(b,o))<<16)|be16(b,o+2);}
F::Header test_header(const std::vector<std::uint8_t>& b){
    std::map<std::string,std::uint32_t> tables;
    for(unsigned i=0;i<be16(b,4);++i){const auto o=12+i*16;tables[std::string(reinterpret_cast<const char*>(b.data()+o),4)]=be32(b,o+8);}
    return {b.data(),0,static_cast<std::uint32_t>(b.size()),tables.at("cmap"),tables.at("head"),tables.at("hhea"),tables.at("hmtx"),tables.at("glyf"),tables.at("loca"),be16(b,tables.at("head")+18),be16(b,tables.at("head")+50),be16(b,tables.at("hhea")+34),0};
}
}
int main(int argc,char** argv){
    try{
        check(argc==2,"Usage: font_cache_gpu_probe original-font.ttf");
        std::ifstream file(argv[1],std::ios::binary);check(bool(file),"Font input");
        std::vector<std::uint8_t> font((std::istreambuf_iterator<char>(file)),{});check(font.size()==9268740,"Original font size");
        Com<ID3D11Device> device;Com<ID3D11DeviceContext> immediate;D3D_FEATURE_LEVEL level;
        hr(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device.p,&level,&immediate.p),"D3D11 WARP device");
        Policy policy;R::D3D11Atlas atlas(policy);hr(atlas.initialize(device.p,immediate.p),"Font atlas initialize");RecordingAtlas record(atlas);
        Heap heap;auto memory=heap.api();F::RasterContext raster{};raster.header=test_header(font);
        auto alloc=[&](std::size_t n){return memory.allocate(memory.user,n);};
        raster.point_capacity=0x200;raster.curve_capacity=0x2aa;raster.edge_capacity=0x400;raster.coverage_capacity=0x3000;
        raster.points=static_cast<F::Point*>(alloc(0x2000));raster.curves=static_cast<F::Curve*>(alloc(0xffc));raster.edges=static_cast<F::Edge*>(alloc(0x1000));raster.coverage=static_cast<F::Coverage*>(alloc(0x30000));raster.scratch=static_cast<std::uint8_t*>(alloc(0x20000));
        const auto scratch_start=raster.scratch;auto* groups=static_cast<F::FontGroup*>(alloc(512*96));std::memset(groups,0,512*96);
        std::uint32_t staging[1024]{};F::FontCache cache{groups,&raster,staging,memory,&record};
        const char16_t* text=u"Neptune 原界面 中文字体 龙 123 Ω ()";
        unsigned glyph_lookups=0;
        for(float size:{12.0f,18.0f,24.0f,32.0f}){
            float height=0;const auto width=F::measure_text(cache,size,text,0,&height,false);check(width>0 && height>0,"Cold text measure");
            auto* group=F::find_group(cache,size,true);check(group!=nullptr,"Created font group");
            for(auto p=text;*p;++p){auto* slot=F::find_glyph(cache,*group,*p,true,false);++glyph_lookups;check(slot && slot->ready,"Glyph rendering");check(slot->empty || (slot->normal_uploaded && slot->outline_uploaded),"Both glyph styles uploaded");}
            const auto allocations=heap.allocations,uploads=record.records.size();float warm_height=0;
            check(F::measure_text(cache,size,text,0,&warm_height,true)==width && warm_height==height,"Warm lookup measurement");
            check(heap.allocations==allocations && record.records.size()==uploads,"Warm lookup must not allocate/upload");
        }
        const auto allocations=heap.allocations,uploads=record.records.size();float fallback_height=0;
        check(F::measure_text(cache,19.75f,u"abc",3,&fallback_height,true)==59.25f && fallback_height==20.0f,"Lookup-only fallback");
        check(heap.allocations==allocations && record.records.size()==uploads,"Missing lookup must not create");
        check(raster.scratch==scratch_start,"Scratch stack restored");check(!record.records.empty(),"Actual glyph uploads observed");
        D3D11_TEXTURE2D_DESC desc{};atlas.texture()->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        Com<ID3D11Texture2D> readback;hr(device.p->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");immediate.p->CopyResource(readback.p,atlas.texture());
        D3D11_MAPPED_SUBRESOURCE mapped{};hr(immediate.p->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Map font atlas");std::size_t bytes=0;
        for(const auto& r:record.records){for(unsigned y=0;y<r.h;++y){const auto* actual=static_cast<const std::uint8_t*>(mapped.pData)+(r.y+y)*mapped.RowPitch+r.x*4;check(std::memcmp(actual,r.pixels.data()+y*r.pitch,r.w*4)==0,"Glyph GPU readback mismatch");bytes+=r.w*4;}}
        immediate.p->Unmap(readback.p,0);
        for(unsigned i=0;i<512;++i){if(groups[i].occupied){memory.release(memory.user,groups[i].glyphs);memory.release(memory.user,groups[i].bitmap);}}
        memory.release(memory.user,groups);memory.release(memory.user,raster.points);memory.release(memory.user,raster.curves);memory.release(memory.user,raster.edges);memory.release(memory.user,raster.coverage);memory.release(memory.user,raster.scratch);
        check(heap.active.empty() && heap.allocations==heap.releases,"Test-owned allocations released");
        std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"glyph_lookups\":"<<glyph_lookups<<",\"uploads\":"<<record.records.size()<<",\"gpu_readback_bytes\":"<<bytes<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"driver\":\"D3D11_WARP\",\"whole_application\":false,\"physical_gpu\":false}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
