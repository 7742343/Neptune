#include "display_runtime.hpp"
namespace D=neptune::display;
extern "C" __declspec(dllexport) std::uint64_t display_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e){
    switch(mode){
    case 0:return static_cast<std::uint32_t>(D::append(*reinterpret_cast<D::State*>(a),reinterpret_cast<HMONITOR>(b),*reinterpret_cast<const RECT*>(c),*reinterpret_cast<const D::System*>(d),*reinterpret_cast<const neptune::font::RasterMemory*>(e)));
    case 1:return static_cast<std::uint32_t>(D::compare(*reinterpret_cast<const D::Monitor*>(a),*reinterpret_cast<const D::Monitor*>(b)));
    case 2:D::stop(*reinterpret_cast<D::Producer*>(a),*reinterpret_cast<const D::ThreadSystem*>(b));return 0;
    case 3:return D::enumerate(*reinterpret_cast<D::State*>(a),*reinterpret_cast<const D::System*>(b),*reinterpret_cast<const neptune::font::RasterMemory*>(c));
    default:return ~0ULL;
    }
}
