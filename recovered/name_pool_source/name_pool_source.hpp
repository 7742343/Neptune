#pragma once
#include "../pointer_transform/pointer_transform.hpp"
namespace neptune::name_pool_source {
using Reader=pointer_transform::Reader;
using Image=pointer_transform::ImageIdentity;
using Decoder=pointer_transform::Binding;
enum class Error:unsigned {ok,binding,identity,anchor,gate,decoder,inverse,read,changed,pointer,count,name,budget};
struct Status {Error error=Error::ok;std::uint64_t address=0;explicit operator bool()const noexcept{return error==Error::ok;}};
struct Root {
    std::uint64_t address=0,ciphertext=0,container=0,first=0,second=0;
    std::uint32_t count=0,map_id=0;
    std::array<char,64> name{};
};
struct WorldRoot {
    Root names{};
    std::uint64_t world=0,world_ciphertext=0;
    std::uint32_t raw_map_id=0;
};
struct CodeWindow {std::uint32_t rva,size;std::array<std::uint8_t,32> sha256;};
struct Profile {
    std::uint32_t image_size,timestamp;std::array<std::uint8_t,32> headers;
    std::array<CodeWindow,2> code;
    std::array<std::uint32_t,4> gates;
    std::uint32_t global;
};
const Profile& current_profile()noexcept;
// Pure local source reconstructed from the supplied matching-version
// name_root_recovery. Requires current full virtual reads and a decoder from
// the SAME guarded target. Rechecks all source bytes before publishing.
// Does not execute captured instructions, issue writes, authenticate or call
// a server. Root/name bytes are local business data, never telemetry.
Status locate_current(const Reader&,const Image&,const Decoder&,std::uint32_t map_id,Root&);
// One fresh current_business_material attempt: read/decode current world,
// obtain its map identifier, recover the matching name root, then reread all
// world/identifier/decoder inputs. No caller-supplied map id or ready flag.
Status locate_world_current(const Reader&,const Image&,const Decoder&,WorldRoot&);
namespace detail {
// Explicit profile input for isolated function differentials. Production
// startup calls locate_current, never substitutes hashes from a test image.
Status locate_profile(const Reader&,const Image&,const Decoder&,std::uint32_t,Root&,const Profile&);
Status locate_world_profile(const Reader&,const Image&,const Decoder&,WorldRoot&,const Profile&);
}
}
