#pragma once
#include "../badges/badges.hpp"
namespace neptune::draw {
struct RenderContext {
    geometry::Buffers& buffers;
    font::FontCache& font;
    geometry::TextScratch& text_scratch;
    const geometry::LineTextures& line_textures;
    const resource_core::TextureIndex& textures;
    const geometry::DrawFailures& failures;
    float display_scale;
};
// A3B08. Consume the latest original frame and all opcodes 1..19. A zero
// command terminates and releases its lock. No implicit invalid/empty fallback.
// Frame storage and command lifetime are owned by the original producer chain.
void render_latest(std::array<Frame,3>&,RenderContext&);
}
