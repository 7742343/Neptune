#include "frame_window.hpp"
#include <cstring>
namespace F=neptune::frame;
namespace {float value(std::uint64_t bits){std::uint32_t b=static_cast<std::uint32_t>(bits);float f;std::memcpy(&f,&b,4);return f;}std::uint32_t bits(float f){std::uint32_t b;std::memcpy(&b,&f,4);return b;}}
extern "C" __declspec(dllexport) std::uint64_t frame_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f){
    switch(mode){
    case 0:return F::performance_ticks(static_cast<std::int64_t>(a),static_cast<std::int64_t>(b));
    case 1:F::animate_palette(*reinterpret_cast<F::PaletteState*>(a),static_cast<std::int64_t>(b),reinterpret_cast<std::uint32_t*>(c));return 0;
    case 2:F::begin(*reinterpret_cast<neptune::geometry::Buffers*>(a),*reinterpret_cast<F::FrameClock*>(b),*reinterpret_cast<F::CounterApi*>(c));return 0;
    case 3:return F::window_message(*reinterpret_cast<F::WindowState*>(a),*reinterpret_cast<F::WindowApi*>(b),c,static_cast<std::uint32_t>(d),e,static_cast<std::intptr_t>(f));
    case 4:return bits(F::ceiling(value(a)));
    case 5:return bits(F::floor(value(a)));
    case 6:F::initialize_fps(*reinterpret_cast<F::FpsCounter*>(a));return 0;
    case 7:F::end(*reinterpret_cast<F::FpsCounter*>(a),static_cast<std::int64_t>(b),*reinterpret_cast<F::CounterApi*>(c));return 0;
    default:return ~0ULL;
    }
}
