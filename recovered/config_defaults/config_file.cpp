#include "config_file.hpp"
#include <cstring>
#include <limits>
namespace neptune::config {
namespace {
struct Record {std::size_t name_begin,name_end,payload_begin,payload_size,next;};
std::uint32_t load32(const std::uint8_t* p) {
    return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|
           (std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
}
bool next_record(Bytes file,std::size_t begin,Record& record) {
    std::size_t marker=begin;
    while(marker<file.size && file.size-marker>4) {
        if(load32(file.data+marker)==0x3e3e3e3eu) break;
        ++marker;
    }
    if(marker>file.size || file.size-marker<8) return false;
    const std::uint32_t size=load32(file.data+marker+4);
    const std::size_t payload=marker+8;
    if(size>file.size-payload) return false;
    const std::size_t footer=payload+size;
    if(file.size-footer<4 || load32(file.data+footer)!=0x3c3c3c3cu) return false;
    record={begin,marker,payload,size,footer+4};
    return true;
}
bool same_name(Bytes file,const Record& r,std::string_view name) {
    return r.name_end-r.name_begin==name.size() &&
           (name.empty() || std::memcmp(file.data+r.name_begin,name.data(),name.size())==0);
}
void append32(std::vector<std::uint8_t>& out,std::uint32_t value) {
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<std::uint8_t>(value>>(i*8)));
}
}
bool valid_records(Bytes file) {
    Record record{};
    for (std::size_t pos = 0; pos < file.size; pos = record.next) {
        if (!next_record(file, pos, record)) return false;
    }
    return true;
}

bool update_records(Bytes file, const FileSetting* updates, std::size_t count,
                    std::vector<std::uint8_t>& result) {
    // Preserve unrelated records byte for byte. A malformed tail must never be
    // silently dropped when rewriting a configuration from another version.
    std::vector<std::uint8_t> output;
    Record record{};
    for (std::size_t pos = 0; pos < file.size; pos = record.next) {
        if (!next_record(file, pos, record)) return false;
        bool replaced = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (same_name(file, record, updates[i].name)) { replaced = true; break; }
        }
        if (!replaced) output.insert(output.end(), file.data + pos, file.data + record.next);
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto& field = updates[i];
        const std::string_view name(field.name);
        if (name.empty() || name.back() == '>' || name.find(">>>>") != name.npos ||
            (field.size && !field.data)) return false;
        const auto next_size = std::uint64_t(output.size()) + name.size() + 12 + field.size;
        if (next_size > std::numeric_limits<std::uint32_t>::max()) return false;
        output.insert(output.end(), name.begin(), name.end());
        append32(output, 0x3e3e3e3eu);
        append32(output, field.size);
        auto* bytes = static_cast<const std::uint8_t*>(field.data);
        if (field.size) output.insert(output.end(), bytes, bytes + field.size);
        append32(output, 0x3c3c3c3cu);
    }
    result.swap(output);
    return true;
}

bool read_record(Bytes file,std::string_view name,void* destination,
                 std::uint32_t capacity,bool exact_size) {
    std::size_t begin=0;
    Record r{};
    while(next_record(file,begin,r)) {
        if(same_name(file,r,name) && (exact_size?r.payload_size==capacity:r.payload_size<=capacity)) {
            if(r.payload_size) std::memcpy(destination,file.data+r.payload_begin,r.payload_size);
            return true;
        }
        begin=r.next;
        if(begin==file.size)break;
    }
    return false;
}
std::vector<std::uint8_t> rewrite_record(Bytes file,std::string_view name,Bytes payload) {
    std::vector<std::uint8_t> output;
    output.reserve(file.size+name.size()+payload.size+12);
    std::size_t begin=0;
    Record r{};
    while(next_record(file,begin,r)) {
        if(!same_name(file,r,name))output.insert(output.end(),file.data+r.name_begin,file.data+r.next);
        begin=r.next;
        if(begin==file.size)break;
    }
    output.insert(output.end(),name.begin(),name.end());
    append32(output,0x3e3e3e3eu);
    append32(output,static_cast<std::uint32_t>(payload.size));
    if(payload.size)output.insert(output.end(),payload.data,payload.data+payload.size);
    append32(output,0x3c3c3c3cu);
    return output;
}
} // namespace neptune::config
