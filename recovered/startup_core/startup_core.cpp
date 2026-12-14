#include "startup_core.hpp"
#include "third_party/lzma/LzmaDec.h"
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace neptune::startup_core {
namespace {
std::uint32_t le32(const std::uint8_t* p) noexcept {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1])<<8) |
           (std::uint32_t(p[2])<<16) | (std::uint32_t(p[3])<<24);
}
std::uint64_t le64(const std::uint8_t* p) noexcept {
    return le32(p) | (std::uint64_t(le32(p+4))<<32);
}
void put32(std::uint8_t* p, std::uint32_t value) noexcept {
    for (unsigned n=0;n<4;++n) p[n]=static_cast<std::uint8_t>(value>>(8*n));
}
void put64(std::uint8_t* p, std::uint64_t value) noexcept {
    put32(p,static_cast<std::uint32_t>(value));
    put32(p+4,static_cast<std::uint32_t>(value>>32));
}
std::uint16_t be16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>((std::uint32_t(p[0])<<8)|p[1]);
}
std::uint32_t be32(const std::uint8_t* p) noexcept {
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
           (std::uint32_t(p[2])<<8)|p[3];
}
void* lzma_allocate(ISzAllocPtr, std::size_t size) { return std::malloc(size); }
void lzma_free(ISzAllocPtr, void* ptr) { std::free(ptr); }
const ISzAlloc allocator{lzma_allocate,lzma_free};
bool sfnt_magic(std::uint32_t magic) noexcept {
    // 0x31 really is accepted by the machine code, not ASCII "1.0".
    return magic==0x74727565u || magic==0x00010000u ||
           magic==0x31u || magic==0x4f54544fu;
}
bool inside(const FontHeader& c,std::uint64_t off,std::uint64_t bytes) noexcept {
    return c.data!=nullptr && off<=c.byte_size && bytes<=c.byte_size-off;
}
} // namespace

NlzmResult unpack_nlzm(ByteView input) {
    NlzmResult result;
    if (!input.data || input.size<=16 || input.size>0xffffffffu) return result;
    if (le32(input.data)!=0x4d5a4c4eu || (input.data[8]&0xfeu)!=0) return result;
    const std::uint32_t size=le32(input.data+4);
    if (size==0 || size>0x20000000u) return result;
    result.bytes.resize(size);
    SizeT out_size=size, in_size=input.size-16;
    ELzmaStatus status=LZMA_STATUS_NOT_SPECIFIED;
    result.decoder_result=LzmaDecode(result.bytes.data(),&out_size,input.data+16,
        &in_size,input.data+9,5,LZMA_FINISH_ANY,&status,&allocator);
    result.decoder_status=static_cast<int>(status);
    result.input_consumed=in_size;
    if (result.decoder_result!=SZ_OK || out_size!=size) {
        result.bytes.clear();
        return result;
    }
    if (input.data[8]&1u) {
        std::uint32_t state=0;
        undo_x86_filter(result.bytes.data(),result.bytes.size(),0,state);
    }
    result.ok=true;
    return result;
}

std::size_t undo_x86_filter(std::uint8_t* data,std::size_t size,
                           std::uint32_t pc,std::uint32_t& state) noexcept {
    if (size<5) return 0; // The original also leaves *state unchanged here.
    const std::size_t limit=size-4;
    std::size_t pos=0;
    std::uint32_t mask=state, word=0, value=0, relative=0, shift=0;
scan_with_state:
    if (pos>=limit) goto done;
    word=le32(data+pos)^0xe8e8e8e8u; pos+=4;
    if ((word&0xfeu)==0) { pos-=3; goto candidate_with_state; }
    mask>>=1;
    if ((word&0xfe00u)==0) { pos-=2; goto candidate_with_state; }
    mask>>=1;
    if ((word&0xfe0000u)==0) { --pos; goto candidate_with_state; }
    mask=0;
    if ((word&0xfe000000u)==0) goto candidate_without_state;
    goto scan_without_state;
candidate_with_state:
    if (mask==0) goto candidate_without_state;
    if (pos>limit) goto incomplete;
    if (mask>4 || mask==3) { mask>>=1; goto not_converted; }
    mask>>=1;
    if (((std::uint32_t(data[pos+mask])+1u)&0xfeu)==0) goto not_converted;
    value=le32(data+pos)+0x1000000u;
    if ((value&0xfe000000u)!=0) goto not_converted;
    shift=mask*8u;
    relative=static_cast<std::uint32_t>(pos)+pc+4u;
    value-=relative;
    if ((((value>>shift)+1u)&0xfeu)==0)
        value=(value^((0x100u<<shift)-1u))-relative;
    mask=0;
    put32(data+pos,(value&0x1ffffffu)-0x1000000u);
    pos+=4;
    goto scan_without_state;
candidate_without_state:
    if (pos>limit) goto incomplete;
    value=le32(data+pos)+0x1000000u;
    if ((value&0xfe000000u)!=0) goto not_converted;
    value-=static_cast<std::uint32_t>(pos)+pc+4u;
    put32(data+pos,(value&0x1ffffffu)-0x1000000u);
    pos+=4;
scan_without_state:
    if (pos>=limit) goto done;
    word=le32(data+pos)^0xe8e8e8e8u; pos+=4;
    if ((word&0xfeu)==0) { pos-=3; goto candidate_without_state; }
    if ((word&0xfe00u)==0) { pos-=2; goto candidate_without_state; }
    if ((word&0xfe0000u)==0) { --pos; goto candidate_without_state; }
    if ((word&0xfe000000u)==0) goto candidate_without_state;
    goto scan_without_state;
not_converted:
    mask|=4u;
    goto scan_with_state;
incomplete:
    --pos;
done:
    state=mask;
    return pos;
}

int find_sfnt_table(FontHeader& c,const char tag[4],std::uint32_t& offset) noexcept {
    if (!inside(c,std::uint64_t(c.sfnt_offset)+4,2)) return -1001;
    const auto count=be16(c.data+c.sfnt_offset+4);
    const auto directory=std::uint64_t(c.sfnt_offset)+12;
    if (!inside(c,directory,std::uint64_t(count)*16)) return -1;
    // Preserve the original CRT bsearch lower-middle pivot, including unsorted
    // tables and duplicate tags. Do not "repair" them by sorting the input.
    std::size_t begin=0,n=count;
    while (n!=0) {
        const std::size_t pivot=(n-1)/2;
        const auto* entry=c.data+directory+(begin+pivot)*16;
        const int compare=std::memcmp(tag,entry,4);
        if (compare==0) { offset=be32(entry+8); return 0; }
        if (compare<0) n=pivot;
        else { begin+=pivot+1; n/=2; }
    }
    return -1;
}

int initialize_sfnt(FontHeader& c,std::int32_t face_index) noexcept {
    if (c.byte_size<16) return -1;
    if (c.data==nullptr) return -1001;
    const std::uint32_t magic=be32(c.data);
    std::uint32_t offset=0;
    if (!sfnt_magic(magic)) {
        if (magic!=0x74746366u) return -5;
        const auto version=be32(c.data+4);
        if (version!=0x10000u && version!=0x20000u) return -5;
        const auto count=static_cast<std::int32_t>(be32(c.data+8));
        if (count<1 || count<=face_index) return -2;
        const std::uint32_t at=static_cast<std::uint32_t>(face_index)*4u+12u;
        if (!inside(c,at,4)) return -1001;
        offset=be32(c.data+at);
        if (std::uint64_t(offset)+16>c.byte_size) return -3;
        if (!sfnt_magic(be32(c.data+offset))) return -4;
    }
    c.sfnt_offset=offset;
    const char tags[6][5]={"cmap","head","hhea","hmtx","glyf","loca"};
    std::uint32_t* outputs[6]={&c.cmap,&c.head,&c.hhea,&c.hmtx,&c.glyf,&c.loca};
    for (int i=0;i<6;++i) {
        const int result=find_sfnt_table(c,tags[i],*outputs[i]);
        if (result==-1001) return result;
        if (result<0) return -6-i;
    }
    if (std::uint64_t(c.head)+54>c.byte_size) return -12;
    c.units_per_em=be16(c.data+c.head+18);
    c.loca_format=be16(c.data+c.head+50);
    if (std::uint64_t(c.hhea)+36>c.byte_size) return -13;
    c.horizontal_metrics=be16(c.data+c.hhea+34);
    return 0;
}

bool cached_font_matches(ByteView cache,std::uint64_t attr0,std::uint64_t attr1,
                          ByteView& font) noexcept {
    font={nullptr,0};
    if (!cache.data || cache.size<24 || cache.size>0xffffffffu) return false;
    const auto size=le32(cache.data+4);
    if (le32(cache.data)!=0x4e504631u || size<0x100000u || size!=cache.size-24 ||
        le64(cache.data+8)!=attr0 || le64(cache.data+16)!=attr1) return false;
    font={cache.data+24,size}; return true;
}
std::vector<std::uint8_t> encode_font_cache(ByteView font,std::uint64_t attr0,std::uint64_t attr1) {
    if (!font.data || font.size>std::numeric_limits<std::uint32_t>::max()-24u)
        throw std::invalid_argument("Font cache input cannot be represented");
    std::vector<std::uint8_t> result(font.size+24);
    put32(result.data(),0x4e504631u);
    put32(result.data()+4,static_cast<std::uint32_t>(font.size));
    put64(result.data()+8,attr0); put64(result.data()+16,attr1);
    std::memcpy(result.data()+24,font.data,font.size);
    return result;
}
} // namespace neptune::startup_core
