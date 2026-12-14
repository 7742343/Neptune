#include "render_metrics.hpp"
#include <xmmintrin.h>
extern "C" __declspec(dllexport) int metrics_probe(unsigned mode,const neptune::render_metrics::Rectangle* rectangle,neptune::render_metrics::State* state,neptune::font::FontGroup* groups,unsigned csr){
    if(mode>2 || !state || (mode!=1 && !rectangle) || (mode!=0 && !groups))return -1;
    const unsigned previous=_mm_getcsr();_mm_setcsr(csr);
    if(mode!=1)neptune::render_metrics::dimensions(*state,*rectangle);
    // Test precondition: every requested group exists. There is no fabricated
    // find_group implementation: both source and original execute the lookup.
    if(mode!=0){neptune::font::FontCache cache{groups,nullptr,nullptr,{},nullptr};neptune::render_metrics::font_heights(*state,cache);}
    _mm_setcsr(previous);return 0;
}
