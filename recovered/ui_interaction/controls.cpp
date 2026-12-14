#include "ui_interaction.hpp"
#include <smmintrin.h>
namespace neptune::ui::interaction {
namespace {
bool inside(const Node& n,Point p){return n.position.x<=p.x&&p.x<=n.position.x+n.size.x&&n.position.y<=p.y&&p.y<=n.position.y+n.size.y;}
std::uint8_t down(Keys& k,bool remote){return remote?remote_key(k,1):local_key(k,1);}
template<class Action>void edge(bool hit,std::uint8_t& hover,std::uint8_t& held,Keys& k,bool remote,Action action){
    if(!hit){hover=0;held=0;return;}
    if(!down(k,remote))held=0;
    else if(!(hover&&held)){if(hover)action();held=1;}
    hover=1;
}
}
void checkbox(Checkbox& v,Point p,bool remote,Keys& k){edge(inside(v.node,p),remote?v.remote_hover:v.local_hover,remote?v.remote_down:v.local_down,k,remote,[&]{*v.value=*v.value==0;});}
void toggle(Toggle& v,Point p,bool remote,Keys& k){edge(inside(v.node,p),remote?v.hovered:v.pressed,remote?v.remote_down:v.local_down,k,remote,[&]{*v.value=*v.value==0;});}
void button(Button& v,Point p,bool remote,Keys& k){edge(inside(v.node,p),remote?v.pressed:v.hovered,remote?v.remote_down:v.local_down,k,remote,[&]{v.activate();});}
void radio(Radio& v,Point p,bool remote,Keys& k,const Theme& t){const auto choice=radio_hit(v,p,t);edge(choice>=0&&choice!=*v.value,remote?v.remote_hover:v.local_hover,remote?v.remote_down:v.local_down,k,remote,[&]{*v.value=choice;});}
void slider(Slider& v,Point p,bool remote,Keys& k,const Theme& t){
    auto& hover=remote?v.pressed:v.hovered;auto& held=remote?v.remote_down:v.local_down;
    const float x=v.node.position.x+0.0f,y=t.line_height+v.node.position.y;
    if(!(x<=p.x&&p.x<=x+v.node.size.x&&y<=p.y&&p.y<=y+t.line_height)){hover=0;held=0;return;}
    if(!down(k,remote))held=0;
    else if(!hover)held=1;
    else if(!held){
        const int lo=v.minimum,hi=v.maximum;const float step=static_cast<float>(v.step);
        const float units=((static_cast<float>(hi-lo+1)*(p.x-v.node.position.x))/v.node.size.x+static_cast<float>(lo))/step;
        const float rounded=_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(units),9));
        const auto n=_mm_cvttss_si32(_mm_set_ss(rounded*step));const auto max_limited=n<hi?n:hi;
        *v.value=lo<max_limited?static_cast<std::int16_t>(max_limited):v.minimum;
    }
    hover=1;
}
void stepper(Stepper& v,Point p,bool remote,Keys& k){
    const float x=v.node.position.x,y=v.node.position.y;
    const bool vertical=y+v.top<=p.y&&p.y<=y+v.hit_bottom;
    edge(vertical&&x+v.left0<=p.x&&p.x<=x+v.left1,remote?v.left_pressed:v.left_hover,remote?v.remote_left_down:v.local_left_down,k,remote,[&]{const auto n=int(*v.value)-int(v.step);*v.value=v.minimum<n?static_cast<std::int16_t>(n):v.minimum;});
    edge(vertical&&x+v.right0<=p.x&&p.x<=x+v.right1,remote?v.right_pressed:v.right_hover,remote?v.remote_right_down:v.local_right_down,k,remote,[&]{const auto n=int(*v.value)+int(v.step);*v.value=static_cast<std::int16_t>(v.maximum<n?v.maximum:n);});
}
void tabs(Tabs& v,Point p,bool remote,Keys& k,Capture& c){
    const auto choice=tabs_hit(v,p);
    edge(choice>=0,remote?v.remote_hover:v.local_hover,remote?v.remote_down:v.local_down,k,remote,[&]{
        reset(v.pages[v.selected]->node.children,c);v.pages[v.selected]->node.visible=0;v.pages[choice]->node.visible=1;v.selected=choice;
    });
    (remote?v.pressed:v.hovered)=choice;
}
void help(Help& v,Point p,bool remote){auto& hover=remote?v.pressed:v.hovered;hover=inside(v.node,p);if(hover)(remote?v.pressed_position:v.hovered_position)=p;}
void reset(Node* n,Capture& c){
    for(;n;n=n->next){
        if(n==c.local_owner){c.local_active=0;c.local_owner=nullptr;}
        if(n==c.remote_owner){c.remote_active=0;c.remote_owner=nullptr;}
        if(n->kind==12){auto& v=*reinterpret_cast<Dropdown*>(n);v.opening=0;v.pending=0;v.remote_down=0;v.local_down=0;v.hovered=0;v.pressed=0;}
        else if(n->kind==14){auto& v=*reinterpret_cast<ColorSelect*>(n);v.remote_down=0;v.local_down=0;v.opening=0;v.pending=0;v.hovered=0;v.pressed=0;}
        reset(n->children,c);
    }
}
}
