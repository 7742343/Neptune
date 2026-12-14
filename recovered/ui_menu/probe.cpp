#include "ui_menu.hpp"
using namespace neptune::ui;
extern "C" __declspec(dllexport) void menu_probe(unsigned mode,menu::Menu* m,Node* page,Point pos,Point size,Node* next,char variant){
    switch(mode){
    case 0:menu::build(*m);break;
    case 1:menu::esp_page(*m,page);break;
    case 2:menu::ar_page(*m,page);break;
    case 3:menu::items_page(*m,page);break;
    case 4:menu::advanced_page(*m,page);break;
    case 5:menu::device_panel(*m,pos,size,page,next,variant);break;
    }
}
extern "C" __declspec(dllexport) std::size_t menu_size(){return sizeof(menu::Menu);}
