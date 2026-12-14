#include "ui_interaction.hpp"
#include "palette.hpp"
#include <cstring>
namespace neptune::ui::interaction {
namespace {
std::uint8_t down(Keys& k,bool r){return r?remote_key(k,1):local_key(k,1);}
void capture(Capture& c,Node& n,bool remote){(remote?c.remote_active:c.local_active)=1;(remote?c.remote_owner:c.local_owner)=&n;}
void uncapture(Capture& c,Node& n,bool remote){auto& owner=remote?c.remote_owner:c.local_owner;if(owner==&n){(remote?c.remote_active:c.local_active)=0;owner=nullptr;}}
std::int64_t signed_bits(std::uint64_t v){std::int64_t r;std::memcpy(&r,&v,8);return r;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){return signed_bits(std::uint64_t(a)-std::uint64_t(b));}
std::int64_t blink_offset(std::int64_t now){return signed_bits((std::uint64_t(now/10000000)+1u)*10000000u-std::uint64_t(now));}
}
void dropdown(Dropdown& v,Point p,bool remote,Keys& k,Capture& c,const Theme& t){
    const auto choice=dropdown_hit(v,p,remote,t);auto& open=remote?v.opening:v.pending;auto& hover=remote?v.pressed:v.hovered;auto& held=remote?v.remote_down:v.local_down;
    if(choice<-2){uncapture(c,v.node,remote);open=0;hover=0;held=0;}
    else{
        if(!down(k,remote))held=0;
        else if(!(hover&&held)){if(hover){const auto old=open;open=old==0;if(old&&choice>=0)*v.value=choice;capture(c,v.node,remote);}held=1;}
        hover=1;
    }
    (remote?v.hovered_index:v.pressed_index)=choice;
}
void color_select(ColorSelect& v,Point p,bool remote,Keys& k,Capture& c,const Theme& t){
    const auto choice=color_hit(v,p,t);auto& open=remote?v.opening:v.pending;auto& hover=remote?v.pressed:v.hovered;auto& held=remote?v.remote_down:v.local_down;
    if(choice<-2){uncapture(c,v.node,remote);open=0;hover=0;held=0;}
    else{
        if(!down(k,remote))held=0;
        else if(!(hover&&held)){
            if(hover){
                const auto old=open;open=old==0;
                if(old&&choice>=0){const auto color=palette[choice];*v.value=static_cast<std::uint16_t>((((color&255u)*31u/255u)<<11)|((((color>>8)&255u)*63u/255u)<<5)|(((color>>16)&255u)*31u/255u));}
                capture(c,v.node,remote);
            }
            held=1;
        }
        hover=1;
    }
    (remote?v.hovered_color:v.pressed_color)=static_cast<std::uint32_t>(choice);
}
void key_bind(KeyBind& v,Point p,bool remote,Keys& k,Runtime& r,const Theme& t){
    auto& capturing=remote?v.capturing:v.pending;auto& hover=remote?v.pressed:v.hovered;auto& held=remote?v.remote_down:v.local_down;
    if(!key_hit(v,p,t)){capturing=0;hover=0;held=0;return;}
    if(!held&&capturing){
        const auto key=pressed_key(k,remote);
        if(key){*v.value=key==8?0:key;(remote?r.remote_last_key:r.local_last_key)=key;if(key==1)held=1;capturing=0;}
    }
    if(!down(k,remote))held=0;
    else if(!hover)held=1;
    else if(!held){capturing=1;held=1;}
    hover=1;
}
void input(Input& v,Point p,bool remote,Keys& k,const Theme& t,const Platform& api){
    auto& hover=remote?v.pressed:v.hovered;auto& held=remote?v.remote_down:v.local_down;auto& active=remote?v.editing:v.focused;
    const auto& n=v.node;
    const bool hit=n.position.x<=p.x&&p.x<=n.position.x+n.size.x&&n.position.y<=p.y&&p.y<=n.position.y+n.size.y;
    if(!hit){active=0;held=0;hover=0;}
    else{
        if(!down(k,remote))held=0;
        else if(!(hover&&held)){if(hover){active=1;v.blink_offset=blink_offset(t.now);}held=1;}
        hover=1;
    }
    if(active){
        const auto source=v.editing?(v.focused?2u:1u):0u;const auto character=typed_character(k,source);
        if(character!=v.last_character||elapsed(t.now,v.last_character_at)>2000000){
            v.last_character=character;v.last_character_at=t.now;
            if(character){
                std::uint64_t length=0;while(v.value[length])++length;
                if(character==8){if(length)v.value[length-1]=0;}
                else if(length<v.capacity-1u){v.value[length]=static_cast<char16_t>(character);v.value[length+1]=0;}
            }
        }
    }
    if(!remote&&v.hovered&&(local_key(k,2)||(local_key(k,0x11)&&local_key(k,0x56)))&&elapsed(t.now,v.last_paste_at)>2000000){api.paste(api.user,v.value,v.capacity);v.last_paste_at=t.now;}
}
}
