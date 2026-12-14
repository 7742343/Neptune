#include "primary_task_advance.hpp"
#include <cstring>

namespace neptune::primary_task_advance {
namespace {
bool digit(unsigned char c){return c>='0'&&c<='9';}
bool leap(std::uint32_t year){return year%4==0&&(year%100!=0||year%400==0);}
bool matches_build_day(std::uint32_t stamp,std::uint32_t month,std::uint32_t day){
    // Original truncates timestamp + 8 hours to uint32 before day conversion.
    auto days=static_cast<std::uint32_t>(stamp+28800u)/86400u;
    std::uint32_t year=1970;
    while(days>=(leap(year)?366u:365u)){days-=leap(year)?366u:365u;++year;}
    constexpr std::uint32_t lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(month==2&&day>(leap(year)?29u:28u))return false;
    std::uint32_t parsed=day-1;
    for(std::uint32_t i=1;i<month;++i)parsed+=lengths[i-1]+(i==2&&leap(year)?1u:0u);
    return parsed==days;
}
}
bool expected_runtime_directory(const char* p){
    const auto c=static_cast<unsigned char>(*p);
    return ((c>='A'&&c<='Z')||(c>='a'&&c<='z'))&&std::strcmp(p+1,":\\Neptune")==0;
}
bool compatible_build(const State& s){
    if(!s.target_timestamp()||s.target_timestamp()>=s.build_timestamp||!s.reference_name)return false;
    const char* leaf=s.reference_name;
    for(const char* p=leaf;*p;++p)if(*p=='\\'||*p=='/')leaf=p+1;
    if(std::strcmp(leaf,s.executable_basename)!=0)return false;
    for(const auto* p=reinterpret_cast<const unsigned char*>(s.executable_basename);*p;){
        if(!digit(*p)){++p;continue;}
        std::uint32_t value=0,count=0;
        do{value=value*10+(*p-'0');++count;++p;}while(digit(*p));
        // First four-digit run with month 1..12 and day 1..31 wins; a later
        // date does not repair an earlier syntactically valid mismatch.
        if(count==4){
            const auto month=value/100,day=value%100;
            if(month>=1&&month<=12&&day>=1&&day<=31)return matches_build_day(s.build_timestamp,month,day);
        }
    }
    return false;
}
bool advance(State& s,primary_task_reset::Owners& o,const primary_task_reset::Memory& memory,
             const std::uint64_t& now,std::uint8_t& retain){
    if(o.tasks.primary_phase[1]){
        if(now-s.last_success>2000){primary_task_reset::reset(o,memory);s.last_success=now;}
        retain=0;return true;
    }
    if(o.tasks.primary_phase[0]<3){++o.tasks.primary_phase[0];return false;}
    if(!s.initialized){
        s.initialized=1;
        if(!expected_runtime_directory(s.runtime_directory))s.path_warning=1;
        s.compatible=static_cast<std::uint8_t>(compatible_build(s));
    }
    auto& p=o.primary_stage;
    if((s.previous_world&&s.previous_world!=p.world)||
       (s.previous_root&&s.previous_root!=p.root)||
       (s.previous_list&&s.previous_list!=p.list))primary_task_reset::reset_caches(o,memory);
    s.previous_world=p.world;o.frame.world.object=p.world;
    p.previous_names=p.names;p.previous_name_count=p.name_count;
    o.tasks.object.object=p.object;p.previous_instance=p.instance;o.frame.detail.object=p.level;
    p.previous_identifier=p.identifier;
    o.object_stage.bounds=p.classification;
    s.previous_list=p.list;o.tasks.split.root=p.list;
    s.previous_root=p.root;p.previous_root=p.root;
    o.frame.camera.object=p.camera;
    std::uint32_t extent;std::memcpy(&extent,reinterpret_cast<const std::uint8_t*>(p.classification)+8,4);
    o.tasks.object.blocked=static_cast<std::uint8_t>(extent==1);
    o.tasks.entity.root=p.entity;o.tasks.controls_root=p.controls;
    p.previous_scalars=p.scalars;s.last_success=now;
    if(!s.compatible)o.frame.camera.object=0;
    retain=1;return true;
}
}
