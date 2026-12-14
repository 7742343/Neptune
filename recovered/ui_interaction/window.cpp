#include "ui_interaction.hpp"
#include <smmintrin.h>
namespace neptune::ui::interaction {
namespace {
std::uint8_t down(Keys& k,bool remote){return remote?remote_key(k,1):local_key(k,1);}
float root(float n){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(n)));}
float nearest(float n){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(n),8));}
std::int32_t trunc(float n){return _mm_cvttss_si32(_mm_set_ss(n));}
}
void window(Window& v,Point p,bool remote,Keys& k,Runtime& r,const Theme& t,const Platform& api){
    (remote?v.remote_cursor:v.local_cursor)=p;
    auto& close_hover=remote?v.close_hover:v.close_pressed;auto& close_down=remote?v.remote_close_down:v.local_close_down;
    const float dx=v.close_position.x-p.x,dy=v.close_position.y-p.y;
    if(v.close_radius<root(remote?dx*dx+dy*dy:dy*dy+dx*dx)){close_down=0;close_hover=0;}
    else{if(!down(k,remote))close_down=0;else if(!close_hover)close_down=1;else if(!close_down)r.close_requested=1;close_hover=1;}
    auto& min_hover=remote?v.minimize_hover:v.minimize_pressed;auto& min_down=remote?v.remote_minimize_down:v.local_minimize_down;
    const float mx=v.minimize_position.x-p.x,my=v.minimize_position.y-p.y;
    if(v.minimize_radius<root(my*my+mx*mx)){min_hover=0;min_down=0;}
    else{
        if(!down(k,remote))min_down=0;
        else if(!(min_hover&&min_down)){if(min_hover){if(r.native_window)api.minimize(api.user);else r.shown=0;}min_down=1;}
        min_hover=1;
    }
    auto& hover=remote?v.remote_drag_hover:v.local_drag_hover;auto& held=remote?v.remote_drag_down:v.local_drag_down;
    auto& dragging=remote?v.remote_dragging:v.local_dragging;auto& anchor=remote?v.remote_drag_anchor:v.local_drag_anchor;
    if(!window_drag_hit(v,p,t)){hover=0;held=0;}
    else{
        if(!down(k,remote))held=0;
        else if(!(hover&&held)){if(hover){dragging=1;anchor=p;}held=1;}
        hover=1;
    }
    if(!dragging)return;
    if(!down(k,remote))dragging=0;
    if(!dragging)return;
    const float x=nearest(p.x-anchor.x),y=nearest(p.y-anchor.y);
    if(r.native_window){
        r.viewport[0]=trunc(float(r.viewport[0])+x);r.viewport[2]=trunc(float(r.viewport[2])+x);
        r.viewport[1]=trunc(float(r.viewport[1])+y);r.viewport[3]=trunc(float(r.viewport[3])+y);
        api.move_window(api.user,r.viewport[0],r.viewport[1]);return;
    }
    anchor.x=anchor.x+x;anchor.y=anchor.y+y;
    v.node.position.x=x+v.node.position.x;v.node.position.y=y+v.node.position.y;
    v.close_position.x=x+v.close_position.x;v.close_position.y=y+v.close_position.y;
    v.minimize_position.y=y+v.minimize_position.y;v.minimize_position.x=x+v.minimize_position.x;
}
void dispatch(Node* n,Point p,bool remote,Keys& k,Runtime& r,const Theme& t,const Platform& api){
    for(;n;n=n->next){
        if(!n->visible)continue;
        if(!n->kind)window(*reinterpret_cast<Window*>(n),p,remote,k,r,t,api);
        else if(!(remote?r.capture.remote_active:r.capture.local_active)||n==(remote?r.capture.remote_owner:r.capture.local_owner)){
            if(r.capture.block_controls)p={-1.0f,-1.0f};
            switch(n->kind){
                case 1:help(*reinterpret_cast<Help*>(n),p,remote);break;
                case 4:tabs(*reinterpret_cast<Tabs*>(n),p,remote,k,r.capture);break;
                case 6:checkbox(*reinterpret_cast<Checkbox*>(n),p,remote,k);break;
                case 7:toggle(*reinterpret_cast<Toggle*>(n),p,remote,k);break;
                case 8:radio(*reinterpret_cast<Radio*>(n),p,remote,k,t);break;
                case 9:slider(*reinterpret_cast<Slider*>(n),p,remote,k,t);break;
                case 10:button(*reinterpret_cast<Button*>(n),p,remote,k);break;
                case 11:input(*reinterpret_cast<Input*>(n),p,remote,k,t,api);break;
                case 12:dropdown(*reinterpret_cast<Dropdown*>(n),p,remote,k,r.capture,t);break;
                case 13:key_bind(*reinterpret_cast<KeyBind*>(n),p,remote,k,r,t);break;
                case 14:color_select(*reinterpret_cast<ColorSelect*>(n),p,remote,k,r.capture,t);break;
                case 15:stepper(*reinterpret_cast<Stepper*>(n),p,remote,k);break;
            }
        }
        dispatch(n->children,{p.x-n->position.x,p.y-n->position.y},remote,k,r,t,api);
    }
}
}
