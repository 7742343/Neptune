#include "item_draw.hpp"
#include <bit>
#include <cstring>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& options,std::uint32_t rva){T value;std::memcpy(&value,options.values.data()+rva-0x2a60e0,sizeof(value));return value;}
template<class T>T entry(const object_names::Entry& e,std::size_t offset){T value;std::memcpy(&value,reinterpret_cast<const std::uint8_t*>(&e)+offset,sizeof(value));return value;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float ceiling(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(value),10));}
float integer(std::int32_t value){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(value)));}
std::int32_t increment(std::int32_t value){return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(value)+1);}
std::int32_t distance(float x,float y,float z){return _mm_cvttss_si32(_mm_div_ss(_mm_sqrt_ss(_mm_set_ss(add(add(mul(y,y),mul(x,x)),mul(z,z)))),_mm_set_ss(100.0f)));}
std::uint64_t pointer(const void* value){return reinterpret_cast<std::uintptr_t>(value);}
void plain(ItemDrawContext& c,const draw::Point& point,std::uint32_t color,float size,const char16_t* name){draw::text(c.writer,point,color,0xff222222,0,size,0x200,name);}
void name_distance(ItemDrawContext& c,const draw::Point& point,std::uint32_t color,float size,const char16_t* name){const std::uint64_t args[]{pointer(name),static_cast<std::uint32_t>(c.state.distance)};draw::formatted_text(c.writer,point,color,0xff222222,0,size,0x200,u"%s[%d]",args);}
void icon(ItemDrawContext& c,std::uint32_t id,const draw::Point& point,float size){draw::op0e(c.writer,id,point,{0,size},{std::bit_cast<float>(0x7f7fffffu),size},0xffe5f2f1,1,0);}
struct Group {
    std::array<float,3> previous{};std::uint8_t active{};std::int32_t count{};
    float font_size,line_step,icon_size,baseline,icon_step;
};
void group_entry(ItemDrawContext& c,Group& group,const object_names::Entry& item){ //346B8
    const auto color=item_color(entry<std::uint32_t>(item,8),c.display);
    const auto mode=option<std::uint16_t>(c.options,0x2a6276);
    const auto& screen=c.bones.projected;
    if(!mode){
        if(!group.count)name_distance(c,screen,color,group.font_size,item.name);
        else plain(c,{screen.x,sub(screen.y,mul(integer(group.count),group.line_step))},color,group.font_size,item.name);
        return;
    }
    if(mode!=1&&mode!=2)return;
    if(mode==1&&!group.count){
        const draw::Point point{add(ceiling(group.icon_size),screen.x),add(ceiling(sub(group.icon_size,group.baseline)),screen.y)};
        const std::uint64_t arg=static_cast<std::uint32_t>(c.state.distance);
        draw::formatted_text(c.writer,point,color,0xff222222,0,group.font_size,0x200,u"[%d]",&arg);
    }
    const auto id=entry<std::uint32_t>(item,option<std::uint8_t>(c.options,0x2a6278)?16:12);
    const draw::Point point{screen.x,sub(screen.y,mul(integer(group.count),group.icon_step))};
    if(mode==1){if(id)icon(c,id,point,group.icon_size);else plain(c,point,color,group.font_size,item.name);return;}
    if(id)icon(c,id,point,group.icon_size);
    const draw::Point label{add(point.x,group.icon_size),add(mul(sub(group.icon_size,group.baseline),0.5f),point.y)};
    if(!group.count)name_distance(c,label,color,group.font_size,item.name);else plain(c,label,color,group.font_size,item.name);
}
void grouped_item(ItemDrawContext& c,Group& group,std::uint64_t reference,const std::array<float,3>& source){ //34A70
    const auto id=item_reference(c.references,reference);if(!id)return;
    const auto* item=object_catalog::lookup(c.catalog,id,c.remote,c.memory);if(!item_enabled(*item,c.options,c.selected_task))return;
    const std::array<float,3> point{sub(source[0],integer(std::bit_cast<std::int32_t>(c.frame.world.index_a))),sub(source[1],integer(std::bit_cast<std::int32_t>(c.frame.world.index_b))),source[2]};
    const auto x=sub(point[0],group.previous[0]),y=sub(point[1],group.previous[1]),z=sub(point[2],group.previous[2]);
    if(!group.active||add(add(mul(y,y),mul(x,x)),mul(z,z))>90000.0f||std::bit_cast<float>(std::bit_cast<std::uint32_t>(z)&0x7fffffffu)>30.0f){
        c.state.distance=distance(sub(point[0],c.selected.position[0]),sub(point[1],c.selected.position[1]),sub(point[2],c.selected.position[2]));
        if(c.state.distance>option<std::int16_t>(c.options,0x2a626a)||!project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics)){group.active=0;return;}
        group.active=1;group.previous=point;group.count=0;
    }
    group_entry(c,group,*item);group.count=increment(group.count);
}
const char16_t* container_name(std::uint8_t type,std::int32_t language){
    static constexpr const char16_t* texts[5][2]={{u"盒子[%d]",u"Loot[%d]"},{u"空投[%d]",u"Airdrop[%d]"},{u"大空投[%d]",u"BigAirdrop[%d]"},{u"小空投[%d]",u"TinyAirdrop[%d]"},{u"胶囊空投[%d]",u"Capsules[%d]"}};
    return texts[type-25][language!=0];
}
}
std::uint32_t item_reference(const reference_tasks::State& state,std::uint64_t address){
    const auto index=static_cast<std::uint32_t>(((address>>3)*0x1b97f4a7c15ull)>>32)&2047u;
    for(auto* n=state.buckets+index;n;n=n->next)if(n->address==address)return n->result;
    return 0;
}
std::uint8_t item_enabled(const object_names::Entry& e,const config::Storage& options,const read_tasks::SelectedTask& selected){
    if(e.kind!=22)return 0;
    const auto tag=e.reserved_06;const bool attachment=(tag&0x80)!=0;
    if(!(attachment&&option<std::uint8_t>(options,0x2a628a)&&option<std::uint8_t>(options,0x2a628e))&&!*reinterpret_cast<const std::uint8_t*>(e.secondary_name))return 0;
    const bool exempt=static_cast<std::uint16_t>(tag-7)<=5||(tag&&!(tag&255));
    if(option<std::uint8_t>(options,0x2a6286)&&selected.ready&&!exempt)return 0;
    if(tag){
        if(tag<=11){if(option<std::uint8_t>(options,0x2a6287))return selected.invalid_b[tag-1];}
        else if(attachment){if(option<std::uint8_t>(options,0x2a628a))return static_cast<std::uint8_t>((selected.result>>(tag&63))&1);}
        else if(!(tag&255)&&option<std::uint8_t>(options,0x2a627c))return selected.invalid_a[(tag>>12)+((tag>>8)&15)*6-7];
    }
    return 1;
}
std::uint32_t item_color(std::uint32_t color,const DisplayParameters& display){
    switch(color){case 0xff1a86e0:return display.colors[3];case 0xffa6a3a1:return display.colors[0];case 0xffc1b750:return display.colors[1];case 0xffdca333:return display.colors[2];default:return color;}
}
ItemListRoute draw_spatial_items(ItemDrawContext& c){
    Group group;group.font_size=integer(option<std::int16_t>(c.options,0x2a6274));
    group.baseline=ceiling(div(mul(group.font_size,c.metrics.line_heights[1]),c.metrics.font_sizes[1]));group.line_step=ceiling(group.baseline);
    group.icon_size=div(mul(mul(mul(c.metrics.line_heights[2],1.5f),c.metrics.height_scale),integer(option<std::int16_t>(c.options,0x2a627a))),100.0f);
    group.icon_step=ceiling(mul(group.icon_size,0.9f));
    for(std::int32_t i=0;i<c.spatial.all_count;++i){const auto* n=c.spatial.all[i];grouped_item(c,group,frame_reads::load<std::uint64_t>(*n,0x30),frame_reads::load<std::array<float,3>>(*n,0x20));}
    for(std::int32_t i=0;i<c.clusters.all_count;++i){const auto* n=c.clusters.all[i];
        for(std::int32_t j=0;j<frame_reads::load<std::int32_t>(*n,0xb8);++j){const auto* refs=frame_reads::load<const std::uint64_t*>(*n,0x70);const auto* points=frame_reads::load<const std::array<float,3>*>(*n,0x78);grouped_item(c,group,refs[j],points[j]);}
    }
    if(c.hotkeys.battle_mode)return c.frame.entity.immediate?ItemListRoute::immediate:ItemListRoute::primary;
    return c.frame.entity.immediate?ItemListRoute::immediate:ItemListRoute::containers;
}
ItemListRoute draw_containers(ItemDrawContext& c){
    const float air_size=integer(option<std::int16_t>(c.options,0x2a623e)),loot_size=integer(option<std::int16_t>(c.options,0x2a624e));
    const float air_step=ceiling(div(mul(air_size,c.metrics.line_heights[1]),c.metrics.font_sizes[1])),loot_step=ceiling(div(mul(loot_size,c.metrics.line_heights[1]),c.metrics.font_sizes[1]));
    const float scale=mul(mul(c.metrics.line_heights[1],1.5f),c.metrics.height_scale);
    const float air_icon=div(mul(integer(option<std::int16_t>(c.options,0x2a6244)),scale),100.0f),loot_icon=div(mul(integer(option<std::int16_t>(c.options,0x2a6254)),scale),100.0f);
    // 573D9 bypasses the 578EC immediate-mode recheck when the list is empty.
    if(c.frame.secondary_count<=0)return ItemListRoute::primary;
    for(std::int32_t i=0;i<c.frame.secondary_count;++i){auto* n=c.frame.secondary[i];
        const auto source=frame_reads::load<std::array<float,3>>(*n,0x50);
        const std::array<float,3> point{sub(source[0],integer(std::bit_cast<std::int32_t>(c.frame.world.index_a))),sub(source[1],integer(std::bit_cast<std::int32_t>(c.frame.world.index_b))),source[2]};
        // The container path orders x^2+y^2 rather than the grouped path's y^2+x^2.
        const auto x=sub(c.selected.position[0],point[0]),y=sub(c.selected.position[1],point[1]),z=sub(c.selected.position[2],point[2]);
        c.state.distance=_mm_cvttss_si32(_mm_div_ss(_mm_sqrt_ss(_mm_set_ss(add(add(mul(x,x),mul(y,y)),mul(z,z)))),_mm_set_ss(100)));
        const auto type=frame_reads::load<std::uint8_t>(*n,12);if(type<25||type>29)continue;
        const bool loot=type==25;
        const auto maximum=option<std::int16_t>(c.options,loot?0x2a61ca:type==28?0x2a61c8:0x2a61c6);
        const auto enabled=option<std::uint8_t>(c.options,loot?0x2a624c:0x2a623a);
        const auto alternate=option<std::uint8_t>(c.options,loot?0x2a6252:0x2a6242);
        const auto image=option<std::uint16_t>(c.options,loot?0x2a6250:0x2a6240);
        const auto size=loot?loot_size:air_size,step=loot?loot_step:air_step,icon_size=loot?loot_icon:air_icon;
        const auto color=loot?0xff00e6feu:c.display.colors[8];c.hotkeys.last_message=container_name(type,c.catalog.language);
        if(c.state.distance>maximum||!project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const std::uint64_t arg=static_cast<std::uint32_t>(c.state.distance);
        draw::formatted_text(c.writer,c.bones.projected,color,0xff222222,0,size,0x200,c.hotkeys.last_message,&arg);
        if(!enabled)continue;
        c.state.count=0;
        for(;;){
            for(std::int32_t j=0;j<frame_reads::load<std::int32_t>(*n,0x80);++j){
                const auto* references=frame_reads::load<const std::uint64_t*>(*n,0x78);const auto id=item_reference(c.references,references[j]);if(!id)continue;
                const auto* item=object_catalog::lookup(c.catalog,id,c.remote,c.memory);if(!item_enabled(*item,c.options,c.selected_task))continue;
                const auto item_tint=item_color(entry<std::uint32_t>(*item,8),c.display);c.state.count=increment(c.state.count);
                if(!image){plain(c,{c.bones.projected.x,sub(c.bones.projected.y,mul(integer(c.state.count),step))},item_tint,size,item->name);continue;}
                const auto texture=entry<std::uint32_t>(*item,alternate?16:12);const auto icon_step=ceiling(mul(icon_size,0.9f)),offset=ceiling(mul(icon_size,0.1f));
                const auto y_pos=sub(c.bones.projected.y,mul(integer(c.state.count),icon_step));
                if(texture)icon(c,texture,{c.bones.projected.x,sub(y_pos,offset)},icon_size);
                else plain(c,{c.bones.projected.x,add(y_pos,offset)},item_tint,size,item->name);
            }
            if(frame_reads::load<std::uint8_t>(*n,12)!=29||i+1>=c.frame.secondary_count)break;
            auto* next=c.frame.secondary[i+1];const auto here=frame_reads::load<std::array<float,3>>(*n,0x50),there=frame_reads::load<std::array<float,3>>(*next,0x50);
            if(here[0]!=there[0]||here[1]!=there[1]||here[2]!=there[2])break;
            ++i;n=next;
        }
    }
    return c.frame.entity.immediate?ItemListRoute::immediate:ItemListRoute::primary;
}
}

