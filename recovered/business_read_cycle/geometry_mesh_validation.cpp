#include "geometry_mesh_validation.hpp"
#include "geometry_shape_stage.hpp"
#include <algorithm>
#include <cmath>
namespace neptune::business_read_cycle::geometry {
bool valid_mesh_indices16(const std::uint16_t* p,std::uint32_t n,std::uint32_t maximum){
    const auto packed=n&~7u;
    for(std::uint32_t i=0;i<packed;++i)if(p[i]>static_cast<std::uint16_t>(maximum))return false;
    for(auto i=packed;i<n;++i)if(p[i]>maximum)return false;
    return true;
}
bool valid_mesh_indices32(const std::uint32_t* p,std::uint32_t n,std::uint32_t maximum){
    for(std::uint32_t i=0;i<n;++i)if(p[i]>maximum)return false;
    return true;
}
std::uint32_t geometry_index_signature(const std::uint16_t* p,std::uint16_t count){
    const auto stride=std::max(static_cast<unsigned>(count>>4),1u);std::uint32_t value=0;
    for(std::uint16_t index=0;index<count;index=static_cast<std::uint16_t>(index+stride))value=131u*value+p[index];
    return value;
}
const TransferPayload* find_geometry_transfer(const Table& registry,std::uint32_t key,const std::uint16_t* indices){
    const auto* found=find_binding(registry,key);if(!found)return nullptr;
    const auto* group=reinterpret_cast<const TransferGroup*>(found);
    const auto signature=geometry_index_signature(indices,static_cast<std::uint16_t>(key>>16));
    const auto* chunk=find_binding(group->chunks,signature);
    return chunk?reinterpret_cast<const TransferPayload*>(reinterpret_cast<const std::uint8_t*>(chunk)+24):nullptr;
}
void validate_geometry_mesh_payloads(MeshValidationTables t,std::uint64_t now,const Memory& nodes,const MeshHeap& heap){
    for(auto* node=t.pending_shapes.head->next;node!=t.pending_shapes.head;){
        if(at<std::uint8_t>(*node,280)!=0){node=node->next;continue;}
        const auto type=at<std::uint32_t>(*node,152);bool valid=true,unchanged=false;
        if(type==5){
            const auto indices=at<std::uint32_t>(*node,424),vertices=at<std::uint32_t>(*node,312);const bool narrow=at<std::uint8_t>(*node,428)!=0;
            valid=at<std::uint32_t>(*node,288)==indices*(narrow?2u:4u)&&at<std::uint32_t>(*node,292)==12*vertices;
            if(valid){const auto* p=at<const float*>(*node,304);for(std::uint32_t i=0;i<vertices*3;++i)if(!(std::fabs(p[i])<1e9f)){valid=false;break;}}
            if(valid)valid=narrow?valid_mesh_indices16(at<const std::uint16_t*>(*node,416),indices,vertices-1):valid_mesh_indices32(at<const std::uint32_t*>(*node,416),indices,vertices-1);
            if(valid&&narrow){
                const auto key=(vertices&0xffffu)|((indices&0xffffu)<<16);
                const auto* transfer=find_geometry_transfer(t.transfers,key,at<const std::uint16_t*>(*node,416));
                if(transfer){
                    if(transfer->data){
                        put(*node,416,transfer->data);put(*node,424,transfer->count);
                        auto* resized=heap.resize(heap.memory.user,at<void*>(*node,304),12*std::size_t(at<std::uint32_t>(*node,312))+4);
                        put(*node,304,resized);put(*node,296,resized);
                    }else{
                        auto* expiry=shape_expiry_entry(t.shape_expiry,at<std::uint64_t>(*node,16),nodes);put(*expiry,24,now+15000);valid=false;
                    }
                }else{
                    auto* data=at<std::uint8_t*>(*node,416);
                    for(std::int64_t i=static_cast<std::int32_t>(indices-1);i>=0;--i){std::uint16_t value;std::memcpy(&value,data+i*2,2);const std::uint32_t expanded=value;std::memcpy(data+i*4,&expanded,4);}
                }
            }
        }else if(type==6){
            const auto count=at<std::uint32_t>(*node,428);valid=at<std::uint32_t>(*node,292)==count*4;
            if(valid&&at<std::uint8_t>(*node,32)!=0){
                const auto* cached=shape_entry(t.cached_shapes,at<std::uint64_t>(*node,16),nodes).first;
                const auto* mesh=find_mesh(t.cached_meshes,at<std::uint64_t>(*cached,208));
                unchanged=mesh&&at<std::uint32_t>(*mesh,224)==count&&std::memcmp(at<const void*>(*mesh,208),at<const void*>(*node,456),4*std::size_t(count))==0;
            }
            if(valid&&!unchanged){
                std::uint32_t index=0;auto* vertices=at<float*>(*node,304);const auto* data=at<const std::uint8_t*>(*node,456);
                for(std::uint32_t row=0;row<at<std::uint32_t>(*node,376);++row)for(std::uint32_t col=0;col<at<std::uint32_t>(*node,380);++col){
                    std::int16_t height;std::memcpy(&height,data+std::size_t(index)*4,2);
                    vertices[std::size_t(index)*3]=static_cast<float>(row);vertices[std::size_t(index)*3+1]=static_cast<float>(height);vertices[std::size_t(index)*3+2]=static_cast<float>(col);++index;
                }
            }
        }
        if(!valid||unchanged){
            heap.memory.release(heap.memory.user,at<void*>(*node,296));
            if(!valid&&at<std::uint8_t>(*node,32)!=0)invalid_shape_entry(t.invalid_shapes,at<std::uint64_t>(*node,16),nodes);
            node=erase_shape_entry(t.pending_shapes,reinterpret_cast<Shape*>(node),nodes);
        }else node=node->next;
    }
}
}
