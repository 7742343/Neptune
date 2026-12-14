#include "module_presets.hpp"
#include "keyboard_discovery.hpp"
#include "cursor_discovery.hpp"
#include "display_discovery.hpp"
#include "session_discovery.hpp"
using namespace neptune::vmm_discovery;
extern "C" __declspec(dllexport) std::uint32_t module_preset_probe(
    const Memory* memory,std::uint64_t base,const ModulePreset* table,std::uint32_t count,
    std::uint8_t* relative,std::uint8_t* flag9,std::uint32_t* unknown){
    return module_preset_offset(*memory,base,table,count,*relative,*flag9,*unknown);
}
extern "C" __declspec(dllexport) std::int32_t process_match_probe(
    neptune::memory::Handle handle,std::uint32_t pid,std::uint64_t expected,ProcessInformation api){
    return process_matches_eprocess(handle,pid,expected,api);
}
extern "C" __declspec(dllexport) const ModulePreset* preset_table_probe(std::uint32_t which){
    return which?win32kfull_presets:win32kbase_presets;
}
extern "C" __declspec(dllexport) std::int32_t keyboard_probe(std::uint64_t* output,
    KeyboardState* state,const KeyboardEnvironment* environment){
    return discover_keyboard_bitmap(*output,*state,*environment);
}
extern "C" __declspec(dllexport) std::int32_t cursor_probe(std::uint64_t* output,
    CursorState* state,const CursorEnvironment* environment){
    return discover_cursor_position(*output,*state,*environment);
}
extern "C" __declspec(dllexport) const ModulePreset* cursor_table_probe(std::uint32_t which){
    return which?cursor_full_presets:cursor_base_presets;
}
extern "C" __declspec(dllexport) std::int32_t display_probe(std::uint64_t* root,std::int32_t* first,
    std::int32_t* optional,std::int32_t* rectangle,DisplayState* state,const DisplayEnvironment* env){
    return discover_display(*root,*first,*optional,*rectangle,*state,*env);
}
extern "C" __declspec(dllexport) const ModulePreset* display_table_probe(std::uint32_t which){
    return which?display_full_presets:display_base_presets;
}
extern "C" __declspec(dllexport) std::int32_t session_probe(std::uint64_t* output,
    std::uint32_t session_id,std::uint8_t cached,const KeyboardEnvironment* env){
    return discover_user_session(*output,session_id,cached!=0,*env);
}
