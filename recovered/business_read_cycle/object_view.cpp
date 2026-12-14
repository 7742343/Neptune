#include "object_view.hpp"
#include "transform_math.hpp"
#include <bit>
#include <cstring>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
std::uint8_t* at(ObjectState& s,std::uint32_t r){return r>=0x2a66c1?s.current_results.data()+r-0x2a66c1:s.previous_config.data()+r-0x2a6559;}
template<class T>T get(ObjectState& s,std::uint32_t r){T value;std::memcpy(&value,at(s,r),sizeof(value));return value;}
template<class T>void put(ObjectState& s,std::uint32_t r,T value){std::memcpy(at(s,r),&value,sizeof(value));}
std::uint16_t option(const config::Storage& config,std::uint32_t r){std::uint16_t value;std::memcpy(&value,config.values.data()+r-0x2a60e0,2);return value;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float negate(float a){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
}
void object_view(business::FrameEntryView e,ObjectState& s,ObjectViewState& out,ObjectViewScratch& scratch,const frame_results::Outputs& camera,const config::Storage& config){
    if(!e.ready_snapshot){std::memcpy(out.origin.data(),camera.position.data(),12);return;}
    if(get<std::uint8_t>(s,0x2a6559)){
        float first[12],second[12];std::memcpy(first,at(s,0x2a6570),48);std::memcpy(second,at(s,0x2a66fc),48);
        transform_math::compose(scratch.transform.data(),first,second);std::memcpy(at(s,0x2a672c),scratch.transform.data(),48);
        const auto primary=get<float>(s,0x2a66dc);
        if(primary>0){
            float eye[3],relative[3],rotation[4],local[3];std::memcpy(eye,camera.position.data(),12);std::memcpy(rotation,at(s,0x2a66fc),16);
            for(unsigned i=0;i<3;++i){relative[i]=sub(eye[i],get<float>(s,0x2a673c+i*4));rotation[i]=negate(rotation[i]);}
            transform_math::rotate_vector(local,rotation,relative);
            const auto clamped=0>local[2]?0:_mm_cvtss_f32(_mm_min_ss(_mm_set_ss(15.0f),_mm_set_ss(local[2])));
            out.smoothed_height=add(out.smoothed_height,mul(sub(clamped,out.smoothed_height),0.1f));
        }else out.smoothed_height=std::bit_cast<float>(0x40d33333u);
        const auto secondary=get<float>(s,0x2a66e4);
        if(!(primary>0)&&!(secondary>0)&&!get<std::uint8_t>(s,0x2a655a))std::memcpy(out.origin.data(),camera.position.data(),12);
        else std::memcpy(out.origin.data(),at(s,0x2a673c),12);
        if(get<float>(s,0x2a66e8)==secondary&&get<float>(s,0x2a66e0)==primary)put<std::uint8_t>(s,0x2a66c2,0);
        else {put(s,0x2a66e8,secondary);put(s,0x2a66e0,primary);put<std::uint8_t>(s,0x2a66c2,1);}
    }else std::memcpy(out.origin.data(),camera.position.data(),12);
    switch(get<std::uint8_t>(s,0x2a655c)){
    case 5:out.control_value=option(config,0x2a6114);break;
    case 6:case 12:out.control_value=option(config,0x2a6112);break;
    case 10:out.control_value=option(config,0x2a6116);break;
    case 13:out.control_value=100;break; //RSI normalized by every preceding read path.
    default:
        switch(get<std::uint8_t>(s,0x2a6760)){
        case 0:out.control_value=option(config,0x2a6110);break;
        case 1:out.control_value=option(config,s.selector_option?0x2a6110:0x2a610e);break;
        case 2:case 3:out.control_value=option(config,0x2a610e);break;
        default:out.control_value=1500;break;
        }
    }
}
// The view algorithm only reads entry; the original const standalone ABI stays intact.
void object_view(const business::FrameEntry& e,ObjectState& s,ObjectViewState& o,ObjectViewScratch& q,const frame_results::Outputs& c,const config::Storage& f){object_view(business::FrameEntryView{const_cast<business::FrameEntry&>(e)},s,o,q,c,f);}
}
