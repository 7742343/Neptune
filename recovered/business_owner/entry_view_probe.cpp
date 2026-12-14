// EB2-only assembly/alias smoke. This is not linked into the product library.
#include "business_owner.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
namespace N=neptune;
namespace {
struct Test {
    N::business_owner::Owner& owner;
    N::business::Actor& replacement;
    N::object_names::Entry metadata{};
    unsigned refresh_count=0,lookup_count=0;
    static void refresh(void* p,std::uint64_t option){
        auto& t=*static_cast<Test*>(p);
        assert(option==(t.refresh_count?0x2001000400000000ull:0x2001100000000000ull));
        ++t.refresh_count;
        if(t.refresh_count==1)t.owner.reads.time.milliseconds=8000;
    }
    static N::object_names::Entry* lookup(void* p,std::uint32_t key){
        auto& t=*static_cast<Test*>(p);assert(key==73);++t.lookup_count;
        t.owner.reads.selection.actor=&t.replacement;
        return &t.metadata;
    }
};
template<class T>void put(N::business::Actor& a,std::size_t off,T value){
    std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+off,&value,sizeof value);
}
}
int main(){
    auto p=std::make_unique<N::business_owner::Owner>();auto& o=*p;
    auto e=o.entry();
    assert(&e.now==&o.reads.time.milliseconds);
    assert(&e.suppress_draw==&o.hotkeys.esp_hidden);
    assert(&e.block_a==&o.tasks.object.blocked);
    assert(&e.block_b==&o.reads.selection.blocked);
    assert(&e.selected==&o.reads.selection.actor);
    assert(&e.identity_block_a==&o.hotkeys.team_aim);
    assert(&e.identity_block_b==&o.actor.force);
    assert(&e.selected_identity==&o.actor.selected_identity);
    assert(&e.ready_snapshot==&o.reads.controls.ready_a);
    assert(&e.metadata==&o.mode1_names.last);
    assert(o.world.bounds.storage()==&o.mode1_names.first);
    assert(&e.ready!=&e.ready_snapshot); // Original 2A6558 ->2A66C0 copy.
    e.ready=1;assert(!e.ready_snapshot);e.ready_snapshot=2;assert(e.ready==1);
    e.ready_snapshot=0;
    N::business::Actor first{},second{};
    put<std::uint8_t>(first,0x19f,1);put<std::uint64_t>(first,0x178,0x12340000);
    put<std::uint32_t>(first,0x198,73);put<std::uint8_t>(second,0x19c,6);
    put<std::uint32_t>(second,0x58,0x10203040);
    o.reads.selection.actor=&first;o.reads.time.milliseconds=7;
    Test test{o,second};auto frames=std::make_unique<N::draw::Frames>();
    N::business::begin(e,*frames,{&test,Test::refresh,Test::lookup});
    assert(test.refresh_count==2&&test.lookup_count==1);
    assert(o.mode1_names.last==&test.metadata&&e.metadata==&test.metadata);
    assert(o.entry_storage.last_refresh==8000&&o.entry_storage.requested_at==8000);
    assert(o.entry_storage.requested_object==0x12340000);
    assert(o.reads.selection.actor==&second&&o.entry().selected==&second);
    assert(o.entry_storage.category==6&&o.entry_storage.category_alternate==1);
    assert(o.actor.selected_identity==0x10203040);
    assert(o.reads.controls.ready_a==o.entry_storage.ready);
    o.tasks.object.blocked=9;assert(o.entry().block_a==9);
    o.entry().block_a=3;assert(o.tasks.object.blocked==3);
    std::uint8_t mode=1,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=1,y=2;std::uint16_t keys=0;
    N::business_owner::Globals g{mode,draw,blocker,x,y,timing,escape,keys,rank};
    const auto a=o.application_bindings(g);
    assert(&a.reads==&o.reads);
    assert(&a.render.mode_available==&o.consume.diagnostic);
    assert(&a.render.field_287685==&o.actor.write_mode_a);
    assert(&a.render.field_287686==&o.actor.write_mode_b);
    auto task=o.task_owners();assert(&task.tasks==&o.tasks&&&task.selected==&o.selected);
    assert(&task.identity_advance==&o.identity_advance&&&task.object.value==&o.world.value);
    assert(task.object.bounds.storage()==&o.mode1_names.first);
    RECT rectangle{-11,22,33,44};std::int32_t viewport[4]={-111,222,333,444};
    N::frame_tail::RectangleView native_view{rectangle},ui_view{viewport};
    assert(native_view.left==-11&&native_view.top==22&&native_view.right==33&&native_view.bottom==44);
    assert(ui_view.left==-111&&ui_view.top==222&&ui_view.right==333&&ui_view.bottom==444);
    rectangle.left=91;viewport[1]=-72;
    assert(native_view.left==91&&ui_view.top==-72);
    assert(native_view.left.storage==&rectangle.left&&ui_view.top.storage==&viewport[1]);
    const auto colors=o.tail_colors();
    assert(&colors.icon_height==&o.actor_draw.text.line_normal);
    assert(colors.special.data()==o.actor_draw.colors.data()+2);
    o.actor_draw.colors[4]=0x12345678;o.actor_draw.text.line_normal=17;
    assert(colors.special[2]==0x12345678&&colors.icon_height==17);
    std::puts("PASS: 9 entry aliases, distinct ready snapshot, callback mutation visibility, render/task owner identity, live RECT/viewport views");
}
