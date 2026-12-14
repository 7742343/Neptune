// Test-only ABI and COM upload observation. Atlas allocation is the real
// recovered allocator, not a model that always returns a successful rectangle.
#include "font_cache.hpp"
#include "../resource_core/atlas_cpu.hpp"
#include <cstring>
namespace F=neptune::font;
namespace R=neptune::resource_core;
using Upload=void(*)(void*,unsigned,unsigned,unsigned,unsigned,const std::uint8_t*,unsigned);
struct Inputs {F::FontGroup* groups;F::RasterContext* font;std::uint32_t* staging;R::BitmapAtlasAllocator::Words* words;Upload upload;void* user;std::uint64_t lookup_only;};
namespace {
void test_fail(void*,const char*){throw 7;}
struct Fail final:R::FailurePolicy {void fail(const R::Failure&) override{throw 7;}};
struct Atlas final:R::AtlasBackend {
    Inputs& in;Fail policy;R::BitmapAtlasAllocator allocator;
    explicit Atlas(Inputs& i):in(i),allocator(policy,*i.words){}
    ~Atlas(){*in.words=allocator.words();}
    R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return allocator.reserve(w,h);}
    void upload(const R::RgbaUpload& r) override{in.upload(in.user,r.position.x,r.position.y,r.width,r.height,r.rgba,r.row_pitch);}
};
float as_float(std::uint64_t x){const auto u=static_cast<std::uint32_t>(x);float v;std::memcpy(&v,&u,4);return v;}
std::uint64_t float_bits(float v){std::uint32_t u;std::memcpy(&u,&v,4);return u;}
}
extern "C" __declspec(dllexport) std::uint64_t cache_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    auto& in=*reinterpret_cast<Inputs*>(e);Atlas atlas(in);F::RasterMemory m=*memory;m.fail_fast=test_fail;F::FontCache cache{in.groups,in.font,in.staging,m,&atlas};
    try{switch(mode){
    case 21:return reinterpret_cast<std::uint64_t>(F::find_group(cache,as_float(a),b!=0));
    case 22:return reinterpret_cast<std::uint64_t>(F::find_glyph(cache,*reinterpret_cast<F::FontGroup*>(a),static_cast<std::uint32_t>(b),c!=0,d!=0));
    case 23:F::build_glyph(cache,*reinterpret_cast<F::FontGroup*>(a),*reinterpret_cast<F::GlyphSlot*>(b),static_cast<std::uint16_t>(c),d!=0);return 0;
    case 24:F::initialize_group(cache,*reinterpret_cast<F::FontGroup*>(a));return 0;
    case 25:return float_bits(F::measure_text(cache,as_float(a),reinterpret_cast<const char16_t*>(b),c,reinterpret_cast<float*>(d),in.lookup_only!=0));
    case 26:return F::measure_multiline(cache,reinterpret_cast<const char16_t*>(a),as_float(b),*reinterpret_cast<float*>(c));
    }}catch(int){return 0x8000000000000007ULL;}
    return ~0ULL;
}
