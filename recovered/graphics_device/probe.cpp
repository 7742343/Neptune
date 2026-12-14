#include "graphics_device.hpp"
#include <cstring>
#include <stdexcept>
namespace G=neptune::graphics;namespace R=neptune::resource_core;
namespace {struct Fail final:R::FailurePolicy{void fail(const R::Failure&) override{throw std::runtime_error("Unexpected atlas allocation in device differential probe");}};}
extern "C" __declspec(dllexport) std::uint64_t device_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f){
    if(mode==0)return G::ensure_buffers(*reinterpret_cast<G::State*>(a),*reinterpret_cast<neptune::geometry::Buffers*>(b));
    if(mode==1){Fail fail;R::BitmapAtlasAllocator allocator(fail,*reinterpret_cast<R::BitmapAtlasAllocator::Words*>(c));G::release(*reinterpret_cast<G::State*>(a),*reinterpret_cast<neptune::geometry::Buffers*>(b),allocator,*reinterpret_cast<neptune::font::RasterMemory*>(d));std::memcpy(reinterpret_cast<void*>(c),allocator.raw_bytes().data,allocator.byte_size);return 0;}
    if(mode==2)return G::initialize_pipeline(*reinterpret_cast<G::State*>(a),reinterpret_cast<HWND>(b),*reinterpret_cast<RECT*>(c),*reinterpret_cast<G::ShaderCode*>(d),*reinterpret_cast<G::SystemApi*>(e));
    if(mode==3){G::make_arc_tables(*reinterpret_cast<G::ArcTables*>(a));return 0;}
    if(mode==4){G::submit(*reinterpret_cast<G::State*>(a),*reinterpret_cast<neptune::geometry::Buffers*>(b),{bool(c&1),bool(c&2),bool(c&4)});return 0;}
    (void)f;return ~0ULL;
}
