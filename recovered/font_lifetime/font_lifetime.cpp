#include "font_lifetime.hpp"
#include <cstring>
namespace neptune::font {
int create_raster(RasterContext*& owner,const std::uint8_t* bytes,std::uint32_t size,const RasterMemory& memory){
    owner=static_cast<RasterContext*>(memory.allocate(memory.user,0x68));
    owner->header.data=bytes;owner->header.byte_size=size;
    owner->points=static_cast<Point*>(memory.allocate(memory.user,0x2000));
    owner->curves=static_cast<Curve*>(memory.allocate(memory.user,0xffc));
    owner->edges=static_cast<Edge*>(memory.allocate(memory.user,0x1000));
    owner->coverage=static_cast<Coverage*>(memory.allocate(memory.user,0x30000));
    owner->point_capacity=0x200;owner->curve_capacity=0x2aa;owner->edge_capacity=0x400;owner->coverage_capacity=0x3000;
    owner->scratch=static_cast<std::uint8_t*>(memory.allocate(memory.user,0x20000));
    return startup_core::initialize_sfnt(owner->header,0);
}
void release_raster(RasterContext*& owner,const RasterMemory& memory){
    if(owner){memory.release(memory.user,owner->points);memory.release(memory.user,owner->curves);memory.release(memory.user,owner->edges);memory.release(memory.user,owner->coverage);memory.release(memory.user,owner->scratch);memory.release(memory.user,owner);owner=nullptr;}
}
void create_groups(FontGroup*& owner,const RasterMemory& memory){owner=static_cast<FontGroup*>(memory.allocate(memory.user,0xc000));std::memset(owner,0,0xc000);}
void release_groups(FontGroup*& owner,const RasterMemory& memory){
    if(owner){
        for(unsigned n=0;n<512;++n){auto& group=owner[n];if(group.occupied){if(group.glyphs){memory.release(memory.user,group.glyphs);group.glyphs=nullptr;}if(group.bitmap){memory.release(memory.user,group.bitmap);group.bitmap=nullptr;}}}
        memory.release(memory.user,owner);owner=nullptr;
    }
}
void release_text_scratch(GlyphSlot**& owner,const RasterMemory& memory){if(owner){memory.release(memory.user,owner);owner=nullptr;}}
}
