#include "actor_annotations.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::Actor actor{};Q::Identity identity{};neptune::config::Storage options{};Q::ActorTextMetrics metrics{};Q::BoneState bones{};Q::ItemDrawState items{};
    std::int64_t now{};neptune::draw::Point point{};float scale{},height{},length{};std::uint32_t below{},color{};
    std::array<std::uint8_t,0x4000> draw;std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a60e0,options.values);F(0x2c3e54,metrics);F(0x2a7628,bones.projected);F(0x2a763c,items.distance);F(0x2876b0,now);
#undef F
        fields.push_back({P,sizeof(actor),&actor});fields.push_back({P+0x1000,sizeof(identity),&identity});
        fields.push_back({P+0x2000,sizeof(point),&point});fields.push_back({P+0x2008,4,&scale});fields.push_back({P+0x200c,4,&height});fields.push_back({P+0x2010,4,&length});fields.push_back({P+0x2014,4,&below});fields.push_back({P+0x2018,4,&color});
    }
};
}
extern "C" __declspec(dllexport) unsigned actor_annotations_schema(std::uint64_t* output){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){output[i++]=f.address;output[i++]=f.size;output[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) void actor_annotations_probe(unsigned mode,std::uint8_t* data,std::uint8_t* output,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,data+offset,f.size);offset+=f.size;}
    c.draw.fill(0xa5);neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
    Q::ActorAnnotationContext context{c.options,c.metrics,c.bones,c.items,c.now,writer};const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(mode==0)Q::draw_actor_health(c.actor,c.point,c.below!=0,c.length,context);
    else if(mode==1)Q::draw_actor_damage(c.actor,c.point,c.scale,c.height,context);
    else if(mode==2)Q::draw_actor_level(c.identity,c.color,c.below!=0,context);
    else Q::draw_actor_distance(c.actor,c.identity,c.color,c.below!=0,context);
    _mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&size,4);std::memcpy(output+4,c.draw.data(),size);
    offset=0;for(auto& f:c.fields){std::memcpy(data+offset,f.data,f.size);offset+=f.size;}
}
