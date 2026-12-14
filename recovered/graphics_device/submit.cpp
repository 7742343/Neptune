#include "graphics_device.hpp"
#include <cstring>
namespace neptune::graphics {
namespace {std::int64_t difference(const void* a,const void* b){const auto u=reinterpret_cast<std::uintptr_t>(a)-reinterpret_cast<std::uintptr_t>(b);std::int64_t n;std::memcpy(&n,&u,8);return n;}}
void submit(State& s,const geometry::Buffers& b,SubmitOptions options){
    const auto vertex_bytes=static_cast<std::uint64_t>((difference(b.vertex_cursor,b.vertex_base)/20)*20);
    const auto index_bytes=static_cast<std::uint64_t>(difference(b.index_cursor,b.index_base))&~3ULL;
    auto clear=[&](){s.context->OMSetRenderTargets(1,&s.target,nullptr);const float color[]={0,0,0,options.transparent_background?0.0f:1.0f};s.context->ClearRenderTargetView(s.target,color);};
    if(!vertex_bytes || !index_bytes || !ensure_buffers(s,b)){clear();return;}
    D3D11_MAPPED_SUBRESOURCE mapped;
    if(FAILED(s.context->Map(s.vertices,0,D3D11_MAP_WRITE_DISCARD,0,&mapped))){clear();return;}
    std::memcpy(mapped.pData,b.vertex_base,static_cast<std::size_t>(vertex_bytes));s.context->Unmap(s.vertices,0);
    if(FAILED(s.context->Map(s.indices,0,D3D11_MAP_WRITE_DISCARD,0,&mapped))){clear();return;}
    std::memcpy(mapped.pData,b.index_base,static_cast<std::size_t>(index_bytes));s.context->Unmap(s.indices,0);
    s.context->IASetInputLayout(s.layout);const UINT stride=20,offset=0;s.context->IASetVertexBuffers(0,1,&s.vertices,&stride,&offset);s.context->IASetIndexBuffer(s.indices,DXGI_FORMAT_R32_UINT,0);
    s.context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);s.context->VSSetConstantBuffers(0,1,&s.projection);s.context->VSSetShader(s.vertex_shader,nullptr,0);
    const auto feature=static_cast<std::int32_t>(s.feature_level);
    if(feature>=0xb000){s.context->HSSetShader(nullptr,nullptr,0);s.context->DSSetShader(nullptr,nullptr,0);}
    if(feature>=0xa000){s.context->GSSetShader(nullptr,nullptr,0);s.context->SOSetTargets(0,nullptr,nullptr);}
    s.context->RSSetState(s.raster);s.context->RSSetViewports(1,&s.viewport);s.context->RSSetScissorRects(1,&s.scissor);
    s.context->PSSetShaderResources(0,1,&s.view);s.context->PSSetShader(s.pixel_shader,nullptr,0);s.context->PSSetSamplers(0,1,&s.sampler);
    clear();s.context->OMSetBlendState(s.blend,nullptr,0xffffffffu);s.context->OMSetDepthStencilState(s.depth,0);
    auto count=static_cast<UINT>(index_bytes>>2);if(!options.draw_flag && !options.login_mode)count>>=1;
    s.context->DrawIndexed(count,0,0);
}
}
