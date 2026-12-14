#include "resources.hpp"
#include "../render_selection/original_data.hpp"
#include <d3dcompiler.h>
#include <fstream>
#include <stdexcept>

namespace neptune::application {
namespace {
std::string utf8_path(const std::filesystem::path& path){
    const auto text=path.u8string();return {text.begin(),text.end()};
}
std::vector<std::uint8_t> read(const std::filesystem::path& path){
    std::ifstream stream(path,std::ios::binary);
    if(!stream)throw std::runtime_error("Cannot read local resource: "+utf8_path(path));
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream),{}};
    if(stream.bad()||bytes.empty())throw std::runtime_error("Incomplete local resource: "+utf8_path(path));
    return bytes;
}
struct Blob {ID3DBlob* value=nullptr;~Blob(){if(value)value->Release();}};
std::vector<std::uint8_t> compile(const std::filesystem::path& path,const char* profile){
    const auto source=read(path);Blob output,errors;
    const auto name=utf8_path(path);
    const auto status=D3DCompile(source.data(),source.size(),name.c_str(),nullptr,nullptr,
        "main",profile,0,0,&output.value,&errors.value);
    if(FAILED(status)){
        const std::string detail=errors.value?std::string(static_cast<const char*>(errors.value->GetBufferPointer()),
            errors.value->GetBufferSize()):std::to_string(static_cast<std::uint32_t>(status));
        throw std::runtime_error("Cannot compile local shader "+name+": "+detail);
    }
    const auto* data=static_cast<const std::uint8_t*>(output.value->GetBufferPointer());
    return {data,data+output.value->GetBufferSize()};
}
}
Resources::Resources(const std::filesystem::path& package,resource_core::FailurePolicy& failures)
    :archive_(read(package/"assets/Asserts.local.dat")),
     font_(read(package/"assets/fonts/nepfont.decoded.ttf")),
     vertex_(compile(package/"shaders/ui_vertex.hlsl","vs_4_0")),
     pixel_(compile(package/"shaders/ui_pixel.hlsl","ps_4_0")){
    const auto archive=resource_core::AssertsArchive::parse({archive_.data(),archive_.size()},failures);
    for(const auto& entry:archive.entries()){
        if(!entry.is_png)throw std::runtime_error("The offline texture archive must contain only PNG assets");
        ++png_count_;
    }
}
void Resources::bind(render_session::Inputs& input)const noexcept{
    input.png_archive={archive_.data(),archive_.size()};
    input.shaders={{vertex_.data(),vertex_.size()},{pixel_.data(),pixel_.size()}};
    input.themes=render_selection::original_themes.data();
}
}
