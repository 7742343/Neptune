#include "font_lifetime.hpp"
#include "../resource_core/texture_lifetime.hpp"
namespace F=neptune::font;
extern "C" __declspec(dllexport) std::uint64_t lifetime_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,const F::RasterMemory* memory){
    switch(mode){
    case 0:return static_cast<std::uint32_t>(F::create_raster(*reinterpret_cast<F::RasterContext**>(a),reinterpret_cast<const std::uint8_t*>(b),static_cast<std::uint32_t>(c),*memory));
    case 1:F::release_raster(*reinterpret_cast<F::RasterContext**>(a),*memory);return 0;
    case 2:F::create_groups(*reinterpret_cast<F::FontGroup**>(a),*memory);return 0;
    case 3:F::release_groups(*reinterpret_cast<F::FontGroup**>(a),*memory);return 0;
    case 4:neptune::resource_core::release_texture_slots(*reinterpret_cast<neptune::resource_core::TextureSlot**>(a),*memory);return 0;
    case 5:neptune::resource_core::create_texture_slots(*reinterpret_cast<neptune::resource_core::TextureSlot**>(a),*memory);return 0;
    default:return ~0ULL;
    }
}
