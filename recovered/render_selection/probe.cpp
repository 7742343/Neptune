#include "render_selection.hpp"
#include "original_data.hpp"
#include <cstring>
#include <sstream>
namespace R=neptune::render_selection;
namespace {
struct Trace {R::State* render;neptune::settings::State* settings;std::ostringstream out;
 static void enter(void* p){auto& t=*static_cast<Trace*>(p);t.out<<"enter:"<<t.render->language_revision<<":"<<t.settings->language_id<<";";}
 static void leave(void* p){auto& t=*static_cast<Trace*>(p);t.out<<"leave:"<<t.render->language_revision<<":"<<t.settings->language_id<<";";}
};
}
extern "C" __declspec(dllexport) int selection_visual_probe(neptune::settings::State* settings,R::State* state,const R::ThemeRecord* table,char* out,std::size_t capacity){
 Trace trace{state,settings,{}};R::apply_visual_settings(*state,*settings,table,{&trace,Trace::enter,Trace::leave});
 const auto text=trace.out.str();if(text.size()+1>capacity)return -1;std::memcpy(out,text.c_str(),text.size()+1);return 0;
}
extern "C" __declspec(dllexport) void selection_monitor_probe(R::State* state,neptune::render_options::State* options,const neptune::display::State* displays,neptune::display::ScaleState* scale){R::select_monitor(*state,*options,*displays,*scale);}
extern "C" __declspec(dllexport) const R::ThemeRecord* selection_themes_probe(){return R::original_themes.data();}
extern "C" __declspec(dllexport) const char16_t*const* selection_languages_probe(){return R::original_languages.data();}
