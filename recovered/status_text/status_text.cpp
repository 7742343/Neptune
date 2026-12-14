#include "status_text.hpp"
#include <cstring>

namespace neptune::status_text {
void assign(State& state, const CodeUnit* text, std::uint64_t length) {
    const std::size_t count = static_cast<std::size_t>(length > 255 ? 255 : length);
    std::memcpy(state.buffer.data(), text, count * sizeof(CodeUnit));
    state.buffer[count] = 0;
    std::uint64_t bytes = count * 2 + 2;
    // wcschr semantics: stop at the first embedded NUL, not at supplied length.
    // The full copied buffer retains both CR and LF; only the length changes.
    for (std::size_t i = 0; state.buffer[i] != 0; ++i) {
        if (state.buffer[i] == 10) {
            if (i != 0 && state.buffer[i - 1] == 13) --i;
            bytes = i * 2 + 2;
            break;
        }
    }
    state.first_line_bytes = bytes;
    state.update_pending = 1;
}

void publish(State& state, const CodeUnit* const* table, const Inputs& inputs, const Lock& lock) {
    lock.enter(lock.context);
    const CodeUnit* text = table[inputs.language];
    if (text != nullptr) {
        state.source_tag = inputs.source_tag;
        state.selected_table = table;
        std::size_t length = 0;
        while (text[length] != 0) ++length;
        assign(state, text, length);
    }
    lock.leave(lock.context);
}
} // namespace neptune::status_text
