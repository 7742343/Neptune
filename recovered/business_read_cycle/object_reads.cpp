#include "object_reads.hpp"
#include <bit>
#include <cstring>
#include <immintrin.h>

namespace neptune::business_read_cycle {
namespace {
std::uint8_t* at(ObjectState& s,std::uint32_t r){
    if(r>=0x2a66c1)return s.current_results.data()+r-0x2a66c1;
    if(r>=0x2a6559)return s.previous_config.data()+r-0x2a6559;
    if(r>=0x2a4e92)return s.requested_suffix.data()+r-0x2a4e92;
    return s.requested_prefix.data()+r-0x2a4d30;
}
template<class T>T get(ObjectState& s,std::uint32_t r){T v;std::memcpy(&v,at(s,r),sizeof(v));return v;}
template<class T>void put(ObjectState& s,std::uint32_t r,T v){std::memcpy(at(s,r),&v,sizeof(v));}
bool address(std::uint64_t p){return !(p&0xffff800000000007ull)&&(p&0x7fffffff0000ull);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float x){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
void read(ObjectState& s,const frame_reads::Reader& r,std::uint64_t address,std::uint32_t n,std::uint32_t destination){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,n,at(s,destination),nullptr,r.system);
}
std::uint32_t index_rva(std::int32_t i){return 0x2a4f70u+std::uint32_t(i)*8u;}
bool integer_count(std::int32_t n){return std::uint32_t(n)-1u<=999u;}
}
void object_prepare_first(business::FrameEntryView e,ObjectState& s,const frame_reads::Reader& r){
    if(e.pending&&e.category_readable){
        switch(e.request_phase){
        case 0:
            read(s,r,business::field<std::uint64_t>(*e.selected,8)+0xfc8,8,0x2a4d30);
            read(s,r,e.requested_object+0x810,8,0x2a4d38);read(s,r,e.requested_object+0x8d0,8,0x2a4ec8);
            read(s,r,e.requested_object+0xb18,8,0x2a4ea0);read(s,r,e.requested_object+0x1108,8,0x2a4ea8);
            read(s,r,e.requested_object+0x1218,8,0x2a4eb8);read(s,r,e.requested_object+0x1480,8,0x2a4ec0);break;
        case 1:
            read(s,r,get<std::uint64_t>(s,0x2a4f40)+0x2c8,12,0x2a4f48);read(s,r,get<std::uint64_t>(s,0x2a4f40)+0x50,8,0x2a4f58);
            if(get<std::uint8_t>(s,0x2a4de6))read(s,r,get<std::uint64_t>(s,0x2a4da4)+0x98,12,0x2a52d4);
            break;
        case 2:read(s,r,get<std::uint64_t>(s,0x2a4f60),get<std::uint32_t>(s,0x2a4f68)*8u,index_rva(get<std::int32_t>(s,0x2a4f50)));break;
        case 3:read(s,r,get<std::uint64_t>(s,index_rva(std::bit_cast<std::int32_t>(get<std::uint32_t>(s,0x2a5294))))+48,56,0x2a5298);break;
        case 4:read(s,r,get<std::uint64_t>(s,0x2a4f34)+std::uint64_t(std::int64_t(get<std::int32_t>(s,0x2a52d0)))*48,48,0x2a4ed4);break;
        default:break;
        }
    }
    if(!e.ready_snapshot)return;
    if(get<std::uint8_t>(s,0x2a655c)==10){
        read(s,r,e.previous_object+0xc50,1,0x2a66d0);read(s,r,e.previous_object+0xbc8,4,0x2a66d4);
        read(s,r,business::field<std::uint64_t>(*e.selected,8)+0x1819,1,0x2a66d8);
    }else if(get<std::uint8_t>(s,0x2a6559)){
        read(s,r,e.previous_object+0xb44,4,0x2a66ec);read(s,r,e.previous_object+0x1020,1,0x2a66c3);
        read(s,r,e.previous_object+0x1050,4,0x2a66dc);read(s,r,e.previous_object+0x10a8,4,0x2a66e4);
        read(s,r,e.previous_object+0x1000,4,0x2a675c);read(s,r,e.previous_object+0x11a0,8,0x2a66f0);
        read(s,r,e.previous_object+0x11a8,4,0x2a66f8);read(s,r,get<std::uint64_t>(s,0x2a6568)+0x210,48,0x2a66fc);
    }
}
void object_consume_first(business::FrameEntryView e,ObjectState& s,const pointer_transform::Program& decoder){
    if(e.pending&&e.category_readable){
        if(e.request_phase==0){
            if(!address(get<std::uint64_t>(s,0x2a4d30)))put<std::uint64_t>(s,0x2a4d30,0);
            bool valid=false;
            if(!s.decoder_available)put<std::uint64_t>(s,0x2a4d38,0);
            else {
                const auto decoded=pointer_transform::evaluate(decoder,get<std::uint64_t>(s,0x2a4d38));put(s,0x2a4d38,decoded);
                if(address(decoded)&&get<std::uint64_t>(s,0x2a4ec8)){
                    auto next=get<std::uint64_t>(s,0x2a4ea0);if(!next)next=get<std::uint64_t>(s,0x2a4ea8);put(s,0x2a4e98,next);
                    if(address(next)){auto last=get<std::uint64_t>(s,0x2a4eb8);if(!last)last=get<std::uint64_t>(s,0x2a4ec0);put(s,0x2a4eb0,last);valid=address(last);}
                }
            }
            if(!valid)e.request_valid=0; // original success preserves its prior byte
        }else if(e.request_phase==1){
            const auto count=get<std::int32_t>(s,0x2a4f50);
            if(!address(get<std::uint64_t>(s,0x2a4f48))||!integer_count(count))put<std::uint32_t>(s,0x2a4f50,0);
            else if(count>100)put<std::uint32_t>(s,0x2a4f50,100);
            if(!address(get<std::uint64_t>(s,0x2a4f58))){put<std::uint64_t>(s,0x2a4f58,0);put<std::uint32_t>(s,0x2a4f68,0);}
            if(get<std::uint8_t>(s,0x2a4de6)){
                auto n=get<std::int32_t>(s,0x2a52dc);
                if(!address(get<std::uint64_t>(s,0x2a52d4))||!integer_count(n))put<std::uint8_t>(s,0x2a4de6,0);
                else {if(n>20){n=20;put(s,0x2a52dc,n);}put(s,0x2a4de8,n);}
            }
        }else if(e.request_phase==2){
            std::int32_t out=0;
            for(std::int32_t i=0;i<get<std::int32_t>(s,0x2a4f68);++i){
                const auto first=get<std::uint32_t>(s,0x2a4f50);const auto value=get<std::uint64_t>(s,index_rva(std::bit_cast<std::int32_t>(first+std::uint32_t(i))));
                if(address(value)){put(s,index_rva(std::bit_cast<std::int32_t>(first+std::uint32_t(out))),value);++out;}
            }
            put(s,0x2a4f68,out);
        }
    }
    if(!e.ready_snapshot)return;
    if(get<std::uint8_t>(s,0x2a655c)==10){if(get<std::uint8_t>(s,0x2a66d0)>=5)e.ready_snapshot=0;return;}
    if(!get<std::uint8_t>(s,0x2a6559))return;
    if(get<std::uint32_t>(s,0x2a66ec)>1000)put<std::uint32_t>(s,0x2a66ec,1);
    const auto x=get<float>(s,0x2a66dc),y=get<float>(s,0x2a66e4);
    if(x<-0.1f||x>1.1f)e.ready_snapshot=0;
    bool valid=!(y<-0.1f||y>1.1f);const auto index=get<std::int32_t>(s,0x2a675c);
    valid=valid&&index>=0&&index<get<std::int32_t>(s,0x2a65a8);
    for(auto rva:{0x2a66f0u,0x2a66f4u,0x2a66f8u})valid=valid&&(absolute(get<float>(s,rva))<20.0f);
    for(auto rva:{0x2a670cu,0x2a6710u,0x2a6714u})valid=valid&&(absolute(get<float>(s,rva))<std::bit_cast<float>(0x4e6e6b28u));
    const auto dx=sub(1.0f,get<float>(s,0x2a671c)),dy=sub(1.0f,get<float>(s,0x2a6720)),dz=sub(1.0f,get<float>(s,0x2a6724));
    const auto norm=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(add(mul(dx,dx),mul(dy,dy)),mul(dz,dz)))));
    if(!valid||!(norm<0.1f))e.ready_snapshot=0;
}
void object_prepare_second(business::FrameEntryView e,ObjectState& s,const frame_reads::Reader& r){
    if(e.pending&&e.request_valid&&e.category_readable){
        if(!e.request_phase){
            read(s,r,get<std::uint64_t>(s,0x2a4d38)+0xaf8,12,0x2a4f34);read(s,r,get<std::uint64_t>(s,0x2a4d38)+0xae8,8,0x2a4f40);
            read(s,r,get<std::uint64_t>(s,0x2a4e98)+0xe8,12,0x2a4d70);read(s,r,get<std::uint64_t>(s,0x2a4eb0)+0x108,106,0x2a4d7c);
        }else if(e.request_phase==1){
            if(get<std::int32_t>(s,0x2a4f50)>0)read(s,r,get<std::uint64_t>(s,0x2a4f48),get<std::uint32_t>(s,0x2a4f50)*8u,0x2a4f70);
            if(get<std::uint64_t>(s,0x2a4f58))read(s,r,get<std::uint64_t>(s,0x2a4f58)+0x198,12,0x2a4f60);
            if(get<std::uint8_t>(s,0x2a4de6))for(std::int32_t i=0;i<get<std::int32_t>(s,0x2a52dc);++i)read(s,r,get<std::uint64_t>(s,0x2a52d4)+4+std::uint64_t(std::int64_t(i))*28,8,0x2a4dec+std::uint32_t(i)*8);
        }
    }
    if(e.ready_snapshot&&get<std::uint8_t>(s,0x2a655c)!=10&&get<std::uint8_t>(s,0x2a6559)){
        if(get<float>(s,0x2a66dc)!=0.0f&&get<std::uint64_t>(s,0x2a6560))read(s,r,get<std::uint64_t>(s,0x2a6560)+0x290,12,0x2a66c4);
        read(s,r,get<std::uint64_t>(s,0x2a65a0)+std::uint64_t(std::int64_t(get<std::int32_t>(s,0x2a675c))),1,0x2a6760);
    }
}
void object_consume_second(business::FrameEntryView e,ObjectState& s,const frame_results::Outputs& outputs){
    if(e.pending&&e.request_valid&&e.category_readable){
        if(!e.request_phase){
            const bool valid=address(get<std::uint64_t>(s,0x2a4f34))&&integer_count(get<std::int32_t>(s,0x2a4f3c))&&address(get<std::uint64_t>(s,0x2a4f40))&&address(get<std::uint64_t>(s,0x2a4d70))&&get<std::uint32_t>(s,0x2a4d78)-1u<=3;
            if(!valid)e.request_valid=0;
            else put<std::uint8_t>(s,0x2a4de6,(get<std::uint8_t>(s,0x2a4dc8)&1)&&address(get<std::uint64_t>(s,0x2a4da4)));
        }else if(e.request_phase==1){
            auto n=get<std::int32_t>(s,0x2a4f50);
            if(n>0){std::int32_t out=0;for(std::int32_t i=0;i<get<std::int32_t>(s,0x2a4f50);++i){const auto v=get<std::uint64_t>(s,index_rva(i));if(address(v)){put(s,index_rva(out),v);++out;}}n=out;put(s,0x2a4f50,n);}
            if(get<std::uint64_t>(s,0x2a4f58)){
                const auto count=get<std::int32_t>(s,0x2a4f68);
                if(!address(get<std::uint64_t>(s,0x2a4f60))||!integer_count(count))put<std::uint32_t>(s,0x2a4f68,0);
                else if(std::uint64_t(std::int64_t(count))>std::uint64_t(100ll-n))put(s,0x2a4f68,std::uint32_t(100)-std::uint32_t(n));
            }
            if(get<std::uint8_t>(s,0x2a4de6)){
                bool valid=!(get<float>(s,0x2a4df0)<2.0f);
                for(std::int32_t i=1;valid&&i<get<std::int32_t>(s,0x2a52dc);++i){const auto p=0x2a4df0u+std::uint32_t(i-1)*8;valid=!(get<float>(s,p-4)>get<float>(s,p+4)||get<float>(s,p+8)>get<float>(s,p)||get<float>(s,p+8)<2.0f);}
                if(!valid)put<std::uint8_t>(s,0x2a4de6,0);
            }
        }
    }
    if(e.ready_snapshot&&get<std::uint8_t>(s,0x2a655c)!=10&&get<std::uint8_t>(s,0x2a6559)){
        std::uint8_t enabled=0;
        if(get<float>(s,0x2a66dc)>0.7f&&get<std::uint64_t>(s,0x2a6560)){
            float yaw;std::memcpy(&yaw,outputs.rotation.data()+4,4);enabled=!(absolute(sub(get<float>(s,0x2a66c8),yaw))>20.0f);
        }
        put(s,0x2a66c1,enabled);const auto selector=get<std::uint8_t>(s,0x2a6760);
        if(selector>=4)e.ready_snapshot=0;
        else {put<std::uint8_t>(s,0x2a6761,std::uint8_t(selector-2)<=1||(selector==1&&!s.selector_option_value()));put<std::uint8_t>(s,0x2a6762,selector==0||(selector==1&&s.selector_option_value()));}
    }
}
void object_prepare_first(business::FrameEntry& e,ObjectState& s,const frame_reads::Reader& r){object_prepare_first(business::FrameEntryView{e},s,r);}
void object_consume_first(business::FrameEntry& e,ObjectState& s,const pointer_transform::Program& d){object_consume_first(business::FrameEntryView{e},s,d);}
void object_prepare_second(business::FrameEntry& e,ObjectState& s,const frame_reads::Reader& r){object_prepare_second(business::FrameEntryView{e},s,r);}
void object_consume_second(business::FrameEntry& e,ObjectState& s,const frame_results::Outputs& o){object_consume_second(business::FrameEntryView{e},s,o);}
}
