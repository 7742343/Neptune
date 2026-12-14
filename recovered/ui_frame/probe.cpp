#include "ui_frame.hpp"
namespace UI=neptune::ui;
extern "C" __declspec(dllexport) void frame_probe(UI::Window* w,const UI::frame::Settings* settings,UI::interaction::Keys* keys,UI::interaction::Runtime* runtime,const UI::Theme* theme,const UI::Drawing* drawing,UI::WindowStatus* status,const UI::Synchronization* sync,const UI::overlays::Metrics* metrics,const UI::interaction::Platform* platform,const UI::frame::System* system){
    UI::frame::update(*w,*settings,*keys,*runtime,*theme,*drawing,*status,*sync,*metrics,*platform,*system);
}
