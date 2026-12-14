#include "draw_reader.hpp"
#include "../resource_core/atlas_cpu.hpp"
#include <cstring>
namespace D=neptune::draw;namespace G=neptune::geometry;namespace F=neptune::font;namespace R=neptune::resource_core;
namespace {
using Upload=void(*)(void*,unsigned,unsigned,unsigned,unsigned,const std::uint8_t*,unsigned);
using ErrorCallback=void(*)(void*,std::uint32_t,std::uint32_t);
struct Inputs {F::FontGroup* groups;F::RasterContext* font;std::uint32_t* staging;R::BitmapAtlasAllocator::Words* words;Upload upload;void* user;std::uint64_t lookup_only;};
struct ResourceErrors final:R::FailurePolicy {void fail(const R::Failure&) override{throw 7;}};
struct Atlas final:R::AtlasBackend {
    Inputs& input;ResourceErrors errors;R::BitmapAtlasAllocator allocator;
    explicit Atlas(Inputs& in):input(in),allocator(errors,*in.words){}
    ~Atlas(){*input.words=allocator.words();}
    R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return allocator.reserve(w,h);}
    void upload(const R::RgbaUpload& x) override{input.upload(input.user,x.position.x,x.position.y,x.width,x.height,x.rgba,x.row_pitch);}
};
struct ErrorContext {ErrorCallback callback;void* user;};
void draw_error(void* data,G::DrawFailureKind kind,std::uint32_t value){auto& c=*static_cast<ErrorContext*>(data);c.callback(c.user,static_cast<std::uint32_t>(kind),value);throw 7;}
void fail(void*,const char*){throw 7;}
}
extern "C" std::uint64_t badge_probe(unsigned,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,const F::RasterMemory*);
extern "C" __declspec(dllexport) std::uint64_t reader_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    if(mode<61)return badge_probe(mode,a,b,c,d,e,memory);
    const auto* inputs=reinterpret_cast<const std::uint8_t*>(e);auto& cache_in=*reinterpret_cast<Inputs*>(e);
    Atlas atlas(cache_in);F::RasterMemory m=*memory;m.fail_fast=fail;
    F::FontCache cache{cache_in.groups,cache_in.font,cache_in.staging,m,&atlas};
    auto& geometry=**reinterpret_cast<G::Buffers* const*>(inputs+56);auto& scratch=**reinterpret_cast<G::TextScratch* const*>(inputs+64);
    auto& lines=**reinterpret_cast<G::LineTextures* const*>(inputs+96);
    const auto* table=*reinterpret_cast<const std::uint8_t* const*>(inputs+104);
    const float scale=*reinterpret_cast<const float*>(inputs+112);
    ErrorContext context{*reinterpret_cast<ErrorCallback const*>(inputs+120),*reinterpret_cast<void* const*>(inputs+128)};
    const G::DrawFailures failures{&context,draw_error};ResourceErrors resource_errors;R::TextureIndex textures(resource_errors);
    std::memcpy(const_cast<R::TextureSlot*>(textures.slots().data()),table,R::TextureIndex::byte_size);
    D::RenderContext render{geometry,cache,scratch,lines,textures,failures,scale};
    try{D::render_latest(*reinterpret_cast<std::array<D::Frame,3>*>(a),render);}
    catch(int){return 0x8000000000000007ULL;}
    return 0;
}
