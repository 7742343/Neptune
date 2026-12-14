#pragma once
#include "../render_runtime/render_runtime.hpp"
#include "../startup_core/startup_core.hpp"
#include <filesystem>
#include <vector>

namespace neptune::application {
// Offline, process-lifetime storage for the recovered PNGs/font/HLSL. This
// replaces resource downloading, not the real renderer or its error paths.
// Construct before renderer and keep alive through the final render worker.
class Resources {
    std::vector<std::uint8_t> archive_,font_,vertex_,pixel_;
    std::size_t png_count_=0;
public:
    Resources(const std::filesystem::path& package,resource_core::FailurePolicy&);
    Resources(const Resources&)=delete;
    Resources& operator=(const Resources&)=delete;
    Resources(Resources&&)=delete;
    Resources& operator=(Resources&&)=delete;
    void bind(render_session::Inputs&)const noexcept;
    startup_core::ByteView font()const noexcept{return {font_.data(),font_.size()};}
    std::size_t png_count()const noexcept{return png_count_;}
};
}
