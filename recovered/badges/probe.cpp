#include "badges.hpp"
#include <cstring>
namespace G=neptune::geometry;namespace F=neptune::font;namespace R=neptune::resource_core;
namespace {
float number(std::uint64_t n){std::uint32_t bits=static_cast<std::uint32_t>(n);float f;std::memcpy(&f,&bits,4);return f;}
void fail(void*,const char*){throw 7;}
using ErrorCallback=void(*)(void*,std::uint32_t,std::uint32_t);
struct ErrorContext {ErrorCallback callback;void* user;};
void draw_error(void* data,G::DrawFailureKind kind,std::uint32_t value){auto& c=*static_cast<ErrorContext*>(data);c.callback(c.user,static_cast<std::uint32_t>(kind),value);throw 7;}
struct ResourceErrors final:R::FailurePolicy {void fail(const R::Failure&) override{throw 7;}};
}
extern "C" std::uint64_t circle_probe(unsigned,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,const F::RasterMemory*);
extern "C" __declspec(dllexport) std::uint64_t badge_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    if(mode<59)return circle_probe(mode,a,b,c,d,e,memory);
    if(mode==60){float f=G::pixel_floor(number(a));std::uint32_t bits;std::memcpy(&bits,&f,4);return bits;}
    const auto* inputs=reinterpret_cast<const std::uint8_t*>(e);
    auto& geometry=**reinterpret_cast<G::Buffers* const*>(inputs+56);
    const auto* table=*reinterpret_cast<const std::uint8_t* const*>(inputs+104);
    const float scale=*reinterpret_cast<const float*>(inputs+112),size=*reinterpret_cast<const float*>(inputs+88);
    ErrorContext context{*reinterpret_cast<ErrorCallback const*>(inputs+120),*reinterpret_cast<void* const*>(inputs+128)};
    ResourceErrors resource_errors;R::TextureIndex textures(resource_errors);
    // Test-only import into the genuine recovered index; lookup is not mocked.
    std::memcpy(const_cast<R::TextureSlot*>(textures.slots().data()),table,R::TextureIndex::byte_size);
    const G::DrawFailures failures{&context,draw_error};F::RasterMemory m=*memory;m.fail_fast=fail;
    try{G::numeric_badge(geometry,m,textures,failures,scale,*reinterpret_cast<const G::Point*>(a),number(b),static_cast<std::uint32_t>(c),static_cast<std::uint32_t>(d),size);}
    catch(int){return 0x8000000000000007ULL;}
    return 0;
}
