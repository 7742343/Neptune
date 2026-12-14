#include "geometry_publication.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
std::uint64_t fp(float v){return std::bit_cast<std::uint64_t>(static_cast<double>(v));}
std::uint64_t pointer(const void* value){return reinterpret_cast<std::uintptr_t>(value);}
template<class... A> void line(PublicationContext& c,unsigned index,const char16_t* format,A... values){
    const std::array<std::uint64_t,sizeof...(A)> arguments{static_cast<std::uint64_t>(values)...};
    const draw::Point position{c.metrics.half_width,add(c.metrics.half_height,100.0f+static_cast<float>(index)*30.0f)};
    draw::formatted_text(c.writer,position,0xff00e6fe,0,0xff222222,c.metrics.font_sizes[2],0x400,format,arguments.data());
}
void export_mesh(PublicationContext& c,const Mesh& mesh,const char16_t* source,bool dynamic){
    const auto* vertices=at<const float*>(mesh,0x20);const auto vertex_count=at<std::uint32_t>(mesh,0x28);
    const auto* indices=at<const std::uint32_t*>(mesh,0xa8);const auto index_count=at<std::uint32_t>(mesh,0xb0);
    auto* path=static_cast<char*>(c.memory.allocate(c.memory.user,0x104));
    const std::uint64_t path_args[]{pointer(c.directory),pointer(dynamic?"DYN":"STA"),vertex_count,index_count,sample_indices(indices,index_count)};
    text_ansi::format(path,"%s\\%s_%u_%u_%u.obj",path_args);
    const auto capacity=(std::uint64_t{vertex_count}+1)*0x40+(std::uint64_t{index_count}/3)*0x30;
    auto* data=static_cast<char*>(c.memory.allocate(c.memory.user,static_cast<std::size_t>(capacity)));
    std::uint32_t length=0;
    for(std::uint32_t i=0;i<vertex_count;++i){
        const auto* v=vertices+static_cast<std::size_t>(i)*3;
        const std::uint64_t arguments[]{fp(v[0]),fp(v[1]),fp(v[2])};
        length+=text_ansi::format(data+length,"v %f %f %f\n",arguments);
    }
    for(std::uint32_t i=2;i<index_count;i+=3){
        const std::uint64_t arguments[]{indices[i-2]+1u,indices[i-1]+1u,indices[i]+1u};
        length+=text_ansi::format(data+length,"f %u %u %u\n",arguments);
    }
    config::write_whole_file(c.files,path,data,length);
    const std::uint64_t message_args[]{pointer(source),vertex_count,index_count,sample_indices(indices,index_count)};
    // The original posts this message even if B4D04 fails. Keep that behavior.
    messages::post(c.messages,c.message_api,0,u"模型%s_%u_%u_%u.obj导出成功",message_args);
    c.memory.release(c.memory.user,data);c.memory.release(c.memory.user,path);c.hotkeys.export_requested=0;
}
void debug_model(PublicationContext& c,const std::array<float,3>& camera){
    RayHit dynamic_ray{},static_ray{};
    auto cast=[&](RayHit& ray,bool second){
        const auto length=root(c.state.distance_squared);
        const std::array<float,3> end{add(mul(length,c.state.direction[0]),camera[0]),add(mul(length,c.state.direction[1]),camera[1]),add(mul(length,c.state.direction[2]),camera[2])};
        raycast(camera.data(),end.data(),ray,second,c.scenes,c.intersect,c.state.origin);
    };
    cast(dynamic_ray,true);
    auto* dynamic_binding=dynamic_ray.words[18]==0xffffffff?nullptr:find_binding(c.caches.source[1].bindings,dynamic_ray.words[19]);
    cast(static_ray,false);
    auto* static_binding=static_ray.words[18]==0xffffffff?nullptr:find_binding(c.caches.source[0].bindings,static_ray.words[19]);
    if(!dynamic_binding&&!static_binding)return;
    const bool dynamic=dynamic_binding!=nullptr;const auto* binding=dynamic?dynamic_binding:static_binding;
    auto& cache=c.caches.source[dynamic?1:0];
    auto* body=body_entry(cache.bodies,binding->object,c.memory).first;
    auto* shape=shape_entry(cache.shapes,binding->object.shape,c.memory).first;
    auto* mesh=find_mesh(cache.meshes,at<std::uint64_t>(*shape,0xd0));
    if(!mesh||at<std::int32_t>(*shape,0x98)!=5)return;
    const auto* source=dynamic?u"DYN":u"STA";
    if(c.hotkeys.export_requested)export_mesh(c,*mesh,source,dynamic);
    const auto vertex_count=at<std::uint32_t>(*mesh,0x28);const auto index_count=at<std::uint32_t>(*mesh,0xb0);
    const auto* vertices=at<const float*>(*mesh,0x20);const auto* indices=at<const std::uint32_t*>(*mesh,0xa8);
    auto* transformed=static_cast<float*>(c.memory.allocate(c.memory.user,static_cast<std::size_t>(vertex_count)*12+4));
    const auto matrix=at<std::array<float,12>>(*body,0x3c);
    for(std::uint32_t i=0;i<vertex_count;++i){
        const auto* v=vertices+static_cast<std::size_t>(i)*3;auto* p=transformed+static_cast<std::size_t>(i)*3;
        p[0]=add(add(mul(v[1],matrix[3]),mul(v[0],matrix[0])),add(mul(v[2],matrix[6]),matrix[9]));
        p[2]=add(add(mul(v[1],matrix[5]),mul(v[0],matrix[2])),add(mul(v[2],matrix[8]),matrix[11]));
        p[1]=add(add(mul(v[1],matrix[4]),mul(v[0],matrix[1])),add(mul(v[2],matrix[7]),matrix[10]));
    }
    auto* screen=static_cast<draw::Point*>(c.memory.allocate(c.memory.user,static_cast<std::size_t>(vertex_count)*8));
    for(std::uint32_t i=0;i<vertex_count;++i){
        const auto* p=transformed+static_cast<std::size_t>(i)*3;
        const std::array<float,3> relative{sub(p[0],c.state.origin[0]),sub(p[1],c.state.origin[1]),sub(p[2],c.state.origin[2])};
        c.project(c.projection_user,relative.data(),screen[i]);
    }
    draw::op12(c.writer,screen,indices,vertex_count,index_count,0xffe5f2f1,1.0f);
    c.memory.release(c.memory.user,screen);c.memory.release(c.memory.user,transformed);
    line(c,0,u"Src:%s Body:%p Shape:%p",pointer(source),binding->object.body,binding->object.shape);
    line(c,1,u"Type:%d Flags:0x%X Ctrl:0x%08X",at<std::uint32_t>(*shape,0x98),at<std::uint8_t>(*shape,0x90),at<std::uint32_t>(*shape,0x38));
    line(c,2,u"Mesh:%p V=%u I=%u Tri=%u Shapes=%llu Small=%d",at<std::uint64_t>(*shape,0xd0),vertex_count,index_count,index_count/3,at<std::uint64_t>(*mesh,0xf8),at<std::uint8_t>(*mesh,0xb4)!=0);
    line(c,3,u"BodyRefs:%llu MeshFlags:0x%02X",at<std::uint64_t>(*shape,0xe8),at<std::uint8_t>(*shape,0xb8));
    line(c,4,u"Scale:%.3f, %.3f, %.3f",fp(at<float>(*shape,0x9c)),fp(at<float>(*shape,0xa0)),fp(at<float>(*shape,0xa4)));
    line(c,5,u"Pos:%.1f, %.1f, %.1f",fp(at<float>(*body,0x48)),fp(at<float>(*body,0x58)),fp(at<float>(*body,0x68)));
    const auto& hit=dynamic?dynamic_ray:static_ray;
    line(c,6,u"Hit:t=%.1f prim=%u uv=(%.2f,%.2f)",fp(mul(root(c.state.distance_squared),std::bit_cast<float>(hit.words[8]))),hit.words[17],fp(std::bit_cast<float>(hit.words[15])),fp(std::bit_cast<float>(hit.words[16])));
    line(c,7,u"Time:cg.ts=%llu ug.lrt=%llu rc(cg/ug)=%d/%d",at<std::uint64_t>(*body,0x88),at<std::uint64_t>(*shape,0x28),at<std::uint8_t>(*body,0x80)!=0,at<std::uint8_t>(*shape,0x20)!=0);
    line(c,8,u"Q:0x%08X 0x%08X 0x%08X 0x%08X",at<std::uint32_t>(*shape,0x50),at<std::uint32_t>(*shape,0x54),at<std::uint32_t>(*shape,0x58),at<std::uint32_t>(*shape,0x5c));
    line(c,9,u"S:0x%08X 0x%08X 0x%08X 0x%08X",at<std::uint32_t>(*shape,0x60),at<std::uint32_t>(*shape,0x64),at<std::uint32_t>(*shape,0x68),at<std::uint32_t>(*shape,0x6c));
}
}
void publish(PublicationContext& c,std::uint64_t world,std::uint64_t member,const std::array<float,3>& origin,
             const std::array<float,3>& camera,const std::array<float,3>& direction,std::uint8_t allow_static,std::uint8_t allow_dynamic){
    auto& s=c.state;if(!s.enabled)return;
    // Local policy: no crashReport-response dependency (native 285C4..285DA).
    // Do not synthesize 287683, world validity or ready. The actual world task
    // and original invalid-origin check still govern publication below.
    if(!c.world_valid)return;
    s.world=world;s.world_member=member;s.origin=origin;
    if(s.origin[0]==-1.0f&&s.origin[1]==-1.0f&&s.origin[2]==0.0f){s.ready=0;return;}
    s.ready=1;s.camera[0]=add(camera[0],s.origin[0]);s.camera[1]=add(camera[1],s.origin[1]);s.camera[2]=add(camera[2],s.origin[2]);
    s.direction=direction;s.allow_static=allow_static;s.allow_dynamic=allow_dynamic;
    if(c.diagnostic&&c.hotkeys.render_model)debug_model(c,camera);
}
}
