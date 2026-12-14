#include "name_pool_source.hpp"
#include "../pointer_transform/image_identity.hpp"
#include "../pointer_transform/build_fingerprint.hpp"
#include "../pointer_transform/inverse.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>

namespace neptune::name_pool_source {
namespace {
constexpr unsigned hex(char c){return c<='9'?unsigned(c-'0'):unsigned(c-'a'+10);}
constexpr std::array<std::uint8_t,32> digest(const char* text){
    std::array<std::uint8_t,32> out{};for(unsigned i=0;i<32;++i)out[i]=std::uint8_t(hex(text[i*2])*16+hex(text[i*2+1]));return out;
}
constexpr Profile profile{469450752,0x6af2bc99,
    digest("173d3a72e5af00df5e39d9b5daec592c414fecc5a6ef0051cafc4b167065f69d"),
    {{{0x2fa42f,516,digest("543b04e920bd65a6fa31bca33b95e3dc5cbc1404b9e1f36ea248aff9d59917ab")},
      {0x2fa640,1280,digest("5d107cf40a6d3eccf47af659308217195a2e194a20276b747e113ded204c11c2")}}},
    {0x122f0a00,0x122f0d00,0x122fbf00,0x122f0500},0x14394190};
bool pointer(std::uint64_t value){return value>=0x10000&&value<0x800000000000ull&&!(value&7);}
bool span(std::uint64_t address,std::size_t count){return address>=0x10000&&address<0x800000000000ull&&count<=0x800000000000ull-address;}
std::uint64_t word(const std::vector<std::uint8_t>& data,std::size_t at=0){std::uint64_t value;std::memcpy(&value,data.data()+at,8);return value;}
void need(bool condition,Error error,std::uint64_t address=0){if(!condition)throw Status{error,address};}
void image_identity(const Reader& reader,const Image& image,const Profile& selected){
    auto build=pointer_transform::current_build_identity();
    build.size=selected.image_size;build.timestamp=selected.timestamp;build.headers=selected.headers;
    for(unsigned i=0;i<2;++i)build.anchors[i+2]={selected.code[i].rva,selected.code[i].size,selected.code[i].sha256};
    const auto status=pointer_transform::verify_build_identity(reader,image,build);
    if(status)return;
    using P=pointer_transform::Error;
    const auto error=status.error==P::read?Error::read:status.error==P::site?Error::anchor:
        status.error==P::binding?Error::changed:status.error==P::bounds?Error::budget:Error::identity;
    throw Status{error,status.offset?image.base+status.offset:0};
}
enum class Recheck {exact,gate,encoder_gate,container,name};
struct Source {std::uint64_t address;std::vector<std::uint8_t> data;bool image;Recheck recheck=Recheck::exact;};
struct Reads {
    Reader reader;unsigned image_calls=0,mapped_calls=0;std::size_t bytes=0;
    std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
    std::vector<Source> sources;
    explicit Reads(Reader r):reader(r){}
    std::vector<std::uint8_t> get(std::uint64_t address,std::size_t size,bool image,bool record=true,Recheck recheck=Recheck::exact){
        need(span(address,size)&&size,Error::pointer,address);
        need(std::chrono::steady_clock::now()-started<std::chrono::seconds(10),Error::budget,address);
        auto& calls=image?image_calls:mapped_calls;++calls;bytes+=size;
        need(calls<=(image?24u:20u)&&bytes<=65536,Error::budget,address);
        std::vector<std::uint8_t> data(size);
        need(reader.read&&reader.read(reader.user,address,data.data(),size),Error::read,address);
        if(record)sources.push_back({address,data,image,recheck});
        return data;
    }
    template<class Validate> void repeat(Validate validate){
        for(const auto& source:sources)
            validate(source,get(source.address,source.data.size(),source.image,false));
    }
    void repeat(){
        repeat([](const Source& source,const std::vector<std::uint8_t>& data){
            need(data==source.data,Error::changed,source.address);
        });
    }
};
}
const Profile& current_profile()noexcept{return profile;}
Status detail::locate_profile(const Reader& reader,const Image& image,const Decoder& decoder,
    std::uint32_t map_id,Root& result,const Profile& selected){
    result={};
    try{
        image_identity(reader,image,selected);
        need(span(image.base,image.size)&&decoder.image_base==image.base&&decoder.program.ready
            &&decoder.captured_bytes.size()==decoder.program.byte_length
            &&decoder.program.remote_address==decoder.target,Error::binding);
        need(map_id<=2000000u,Error::count,map_id);
        Reads run(reader);
        for(const auto& window:selected.code){
            need(window.rva<=image.size&&window.size<=image.size-window.rva,Error::identity,window.rva);
            const auto bytes=run.get(image.base+window.rva,window.size,true);
            std::array<std::uint8_t,32> actual{};
            need(pointer_transform::sha256_bytes(bytes.data(),bytes.size(),actual)&&actual==window.sha256,Error::anchor,image.base+window.rva);
        }
        std::uint64_t encoder_address=0;
        for(unsigned i=0;i<selected.gates.size();++i){
            const auto address=image.base+selected.gates[i];
            const auto bytes=run.get(address,48,true,true,i==2?Recheck::encoder_gate:Recheck::gate);
            need(word(bytes)==0,Error::gate,address);
            need(word(bytes,40)==decoder.target,Error::decoder,address+40);
            if(i==2)encoder_address=word(bytes,32);
        }
        const auto global=run.get(image.base+selected.global,8,true);
        need(span(encoder_address,14),Error::pointer,encoder_address);
        need(run.get(decoder.target,decoder.captured_bytes.size(),false)==decoder.captured_bytes,Error::decoder,decoder.target);
        const auto page=std::size_t(4096-(encoder_address&4095));need(page>=14,Error::pointer,encoder_address);
        auto probe=run.get(encoder_address,std::min(decoder.captured_bytes.size(),page),false,false);
        pointer_transform::Program encoder;
        auto parsed=pointer_transform::parse_prefix(probe.data(),probe.size(),encoder_address,encoder);
        // Reference recover_prefix reports no-bounded-first-ret when its
        // initial window ends either between instructions or inside one.
        if(!parsed&&(parsed.error==pointer_transform::Error::tail||parsed.error==pointer_transform::Error::truncated)&&probe.size()<page){
            probe=run.get(encoder_address,page,false,false);
            parsed=pointer_transform::parse_prefix(probe.data(),probe.size(),encoder_address,encoder);
        }
        need(bool(parsed),Error::inverse,encoder_address);
        if(encoder.byte_length!=probe.size()){
            const auto exact=run.get(encoder_address,encoder.byte_length,false);
            need(std::equal(exact.begin(),exact.end(),probe.begin()),Error::changed,encoder_address);
        }else run.sources.push_back({encoder_address,probe,false});
        need(pointer_transform::prove_inverse(decoder.program,encoder),Error::inverse,encoder_address);
        const auto decode=[&](std::uint64_t value){return pointer_transform::evaluate(decoder.program,value);};
        Root root;root.map_id=map_id;root.first=decode(word(global));need(pointer(root.first),Error::pointer,root.first);
        root.second=decode(word(run.get(root.first,8,false)));need(pointer(root.second),Error::pointer,root.second);
        root.container=decode(word(run.get(root.second,8,false)));need(pointer(root.container),Error::pointer,root.container);
        const auto container=run.get(root.container,24,false,true,Recheck::container);root.ciphertext=word(container);root.address=decode(root.ciphertext);
        need(pointer(root.address),Error::pointer,root.address);
        root.count=static_cast<std::uint32_t>(decode(word(container,16)));
        need(map_id<root.count&&root.count<=0x7fffffffu,Error::count,root.container+16);
        const auto chunk=word(run.get(root.address+(map_id/16772u)*8ull,8,false));need(pointer(chunk),Error::pointer,chunk);
        const auto entry=word(run.get(chunk+(map_id%16772u)*8ull,8,false));need(pointer(entry),Error::pointer,entry);
        std::size_t received=0;
        while(received<root.name.size()){
            const auto at=entry+16+received;const auto amount=std::min(root.name.size()-received,std::size_t(4096-(at&4095)));
            const auto bytes=run.get(at,amount,false,true,Recheck::name);std::memcpy(root.name.data()+received,bytes.data(),bytes.size());received+=bytes.size();
            if(std::find(bytes.begin(),bytes.end(),0)!=bytes.end())break;
        }
        const auto end=std::find(root.name.begin(),root.name.begin()+received,'\0');
        need(end!=root.name.begin()&&end!=root.name.begin()+received,Error::name,entry+16);
        need(std::all_of(root.name.begin(),end,[](char c){return std::uint8_t(c)>=32&&std::uint8_t(c)<=126;}),Error::name,entry+16);
        const auto name_size=std::size_t(end-root.name.begin())+1;
        // Match name_root_recovery._repeat_sources/_check_chain: live gate
        // bookkeeping, container+8, a still-valid count and bytes after the
        // name's NUL are not immutable identity. Code and pointer links are.
        run.repeat([&](const Source& source,const std::vector<std::uint8_t>& data){
            switch(source.recheck){
            case Recheck::gate:case Recheck::encoder_gate:
                need(word(data)==0,Error::gate,source.address);
                need(word(data,40)==decoder.target,Error::decoder,source.address+40);
                if(source.recheck==Recheck::encoder_gate)
                    need(word(data,32)==encoder_address,Error::changed,source.address+32);
                break;
            case Recheck::container:
                need(word(data)==root.ciphertext,Error::changed,source.address);
                root.count=static_cast<std::uint32_t>(decode(word(data,16)));
                need(map_id<root.count&&root.count<=0x7fffffffu,Error::count,source.address+16);
                break;
            case Recheck::name:{
                const auto offset=std::size_t(source.address-(entry+16));
                const auto length=std::min(data.size(),name_size-offset);
                need(std::equal(data.begin(),data.begin()+length,source.data.begin()),Error::changed,source.address);
                break;
            }
            case Recheck::exact:need(data==source.data,Error::changed,source.address);break;
            }
        });result=root;return {};
    }catch(const Status& status){return status;}
}
Status locate_current(const Reader& reader,const Image& image,const Decoder& decoder,std::uint32_t id,Root& root){
    return detail::locate_profile(reader,image,decoder,id,root,profile);
}
Status detail::locate_world_profile(const Reader& reader,const Image& image,const Decoder& decoder,
    WorldRoot& result,const Profile& selected){
    result={};
    try{
        image_identity(reader,image,selected);
        need(span(image.base,image.size)&&decoder.image_base==image.base&&decoder.program.ready
            &&decoder.captured_bytes.size()==decoder.program.byte_length
            &&decoder.program.remote_address==decoder.target,Error::binding);
        Reads run(reader);
        // current_business_material.decoder_boundary; the fourth gate is
        // the same122F0500/122F0528 used by the existing decoder locator.
        const auto gate=image.base+selected.gates[3];
        need(word(run.get(gate,8,true))==0,Error::gate,gate);
        need(word(run.get(gate+40,8,true))==decoder.target,Error::decoder,gate+40);
        need(run.get(decoder.target,decoder.captured_bytes.size(),false)==decoder.captured_bytes,Error::decoder,decoder.target);
        WorldRoot root;
        root.world_ciphertext=word(run.get(image.base+0x140db0f8,8,true));
        need(root.world_ciphertext!=0,Error::pointer,image.base+0x140db0f8);
        root.world=pointer_transform::evaluate(decoder.program,root.world_ciphertext);
        need(pointer(root.world),Error::pointer,root.world);
        const auto id_bytes=run.get(root.world+12,4,false);
        std::memcpy(&root.raw_map_id,id_bytes.data(),4);
        need(root.raw_map_id!=0,Error::count,root.world+12);
        // Same original32-bit map-id transform as consume_primary4CC30;
        // supplied current_business_material imports this as map_id.
        const auto x=root.raw_map_id^0xf6a4e94cu;
        const auto id=((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;
        need(id<=2000000u,Error::count,root.world+12);
        const auto status=locate_profile(reader,image,decoder,id,root.names,selected);
        if(!status)return status;
        run.repeat();result=root;return {};
    }catch(const Status& status){return status;}
}
Status locate_world_current(const Reader& reader,const Image& image,const Decoder& decoder,WorldRoot& result){
    return detail::locate_world_profile(reader,image,decoder,result,profile);
}
}
