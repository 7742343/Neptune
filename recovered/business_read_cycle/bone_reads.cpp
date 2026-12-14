#include "bone_reads.hpp"
#include <bit>
#include <cstring>
#include <immintrin.h>
#include <utility>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
template<class T>T value(const void* p,std::size_t off){T out;std::memcpy(&out,static_cast<const std::uint8_t*>(p)+off,sizeof(out));return out;}
template<class T>T get(const Actor& a,std::size_t off){return business::field<T>(a,off);}
std::uint8_t byte(const Actor& a,std::size_t off){return get<std::uint8_t>(a,off);}
void read(Actor& a,BoneContext& c,std::uint64_t source,std::uint32_t size,std::uint32_t destination){
    ++c.reader.batch.count;memory::prepare_read(&c.reader.batch.scatter,source,size,reinterpret_cast<std::uint8_t*>(&a)+destination,nullptr,c.reader.system);
}
constexpr std::uint16_t destinations[20]={0x278,0x284,0x290,0x29c,0x2a8,0x2d8,0x2b4,0x2e4,0x2c0,0x2f0,0x2cc,0x2fc,0x308,0x338,0x314,0x344,0x320,0x350,0x32c,0x35c};
constexpr std::uint16_t kind12[20]={0x130,0x100,0xd0,0x40,0x1c0,0x5b0,0x1f0,0x5e0,0x220,0x610,0x3d0,0x7c0,0x970,0xa90,0x9a0,0xac0,0x9d0,0xaf0,0xa00,0xb20};
constexpr std::uint16_t kind14[20]={0x130,0x100,0xd0,0x40,0x280,0x790,0x2b0,0x7c0,0x2e0,0x7f0,0x4f0,0xa00,0xdf0,0xf10,0xe20,0xf40,0xe50,0xf70,0xe80,0xfa0};
constexpr std::uint16_t generic1[20]={0x1c0,0x100,0xd0,0x40,0x1090,0x15a0,0x10c0,0x15d0,0x10f0,0x1600,0x1300,0x1810,0x2050,0x2170,0x2080,0x21a0,0x20b0,0x21d0,0x20e0,0x2200};
constexpr std::uint16_t generic0[20]={0x1c0,0x100,0xd0,0x40,0x11e0,0x16f0,0x1210,0x1720,0x1240,0x1750,0x1450,0x1960,0x21a0,0x22c0,0x21d0,0x22f0,0x2200,0x2320,0x2230,0x2350};
constexpr std::uint16_t kind21_2[20]={0x1f0,0x190,0x160,0xd0,0x7f0,0x280,0x820,0x2b0,0x850,0x2e0,0xa90,0x520,0xd30,0xe20,0xd60,0xe50,0xd90,0xe80,0xdc0,0xeb0};
constexpr std::uint16_t kind21_3[20]={0x580,0x4f0,0xd0,0x40,0x160,0x340,0x1f0,0x3d0,0x280,0x460,0x2e0,0x4c0,0x7c0,0x8b0,0x7f0,0x8e0,0x820,0x910,0x850,0x940};
constexpr std::uint16_t kind21_0[20]={0x1f0,0x190,0x160,0xd0,0x700,0x280,0x730,0x2b0,0x760,0x2e0,0x940,0x4c0,0xb50,0xc40,0xb80,0xc70,0xbb0,0xca0,0xbe0,0xcd0};
void series(Actor& a,BoneContext& c,const std::uint16_t* source){for(unsigned i=0;i<20;++i)read(a,c,get<std::uint64_t>(a,0x270)+source[i],12,destinations[i]);}
void selected(Actor& a,BoneContext& c,std::uint16_t source){
    if(&a!=c.frame.selection.actor||c.object.previous_config[0x2a655c-0x2a6559]!=10)return;
    ++c.reader.batch.count;memory::prepare_read(&c.reader.batch.scatter,get<std::uint64_t>(a,0x270)+source,12,c.state.selected_vector.data(),nullptr,c.reader.system);
}
void diagnose_bones(Actor& a,BoneContext& c){
    const auto count=bone_count(get<std::uint64_t>(a,0x50),c);float transform[12],matrix[16];std::memcpy(transform,reinterpret_cast<std::uint8_t*>(&a)+0x1bc,48);transform_matrix(transform,matrix);std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+0x1f8,matrix,64);
    for(std::int32_t i=0;i<count;++i){
        float point[3];if(!c.plain_read(c.remote.handle(),c.remote.process(),get<std::uint64_t>(a,0x270)+0x10+std::uint64_t(std::int64_t(i))*0x30,point,12))continue;
        for(unsigned j=0;j<3;++j)point[j]=mul(point[j],get<float>(a,0x278+j*4));
        if(!project_point(point,c.state.projected,c.camera,c.projection,c.metrics))continue;
        draw::op0a(c.writer,c.state.projected,5.0f,0xffe5f2f1,0);
        const draw::Point label{c.state.projected.x,add(add(c.state.projected.y,5.0f),c.metrics.line_heights[1])};
        const std::uint64_t arg=std::uint32_t(i);draw::formatted_text(c.writer,label,0xffe5f2f1,0xff222222,0,c.metrics.line_heights[1],0x1200,u"%d",&arg);
    }
}
void diagnose_kind21(Actor& a,BoneContext& c){
    const auto id=get<std::uint32_t>(a,0x14);for(std::int32_t i=0;i<c.state.observed_count;++i)if(c.state.observed[static_cast<unsigned>(i)]==id)return;
    char name[80];if(object_catalog::read_name(c.names,id,name,c.remote,c.memory)<=0)return;
    static constexpr const char* known[]={"ZuluBPChar_Screamer_C","ZuluBPChar_Armored_C","ZuluBPChar_Hazmat_C","ZuluBPChar_Bomber_C","ZuluBPChar_Grenadier_Molotov_C","ZuluBPChar_Grenadier_RedZone_C","ZuluBPChar_Buffer_Damage_C","ZuluBPChar_Buffer_Shield_C","ZuluBPChar_Kidnapper_C","ZuluBPChar_Common_Male_C","ZuluBPChar_Common_Female_C","ZuluBPChar_Grenadier_Smoke_C","ZuluBPChar_Alpha_C","ZuluBPChar_Alpha_Shield_C","ZuluBPChar_Dog_C"};
    for(const auto* expected:known)if(std::strcmp(name,expected)==0)return;
    if(std::uint64_t(std::int64_t(c.state.observed_count))<64){c.state.observed[static_cast<unsigned>(c.state.observed_count)]=id;++c.state.observed_count;}
    const auto count=bone_count(get<std::uint64_t>(a,0x50),c);
    static constexpr LogFormat format{0x174560,nullptr,u"已dump僵尸骨骼:%S(%d根)."};
    const LogArgument args[]={{ArgumentKind::text8,reinterpret_cast<std::uintptr_t>(name)},{ArgumentKind::integer,std::uint32_t(count)}};c.log.emit(c.log.user,format,args,2);
}
}
void transform_matrix(const float* t,float* m){
    std::memcpy(m+12,t+4,12);const auto x2=add(t[0],t[0]),z2=add(t[2],t[2]),y2=add(t[1],t[1]);
    const auto xx=mul(x2,t[0]),zz=mul(z2,t[2]),yy=mul(y2,t[1]);
    m[0]=mul(sub(1,add(zz,yy)),t[8]);m[5]=mul(sub(1,add(zz,xx)),t[9]);m[10]=mul(sub(1,add(yy,xx)),t[10]);
    const auto yz=mul(z2,t[1]),wx=mul(x2,t[3]);m[9]=mul(sub(yz,wx),t[10]);m[6]=mul(add(wx,yz),t[9]);
    const auto wz=mul(z2,t[3]),xy=mul(y2,t[0]);m[4]=mul(sub(xy,wz),t[9]);m[1]=mul(add(wz,xy),t[8]);
    const auto xz=mul(z2,t[0]),wy=mul(y2,t[3]);m[8]=mul(add(wy,xz),t[10]);m[2]=mul(sub(xz,wy),t[8]);m[3]=m[7]=m[11]=0;m[15]=1;
}
void matrix_point(float* out,const float* in,const float* m){
    const auto x=in[0],y=in[1],z=in[2];const float result[]={add(add(add(mul(y,m[4]),mul(x,m[0])),mul(z,m[8])),m[12]),add(add(add(mul(y,m[5]),mul(x,m[1])),mul(z,m[9])),m[13]),add(add(add(mul(y,m[6]),mul(x,m[2])),mul(z,m[10])),m[14])};std::memcpy(out,result,12);
}
bool project_point(const float* point,draw::Point& out,const frame_results::Outputs& camera,const ProjectionState& p,const render_metrics::State& metrics){
    float relative[3],position[3],transformed[3];std::memcpy(position,camera.position.data(),12);for(unsigned i=0;i<3;++i)relative[i]=sub(point[i],position[i]);matrix_point(transformed,relative,p.matrix.data());
    // Original7E84 calls the complete29A4 before testing depth. Retain x/y
    // arithmetic even when rejected; 0*infinity must still raise invalid.
    const volatile float eager_x=transformed[0],eager_y=transformed[1];
    if(std::bit_cast<float>(0x358637bdu)>transformed[2])return false;
    const auto x=div(mul(eager_x,p.x_scale),transformed[2]),nx=div(x,metrics.half_width);if(nx< -1.25f||nx>1.25f)return false;
    const auto y=div(mul(eager_y,p.y_scale),transformed[2]),ny=div(y,metrics.half_height);if(ny< -1.25f||ny>1.25f)return false;
    out.x=add(x,metrics.half_width);out.y=sub(metrics.half_height,y);return true;
}
std::int32_t bone_count(std::uint64_t object,BoneContext& c){
    std::uint64_t root;if(!c.plain_read(c.remote.handle(),c.remote.process(),object+0xae8,&root,8)||!root)return 0;
    std::array<std::uint8_t,0x4c> header;if(!c.remote.read(c.remote.handle(),c.remote.process(),root+0x1b8,header.data(),0x4c,nullptr,0))return 0;
    if(value<std::uint32_t>(header.data(),8)==value<std::uint32_t>(header.data(),0x34))return 0;
    auto table=value<std::uint64_t>(header.data(),0x40);if(!table)table=value<std::uint64_t>(header.data(),0x38);if(!table)return 0;
    struct Bone {std::int32_t order;std::uint64_t name;};std::array<Bone,512> bones;unsigned count=0;
    for(std::uint32_t i=0;i<value<std::uint32_t>(header.data(),0x48)&&count<512;++i){
        std::int32_t index;if(!c.remote.read(c.remote.handle(),c.remote.process(),table+std::uint64_t(i)*4,&index,4,nullptr,0))continue;
        while(index!=-1&&count<512){
            std::array<std::uint8_t,24> entry;const auto source=value<std::uint64_t>(header.data(),0)+std::uint64_t(std::int64_t(index))*24;
            if(!c.remote.read(c.remote.handle(),c.remote.process(),source,entry.data(),24,nullptr,0))break;
            bones[count++]={value<std::int32_t>(entry.data(),8),value<std::uint64_t>(entry.data(),0)};const auto next=value<std::int32_t>(entry.data(),16);if(index==next)break;index=next;
        }
    }
    for(unsigned i=0;i+1<count;++i)for(unsigned j=i+1;j<count;++j)if(bones[j].order>bones[i].order)std::swap(bones[i],bones[j]);
    std::array<char,64> name;for(unsigned i=0;i<count;++i)(void)object_catalog::read_name(c.names,std::uint32_t(bones[i].name),name.data(),c.remote,c.memory);
    return static_cast<std::int32_t>(count);
}
void actor_prepare_second(Actor& a,BoneContext& c){
    if(!byte(a,0x8c)||byte(a,0x8e)||!byte(a,0x89))return;
    if(byte(a,0x1e))read(a,c,get<std::uint64_t>(a,0x270)+0x10+std::uint64_t(get<std::uint32_t>(a,0x24))*0x30,12,0x278);
    else switch(byte(a,0x18)){
    case 10:read(a,c,get<std::uint64_t>(a,0x270)+0x40,12,0x278);read(a,c,get<std::uint64_t>(a,0x270)+0x100,12,0x284);break;
    case 11:read(a,c,get<std::uint64_t>(a,0x270)+0x190,12,0x278);break;
    case 12:if(byte(a,0x20)==1)series(a,c,kind12);else {series(a,c,generic1);selected(a,c,0xfd0);}break;
    case 14:series(a,c,kind14);break;
    case 13:if(c.consume.diagnostic)diagnose_bones(a,c);break;
    case 21:series(a,c,byte(a,0x20)==2?kind21_2:byte(a,0x20)==3?kind21_3:kind21_0);if(c.consume.diagnostic)diagnose_kind21(a,c);break;
    default:if(byte(a,0x20)==1){series(a,c,generic1);selected(a,c,0xfd0);}else {series(a,c,generic0);selected(a,c,0x1120);}break;
    }
    if(byte(a,0x19e))read(a,c,get<std::uint64_t>(a,0x188)+std::uint64_t(std::int64_t(get<std::int8_t>(a,0x194)))*8,8,0x178);
}
}
