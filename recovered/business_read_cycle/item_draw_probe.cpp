#include "item_draw.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;bool output;};
struct Context{
    neptune::frame_reads::State frame{};neptune::read_tasks::SelectedTask task{};neptune::reference_tasks::State references{};
    neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State clusters{};neptune::object_catalog::State catalog{};
    neptune::config::Storage options{};Q::ProjectionState projection{};neptune::frame_results::Outputs camera{};
    neptune::render_metrics::State metrics{};Q::SelectedProjectionState selected{};Q::DisplayParameters display{};
    Q::BusinessHotkeyState hotkeys{};Q::BoneState bones{};Q::ItemDrawState state{};
    std::array<neptune::reference_tasks::Node,2056> reference_nodes{};
    std::array<neptune::object_names::Entry,1040> catalog_nodes{};
    std::array<neptune::spatial_tasks::Node,16> spatial_nodes{};
    std::array<neptune::cluster_tasks::Node,4> cluster_nodes{};
    std::array<neptune::frame_reads::Secondary,8> secondary_nodes{};
    std::array<neptune::spatial_tasks::Node*,16> spatial_all{};
    std::array<neptune::cluster_tasks::Node*,4> cluster_all{};
    std::array<neptune::frame_reads::Secondary*,8> secondary_all{};
    std::array<std::uint64_t,64> item_refs{};
    std::array<std::array<float,3>,32> positions{};
    std::array<char16_t,1024> strings{};
    std::array<std::uint8_t,0x20000> draw{};std::vector<Field> fields;
    void schema(){
#define F(r,v,o) fields.push_back({B+(r),sizeof(v),&(v),o})
        F(0x2a60e0,options.values,false);F(0x2a545f,task.ready,false);F(0x2a6b00,task.invalid_a,false);F(0x2a6b60,task.invalid_b,false);F(0x2a6b70,task.result,false);
        F(0x2a6f10,references.buckets,false);F(0x2a7538,catalog.cache.buckets,false);F(0x2a6fb0,spatial.all,false);F(0x2a6f80,spatial.all_count,false);
        F(0x2a7128,clusters.all,false);F(0x2a6ff8,clusters.all_count,false);F(0x2a6f70,frame.secondary,false);F(0x2a6f3c,frame.secondary_count,false);
        F(0x2a64b0,frame.world.index_a,false);F(0x2a64b4,frame.world.index_b,false);F(0x2876e0,camera.position,false);F(0x2876ec,projection.x_scale,false);F(0x2876fc,projection.y_scale,false);F(0x287700,projection.matrix,false);
        F(0x2e8e68,metrics,false);F(0x2a7aa8,selected.position,false);F(0x2a7b58,display.colors,false);F(0x2a75a4,hotkeys.battle_mode,false);F(0x2a64f8,frame.entity.immediate,false);
        F(0x28eff4,catalog.language,false);F(0x2a75c0,hotkeys.last_message,true);F(0x2a7628,bones.projected,true);F(0x2a763c,state.distance,true);F(0x2a7640,state.count,true);
#undef F
#define A(r,v) fields.push_back({P+(r),sizeof(v),&(v),false})
        A(0,reference_nodes);A(0x20000,catalog_nodes);A(0x30000,spatial_nodes);A(0x31000,cluster_nodes);A(0x32000,secondary_nodes);
        A(0x33000,spatial_all);A(0x33100,cluster_all);A(0x33200,secondary_all);A(0x34000,item_refs);A(0x35000,positions);A(0x36000,strings);
#undef A
    }
    template<class T>void relocate(T*& value){auto address=reinterpret_cast<std::uintptr_t>(value);if(!address)return;for(auto& f:fields)if(f.address<=address&&address<f.address+f.size){value=reinterpret_cast<T*>(static_cast<std::uint8_t*>(f.data)+address-f.address);return;}}
    template<class T>void field_pointer(T& node,std::size_t offset){auto* p=neptune::frame_reads::load<void*>(node,offset);relocate(p);neptune::frame_reads::store(node,offset,p);}
    void relocate_all(){
        relocate(references.buckets);relocate(catalog.cache.buckets);relocate(spatial.all);relocate(clusters.all);relocate(frame.secondary);relocate(hotkeys.last_message);
        for(auto& n:reference_nodes)relocate(n.next);
        for(auto& n:catalog_nodes){relocate(n.name);relocate(n.secondary_name);relocate(n.next);}
        for(auto& p:spatial_all)relocate(p);
        for(auto& p:cluster_all)relocate(p);
        for(auto& p:secondary_all)relocate(p);
        for(auto& n:cluster_nodes){field_pointer(n,0x70);field_pointer(n,0x78);}for(auto& n:secondary_nodes)field_pointer(n,0x78);
        catalog.options=options.values.data()+0x120;
    }
    void original_message(){
        const std::array<std::uint32_t,10> rvas{0x175620,0x175630,0x1756e0,0x1756f0,0x175648,0x175658,0x175678,0x175688,0x1756a8,0x1756c0};
        const char16_t* const labels[]{u"盒子[%d]",u"Loot[%d]",u"空投[%d]",u"Airdrop[%d]",u"大空投[%d]",u"BigAirdrop[%d]",u"小空投[%d]",u"TinyAirdrop[%d]",u"胶囊空投[%d]",u"Capsules[%d]"};
        for(unsigned i=0;i<10;++i)if(hotkeys.last_message&&std::char_traits<char16_t>::compare(hotkeys.last_message,labels[i],std::char_traits<char16_t>::length(labels[i])+1)==0){hotkeys.last_message=reinterpret_cast<const char16_t*>(B+rvas[i]);return;}
        const auto p=reinterpret_cast<std::uintptr_t>(hotkeys.last_message);for(auto& f:fields){const auto begin=reinterpret_cast<std::uintptr_t>(f.data);if(begin<=p&&p<begin+f.size){hotkeys.last_message=reinterpret_cast<const char16_t*>(f.address+p-begin);return;}}
    }
};
void* allocate(void*,std::size_t n){return std::malloc(n);}void* reallocate(void*,void* p,std::size_t n){return std::realloc(p,n);}void fail(std::uint32_t){std::abort();}
std::int32_t remote_read(neptune::memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t){std::abort();}
}
extern "C" __declspec(dllexport) unsigned item_draw_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;out[i++]=f.output;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned item_draw_probe(std::uint8_t* packet,std::uint8_t* output,unsigned mode){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate_all();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
    const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
    Q::ItemDrawContext context{c.frame,c.task,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.state,writer};
    auto route=mode?Q::ItemListRoute::containers:Q::draw_spatial_items(context);if(route==Q::ItemListRoute::containers)route=Q::draw_containers(context);
    const auto used=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&used,4);std::memcpy(output+4,c.draw.data(),used);c.original_message();
    offset=0;for(auto& f:c.fields){if(f.output)std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return static_cast<unsigned>(route);
}
extern "C" __declspec(dllexport) unsigned item_enabled_probe(const void* item,const void* options,const void* selected){return Q::item_enabled(*static_cast<const neptune::object_names::Entry*>(item),*static_cast<const neptune::config::Storage*>(options),*static_cast<const neptune::read_tasks::SelectedTask*>(selected));}
