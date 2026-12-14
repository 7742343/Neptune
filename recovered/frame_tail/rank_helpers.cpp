#include "detail.hpp"
namespace neptune::frame_tail {
using namespace detail;
void collect_first(Context& c,Tracked& n){
    const auto age=std::bit_cast<std::int64_t>(std::uint64_t(c.frame.time.milliseconds)-at<std::uint64_t>(n,0x10));
    put(n,0x27,std::uint8_t(age<60000));if(age>=60000)return;
    const auto address=at<std::uint64_t>(n,0x18);auto* id=address?identity_task_stages::lookup(c.identity_cache,address):nullptr;
    if(!id||!at<std::uint8_t>(*id,0xc)){put<std::uint8_t>(n,0x27,0);return;}
    const auto original=at<std::int32_t>(n,4),slot=at<std::int32_t>(n,8)%10;put(n,0x30,id);
    if(original==c.rank.selected_team)c.rank.slots[slot]=&n;
    else{if(!original)return;auto t=team(c,original);if((std::uint32_t(t)-1u)>199u)t=original;
        c.rank.slots[static_cast<std::int64_t>(si(std::uint32_t(t)*10u+std::uint32_t(slot)+10u))]=&n;}
    ++c.rank.count;
}
void collect_collisions(Context& c,Tracked& n){
    if(!at<std::uint8_t>(n,0x27))return;
    auto t=at<std::int32_t>(n,4);const auto slot=at<std::int32_t>(n,8)%10;
    std::int64_t first=0;
    if(t==c.rank.selected_team){if(c.rank.slots[slot]==&n)return;}
    else{if(!t)return;const auto mapped_value=team(c,t);if((std::uint32_t(mapped_value)-1u)<=199u)t=mapped_value;
        const auto key=si((std::uint32_t(t)+1u)*10u);if(c.rank.slots[std::int64_t(si(std::uint32_t(key)+std::uint32_t(slot)))]==&n)return;
        first=std::int64_t(t)*10+10;}
    for(int i=0;i<10;++i)if(!c.rank.slots[first+i]){c.rank.slots[first+i]=&n;break;}
}
void set_local_flag(Context& c,std::uint32_t key,std::uint8_t operation,std::uint16_t value){
    const auto& lock=c.api.flags_lock;lock.enter(lock.user);
    struct Unlock {const ui::Synchronization& lock;~Unlock(){lock.leave(lock.user);}} unlock{lock};
    auto* n=identity_task_advance::lookup_flags(c.identities,key);
    const auto previous=n?n->flags:std::uint8_t{0};
    if(!n){
        if(operation){n=c.identities.account_flags+std::uint16_t(key);while(n->valid){if(!n->next){auto* p=static_cast<identity_task_advance::AccountFlag*>(c.api.memory.allocate(c.api.memory.user,24));p->valid=0;p->next=nullptr;n->next=p;}n=n->next;}
            n->identifier=key;n->flags=std::uint8_t(1u<<((operation-1u)&31u));if(operation==3){n->retained=value;n->generation=c.identities.account_generation;}n->valid=1;}
    }else if(operation<3){
        if(!operation){if(n->flags&3u)n->flags&=0xfcu;}
        else{const auto mask=std::uint8_t(1u<<(operation-1u));if(!(n->flags&mask))n->flags=std::uint8_t((n->flags|mask)&~(mask^3u));}
    }else if(operation==3){n->flags|=4;n->retained=value;n->generation=c.identities.account_generation;}
    else if(operation==4)n->flags=std::uint8_t((n->flags&0xefu)|8u);
    else if(operation==5)n->flags=std::uint8_t((n->flags&0xf7u)|16u);
    // No 1C5C0 submission: this build owns local marks, not server reports.
    if(operation<3&&n&&((previous^n->flags)&3u)&&c.api.persist_marks){
        if(c.api.persist_marks(c.api.user)!=ERROR_SUCCESS)
            n->flags=std::uint8_t((n->flags&0xfcu)|(previous&3u));
    }
}
void draw_cursor(Context& c,Point p){
    draw::op06(c.draw.writer,{sub(p.x,.5f),sub(p.y,1.5f)},{add(add(p.x,12.f),1.5f),add(add(p.y,12.f),1.f)},
        {add(add(p.x,5.f),1.f),add(add(p.y,11.f),1.f)},{sub(add(p.x,0.f),.5f),add(add(p.y,17.f),1.f)},c.theme.colors[2]);
    draw::op06(c.draw.writer,p,{add(p.x,12.f),add(p.y,12.f)},{add(p.x,5.f),add(p.y,11.f)},{add(p.x,0.f),add(p.y,17.f)},c.theme.colors[1]);
}
bool header_hit(Point first,Point last,Point p,float line){return p.x>=first.x&&last.x>=p.x&&p.y>=first.y&&add(add(first.y,1.f),line)>=p.y;}
void row_click(Context& c,Point first,Point end,float height,Point last_column,Point p){
    const auto span=mul(c.metrics.line_heights[2],1.2f),top=add(span,first.y);if(top>p.y||p.y>=end.y)return;
    const auto column=integer(div(sub(p.x,last_column.x),span));if(std::uint32_t(column)>2)return;
    const auto row=integer(div(sub(p.y,top),height));auto* node=c.rank.visible[static_cast<std::int64_t>(row)];
    set_local_flag(c,at<std::uint32_t>(*node,0),std::uint8_t(column),0);
}
void draw_row(Context& c,Point p,Tracked& n){
    const auto* id=at<const object_task_reset::LargeNode*>(n,0x30);if(!id||!at<std::uint8_t>(*id,0xc))return;
    const auto size=c.rank.compression>=30?c.metrics.font_sizes[0]:c.metrics.font_sizes[1];
    const auto line=c.metrics.line_heights[2];const auto flags=std::uint16_t(option<std::uint8_t>(c,0x2a621c)?0x200:0);
    const auto tn=team(c,at<std::int32_t>(n,4));const auto base_y=p.y;
    Point icon{add(add(mul(line,.8f),p.x),0.f),add(mul(c.metrics.line_heights[0],.42f),add(mul(line,.2f),p.y))};
    const auto symbol_size=mul(c.metrics.line_heights[0],.81f);
    draw::op13(c.draw.writer,icon,symbol_size,web_radar_producer::palette_color(tn),std::uint32_t(tn),symbol_size);
    p.x=add(add(mul(line,2.6f),2.f),p.x);const auto strike_start_x=p.x;
    const auto kda=option<std::int16_t>(c,0x2a6214),damage=option<std::int16_t>(c,0x2a6216);
    const bool danger=at<float>(n,0x9c)>=cvt(kda)||at<float>(n,0xa0)>=cvt(damage)||at<std::int32_t>(*id,0x29)>=kda+2||at<float>(*id,0x40)>=cvt(damage+150);
    const auto normal=flags?0xffe5f2f1u:c.theme.colors[2];auto color=at<std::uint8_t>(*id,0x28)?0xff1a86e0u:danger?c.colors.special[0]:normal;
    const auto* mark=identity_task_advance::lookup_flags(c.identities,at<std::uint32_t>(n,0));
    if(mark){if(mark->flags&3)color=(mark->flags&1)?c.colors.special[1]:c.colors.special[2];else if((mark->flags&4)&&std::int32_t(mark->retained)>=option<std::int16_t>(c,0x2a6220))color=c.colors.special[3];}
    p.x=sub(p.x,mul(line,.65f));p.y=add(p.y,mul(line,.38f));const auto icon_h=ceil(mul(c.colors.icon_height,1.55f));
    const auto partner=at<std::uint8_t>(*id,0x28);std::uint32_t badge=0;
    if(partner)badge=partner==1?0x28803e23u:0xb8b8fe6cu;
    else if(c.tasks.object.data_valid&&c.tasks.object.aux_ready==1&&at<std::uint32_t>(n,4)==std::uint32_t(c.tasks.object.reference))badge=0x5441bb87u;
    if(badge)draw::op0e(c.draw.writer,badge,p,{0.f,icon_h},{bits(0x7f7fffff),icon_h},0xffe5f2f1,0,0.f);
    p.x=add(p.x,mul(line,.65f));p.y=sub(p.y,mul(line,.38f));
    const auto* name=reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(id)+0x128);
    const auto width=c.api.measure(c.api.user,size,name,0,true);auto name_size=size;if(width>mul(line,10.f))name_size=floor(div(mul(mul(size,line),10.f),width));
    text(c,p,color,0xff222222,0,name_size,flags,name);
    p.x=add(p.x,mul(line,10.f));text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{std::uint32_t(at<std::uint32_t>(*id,0x2d)*500u+at<std::uint32_t>(*id,0x31)-500u)});
    p.x=add(p.x,mul(line,2.7f));text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{at<std::uint32_t>(*id,0x35)});
    p.x=add(p.x,mul(line,1.7f));
    if(at<std::uint8_t>(n,0x21)){
        const auto* rank=reinterpret_cast<const char16_t*>(n.bytes.data()+(c.shared.language?0x72:0x52));
        if(at<std::uint8_t>(n,0x28))text(c,p,c.theme.colors[1],0,c.theme.colors[0],size,0x400,rank);
        else text(c,p,color,0xff222222,0,size,flags,rank);
        p.x=add(p.x,mul(line,4.2f));text(c,p,color,0xff222222,0,size,flags,resource(0x174fc0),{real(at<float>(n,0x9c))});
        p.x=add(p.x,mul(line,2.4f));text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{at<std::uint32_t>(n,0x98)});
        p.x=add(p.x,mul(line,2.2f));text(c,p,color,0xff222222,0,size,flags,resource(0x174fd0),{real(at<float>(n,0xa0))});
        p.x=add(p.x,mul(line,2.2f));
    }else if(c.shared.diagnostic){
        text(c,p,color,0xff222222,0,size,flags,resource(0x174fe0),{at<std::uint8_t>(n,0x22),at<std::uint8_t>(n,0x23),at<std::uint8_t>(n,0x24),at<std::uint8_t>(n,0x25),at<std::uint8_t>(n,0x27)});
        p.x=add(add(add(add(mul(line,4.2f),p.x),mul(line,2.4f)),mul(line,2.2f)),mul(line,2.2f));
    }else{
        for(float advance:{0.f,4.2f,2.4f,2.2f}){if(advance)p.x=add(p.x,mul(line,advance));text(c,p,color,0xff222222,0,c.metrics.font_sizes[1],flags,resource(0x16f4f0));}
        p.x=add(p.x,mul(line,2.2f));
    }
    p.x=add(p.x,mul(line,.4f));text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{at<std::uint32_t>(*id,0x29)});
    p.x=add(p.x,mul(line,1.4f));text(c,p,color,0xff222222,0,size,flags,resource(0x174fc0),{real(at<float>(*id,0x40))});
    p.x=add(p.x,mul(line,3.7f));const auto ping=at<float>(*id,0x3c);
    text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{std::uint32_t(ping==0.f?at<std::uint8_t>(*id,0x39)*4:integer(round(ping)))});
    p.x=add(p.x,mul(line,2.2f));if(mark&&(mark->flags&4)&&mark->retained)text(c,p,color,0xff222222,0,size,flags,resource(0x1743ac),{mark->retained});else text(c,p,color,0xff222222,0,c.metrics.font_sizes[1],flags,resource(0x16f4f0));
    p.x=add(mul(line,2.2f),p.x);
    if(at<std::uint8_t>(n,0x26))draw::op02(c.draw.writer,{add(strike_start_x,0.f),add(mul(line,.2f),base_y)},{sub(p.x,mul(line,.7f)),add(mul(line,.2f),p.y)},normal,1.2f);
    p.x=add(p.x,mul(line,.4f));const auto operation_flags=std::uint16_t(flags|0x1000);
    text(c,p,mark&&(mark->flags&3)?normal:c.theme.colors[0],0xff222222,0,size,operation_flags,resource(c.shared.language?0x175004:0x175000));
    if(c.shared.local_marks_enabled){
        p.x=add(p.x,mul(line,1.2f));text(c,p,mark&&(mark->flags&1)?c.theme.colors[0]:normal,0xff222222,0,size,operation_flags,resource(c.shared.language?0x17500c:0x175008));
        p.x=add(p.x,mul(line,1.2f));text(c,p,mark&&(mark->flags&2)?c.theme.colors[0]:normal,0xff222222,0,size,operation_flags,resource(c.shared.language?0x175014:0x175010));
    }
}
}

