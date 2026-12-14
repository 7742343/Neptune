#include "detail.hpp"
namespace neptune::frame_tail {
using namespace detail;
void diagnostic(Context& c){
    if(!c.interaction.shown)return;
    const auto* actor=c.frame.selection.actor;const auto* id=c.selection.selected_identity;
    const auto who=id?(at<std::uint32_t>(*id,0x124)^0xccccccccu):0u;
    const auto scalar=bits(c.frame.world.fallback_count);const auto delta=sub(scalar,actor?at<float>(*actor,0x1a8):0.f);
    const std::array<float,3> p{add(cvt(si(c.frame.world.index_a)),c.selected_projection.position[0]),add(cvt(si(c.frame.world.index_b)),c.selected_projection.position[1]),c.selected_projection.position[2]};
    const auto* name=c.world.bounds.get().name();
    const std::uint64_t args[]={ptr(name),c.tasks.primary_phase[1],c.tasks.world.count,c.tasks.world_phase[1],std::uint32_t(c.tasks.split.count),std::uint32_t(c.counts.auxiliary),
        c.selection.counts[0],c.selection.counts[1],c.selection.counts[2],std::uint32_t(c.frame.secondary_count),std::uint32_t(c.counts.secondary_extra),c.counts.spatial,
        std::uint32_t(c.counts.cluster_a),std::uint32_t(c.counts.cluster_b),c.counts.reference,std::uint32_t(c.frame.primary_count),c.identities.selected_kind,ptr(p.data()),real(scalar),real(delta),who};
    const auto n=neptune::text::format(c.status.secondary,resource(0x175f10),args);c.status.secondary_enabled=1;c.status.secondary_bytes=n*2u+2u;
}
namespace {
void visit(Context& c,void(*fn)(Context&,Tracked&)){
    for(std::size_t i=0;i<256;++i){auto* n=c.identities.tracked+i;for(;;){if(!at<std::uint8_t>(*n,0x20))break;if(at<std::uint8_t>(*n,0x23))fn(c,*n);n=at<Tracked*>(*n,0xa8);if(!n)break;}}
}
void dragging(Context& c,Drag& state,Point p,Point first,Point last,bool local){
    auto key=[&](){return local?ui::interaction::local_key(c.keys,1):ui::interaction::combined_key(c.keys,1);};
    const bool inside=header_hit(first,last,p,c.metrics.line_heights[2]);
    if(inside){if(key()){if(state.hover&&!state.down){state.anchor=p;state.active=1;}state.down=1;}else state.down=0;}else state.down=0;
    state.hover=inside;
    if(state.active){if(!key())state.active=0;if(state.active){const auto y=round(sub(p.y,state.anchor.y)),x=round(sub(p.x,state.anchor.x));
        state.anchor.y=add(state.anchor.y,y);state.anchor.x=add(state.anchor.x,x);c.rank.offset.x=add(c.rank.offset.x,x);c.rank.offset.y=add(c.rank.offset.y,y);}}
}
}
void draw_rank(Context& c,float half){
    auto& r=c.rank;const auto& m=c.metrics;
    if(!c.hotkeys.rank_menu||c.shared.rank_blocked||c.frame.chains.blocked){c.peripheral.read_flag05=0;return;}
    std::memset(r.slots.data(),0,0x3f20);const auto* actor=c.frame.selection.actor;
    r.selected_team=actor&&!at<std::uint8_t>(*actor,0x1b)?at<std::int32_t>(*actor,0x58):-1;r.count=0;
    visit(c,collect_first);visit(c,collect_collisions);
    const auto line=m.line_heights[2];const auto half_width=ceil(mul(line,bits(0x41a66667)));
    if(r.count<4)r.count=4;
    const auto rows=_mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),std::int64_t(r.count)));
    const auto pad=add(mul(line,1.2f),mul(line,1.2f)),tail=mul(line,.2f),limit=mul(m.height,half);
    auto row_height=line;auto half_height=ceil(mul(add(add(mul(rows,line),pad),tail),half));r.compression=0;
    if(half_height>limit){
        do{if(r.compression>40)break;++r.compression;row_height=sub(line,mul(mul(cvt(r.compression),.05f),sub(line,m.line_heights[1])));
            half_height=ceil(mul(add(add(mul(row_height,rows),pad),tail),half));}while(half_height>limit);
    }
    half_height=minimum(mul(m.height,half),half_height);
    auto offset=r.offset;Point first{sub(add(offset.x,m.half_width),half_width),sub(add(offset.y,m.half_height),half_height)};
    if(first.x<0.f){first.x=0.f;offset.x=sub(half_width,m.half_width);r.offset.x=offset.x;}
    if(first.y<0.f){first.y=0.f;offset.y=sub(half_height,m.half_height);r.offset.y=offset.y;}
    Point last{add(add(offset.x,m.half_width),half_width),add(add(offset.y,m.half_height),half_height)};
    if(last.x>m.width){last.x=m.width;r.offset.x=sub(m.half_width,half_width);}
    if(last.y>m.height){last.y=m.height;r.offset.y=sub(m.half_height,half_height);}
    if(!option<std::uint8_t>(c,0x2a621c)){
        draw::op08(c.draw.writer,first,last,c.theme.colors[0],0.f,0);
        draw::op08(c.draw.writer,{add(first.x,2.f),add(add(line,1.f),first.y)},{sub(last.x,2.f),sub(last.y,add(line,2.f))},c.theme.colors[1],0.f,0);
    }else{
        draw::op08(c.draw.writer,first,{last.x,add(add(first.y,1.f),line)},c.theme.colors[0],0.f,0);
        draw::op08(c.draw.writer,{first.x,sub(sub(last.y,2.f),line)},last,c.theme.colors[0],0.f,0);
    }
    Point heading{add(first.x,2.f),add(mul(sub(add(line,1.f),m.line_heights[1]),.5f),first.y)};
    const bool en=c.shared.language!=0;
    auto label=[&](std::uint32_t cn,std::uint32_t english){text(c,heading,c.theme.colors[1],0,0,m.font_sizes[1],0,resource(en?english:cn));};
    auto advance=[&](float x){heading.x=add(heading.x,mul(line,x));};
    label(0x176010,0x176018);advance(2.6f);label(0x176024,0x176030);advance(10.f);label(0x17603c,0x176044);
    advance(2.2f);label(0x17604c,0x176058);advance(2.2f);label(0x176060,0x176068);advance(4.2f);label(0x176078,0x176078);
    if(en){advance(1.8f);label(0x176080,0x176088);advance(2.8f);}else{advance(2.2f);label(0x176080,0x176088);advance(2.4f);}
    label(0x176094,0x1760a0);advance(2.2f);label(0x1760a8,0x1760b0);advance(1.8f);label(0x1760bc,0x1760a0);
    advance(3.7f);label(0x1760c4,0x1760d0);advance(2.2f);label(0x1760dc,0x1760e8);advance(2.2f);label(0x1760f4,0x176100);
    const Point last_column=heading;
    const Point footer{add(first.x,2.f),add(mul(sub(add(line,1.f),m.line_heights[1]),.5f),sub(last.y,line))};
    constexpr std::uint32_t footers[]={0x175088,0x1750c0,0x175110,0x175180,0x1751d0,0x175230,0x1752b0,0x175310,0x175370,0x1753f0,0x175460,0x1754f0,0x175560};
    text(c,footer,c.theme.colors[1],0,0,m.font_sizes[1],0,resource(footers[c.shared.language]),{c.shared.total_players,c.shared.peer_user_count<1?1u:c.shared.peer_user_count});
    const auto top=first;first.y=add(first.y,mul(line,1.2f));r.count=0;
    auto row=[&](Tracked* n){draw_row(c,first,*n);r.visible[r.count]=n;++r.count;first.y=add(first.y,row_height);};
    if(r.selected_team!=-1)for(unsigned i=0;i<10;++i)if(r.slots[i])row(r.slots[i]);
    for(unsigned i=10;i<2020;++i)if(r.slots[i]){row(r.slots[i]);if(add(first.y,row_height)>footer.y)break;}
    if(!c.interaction.shown&&!c.camera.detail_enabled){c.peripheral.read_flag05=0;return;}
    c.peripheral.read_flag05=1;
    const auto target=at<ui::frame::PointI>(c.peripheral.pointer_result,0);const auto& tr=c.shared.target_rectangle;const auto& cr=c.shared.client_rectangle;
    Point remote{sub(mul(cvt(target.x),c.shared.target_scale_x),sub(cvt(cr.left),cvt(tr.left))),sub(mul(cvt(target.y),c.shared.target_scale_y),sub(cvt(cr.top),cvt(tr.top)))};
    ui::frame::PointI cursor;c.api.cursor(c.api.user,&cursor);Point local{cvt(si(std::uint32_t(cursor.x)-std::uint32_t(cr.left))),cvt(si(std::uint32_t(cursor.y)-std::uint32_t(cr.top)))};
    if(std::bit_cast<std::uint64_t>(remote))draw_cursor(c,remote);
    if(std::bit_cast<std::uint64_t>(local))draw_cursor(c,local);
    dragging(c,r.remote,remote,top,last,false);dragging(c,r.local,local,top,last,true);
    if(c.shared.local_marks_enabled){
        if(!r.remote.hover){if(ui::interaction::remote_key(c.keys,1)){if(!r.remote_click)row_click(c,top,first,row_height,last_column,remote);r.remote_click=1;}else r.remote_click=0;}
        if(!r.local.hover){if(ui::interaction::local_key(c.keys,1)){if(!r.local_click)row_click(c,top,first,row_height,last_column,local);r.local_click=1;}else r.local_click=0;}
    }
}
void draw_status(Context& c,const business_read_cycle::PostReadGate& gate){
    const auto line=c.metrics.line_heights[2];const auto size=c.metrics.font_sizes[1];auto& p=c.bones.projected;
    p={mul(line,.3f),sub(sub(c.metrics.height,line),1.f)};
    if(c.shared.diagnostic){
        char masks[3][6]={{'-','-','-','-','-',0},{'-','-','-','-','-',0},{'-','-','-','-','-',0}};
        const char16_t* names[3]={resource(0x16f4f0),resource(0x16f4f0),resource(0x16f4f0)};
        constexpr std::uint64_t bits_masks[]={511,2096640,266338304,137170518016ull,4260607557632ull};
        for(unsigned i=0;i<3;++i)if(at<std::uint64_t>(c.tasks.selected.values,i*8)){
            for(unsigned j=0;j<5;++j)masks[i][j]=(c.selected_advance.weapon_masks[i]&bits_masks[j])?((c.selected_advance.attachment_masks[i]&bits_masks[j])?'+':'-'):'.';
            const auto v=c.selected.weapon_identifiers[i]^0xf6a4e94cu;const auto key=std::rotr(v,15)^((v&0xffff8000u)*2u)^0xa7c3c78bu;
            if(key){const auto* e=object_catalog::lookup(c.catalog.state,key,c.catalog.remote,c.catalog.memory);if(e&&e->kind==38&&e->name)names[i]=e->name;}
        }
        text(c,{mul(line,.3f),sub(c.metrics.height,mul(line,2.4f))},0xffc1b750,0xff222222,0,size,0x200,resource(0x176120),{ptr(names[0]),ptr(masks[0]),ptr(names[1]),ptr(masks[1]),ptr(names[2]),ptr(masks[2])});
    }
    const bool en=c.shared.language!=0;
    auto notice=[&](std::uint32_t cn,std::uint32_t english,std::uint32_t color){const auto* label=resource(en?english:cn);c.hotkeys.last_message=label;text(c,p,color,0xff222222,0,size,0x200,label);p.x=add(add(p.x,c.api.measure(c.api.user,size,label,0,true)),line);};
    if(option<std::uint8_t>(c,0x2a62ac)&&!c.shared.device_connected)notice(0x10c2c0,0x10c2d0,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62ad)&&c.radar.connected)notice(0x176178,0x176188,0xffa6a3a1);
    if(option<std::uint8_t>(c,0x2a62ae)&&c.hotkeys.battle_mode)notice(0x10bce8,0x10bcf8,0xffa6a3a1);
    if(option<std::uint8_t>(c,0x2a62af)&&!c.hotkeys.aim_enabled)notice(0x10bdc0,0x10bdd0,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b0)&&!option<std::uint8_t>(c,0x2a627c))notice(0x173308,0x1761b0,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b1)&&!option<std::uint8_t>(c,0x2a6287))notice(0x173378,0x1761d8,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b2)&&!option<std::uint8_t>(c,0x2a628a))notice(0x1733e8,0x176200,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b3)&&gate.trigger_controls)notice(0x10bde8,0x10bdf8,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b4)&&c.hotkeys.team_aim)notice(0x10c2f8,0x10c308,0xff4513d7);
    if(option<std::uint8_t>(c,0x2a62b5)&&!c.hotkeys.vehicle_enabled)notice(0x1732a0,0x1732b0,0xff4513d7);
    const bool ar=option<std::uint8_t>(c,0x2a62b6)!=0,items=option<std::uint8_t>(c,0x2a62b7)!=0;
    if(ar&&items)text(c,p,0xffa6a3a1,0xff222222,0,size,0x200,resource(en?0x10c340:0x10c320),{ptr(c.configuration.ar_labels[std::bit_cast<std::int16_t>(c.configuration.ar.selected)]),ptr(c.configuration.item_labels[std::bit_cast<std::int16_t>(c.configuration.items.selected)])});
    else if(ar||items){const auto* name=ar?c.configuration.ar_labels[std::bit_cast<std::int16_t>(c.configuration.ar.selected)]:c.configuration.item_labels[std::bit_cast<std::int16_t>(c.configuration.items.selected)];text(c,p,0xffa6a3a1,0xff222222,0,size,0x200,resource(en?0x176230:0x176220),{ptr(name)});}
}
void finish(Context& c,const business_read_cycle::PostReadGate& gate,float incoming_half){
    auto& s=c.sharing.config;if(s.configuration_frozen_inferred){s.share_enabled=s.effective_share_enabled;s.share_self=s.effective_share_self;s.share_teammates=s.effective_share_teammates;}
    diagnostic(c);draw_rank(c,incoming_half);draw_status(c,gate);draw::submit(c.draw);
}
}


