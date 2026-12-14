#include "texture_lifetime.hpp"
#include <cstring>
namespace neptune::resource_core {
void create_texture_slots(TextureSlot*& owner,const font::RasterMemory& memory){owner=static_cast<TextureSlot*>(memory.allocate(memory.user,0x7000));std::memset(owner,0,0x7000);}
void release_texture_slots(TextureSlot*& owner,const font::RasterMemory& memory){if(owner){memory.release(memory.user,owner);owner=nullptr;}}
}
