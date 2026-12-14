// EB2-only API-input regression. This is neither a DMA backend nor a live
// game: all readable addresses/records are declared below; unknown reads fail.
#include "../vmm_discovery/target_selection.hpp"
#include "../pointer_transform/vmm_binding.hpp"
#include "../target_image/target_image.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

namespace d=neptune::vmm_discovery;
namespace p=neptune::pointer_transform;
namespace {
unsigned checks=0,cases=0;
void check(bool ok,const char* name){++checks;if(!ok)throw std::runtime_error(name);}
constexpr std::uint64_t head=0xffff800000100000ull,first=head+0x10000,second=head+0x20000;
constexpr std::uint64_t image=0x7ff600000000ull,threshold=0x06400000ull;
struct Input {
    d::KernelOffsets offsets{};
    d::ProcessLayout layout{0x800,0x20,0x600,0x610,0x900};
    std::uint32_t mixing=0x12345678,kernel_pid=4;
    d::EncodedProcessFields fields{};
    std::map<std::uint64_t,std::vector<unsigned char>> bytes;
    std::vector<std::uint64_t> reads,refreshes;
    std::vector<std::uint32_t> image_pids;
    std::uint64_t failed_address=0,short_address=0,invalid_once=0;
    bool transient_failure=false;
    std::uint32_t notices=0,information_calls=0;
    bool fail_information=false,wrong_pid=false,wrong_process=false,short_information=false,fail_refresh=false;
    unsigned stale_cache_mode=0,process_refreshes=0;
    bool cache_ready=false;
    neptune::memory::Handle handle;
    Input():handle(reinterpret_cast<std::uintptr_t>(this)){
        check(d::configure_kernel_offsets(offsets,18363),"declared offset row");
        fields=d::encode_process_fields(layout,mixing);
        node(head,4,"System",0,0,0,10,first);
        node(first,404,"TslGame.exe",0x04040001,threshold,image,100,second);
        node(second,408,"TslGame.exe",0x04040001,threshold,image+0x1000000,200,head);
    }
    template<class T>void put(std::uint64_t address,T value){
        std::vector<unsigned char> data(sizeof value);std::memcpy(data.data(),&value,sizeof value);bytes[address]=std::move(data);
    }
    template<class T>T get(std::uint64_t address)const{
        T value;const auto& data=bytes.at(address);check(data.size()==sizeof value,"declared field size");
        std::memcpy(&value,data.data(),sizeof value);return value;
    }
    void node(std::uint64_t process,std::uint32_t pid,const char* name,std::uint32_t flags,
        std::uint64_t ws,std::uint64_t base,std::uint64_t created,std::uint64_t next){
        put(process+offsets.fields[3],flags);
        std::vector<unsigned char> text(15);std::memcpy(text.data(),name,std::strlen(name));bytes[process+offsets.fields[9]]=std::move(text);
        put(process+layout.vm+layout.working_set_page,ws>>12);
        put(process+layout.section_base,base);put(process+layout.create_time,created);
        put(process+offsets.fields[7],std::uint64_t(pid));put(process+offsets.fields[8],next+offsets.fields[8]);
    }
    void image_page(std::uint64_t base,std::uint32_t timestamp){
        auto& page=bytes[base];page.assign(4096,0);
        auto store=[&]<class T>(std::size_t at,T value){std::memcpy(page.data()+at,&value,sizeof value);};
        store(0,std::uint16_t(0x5a4d));store(0x3c,std::int32_t(0x80));
        store(0x80,std::uint32_t(0x4550));store(0x86,std::uint16_t(2));
        store(0x88,timestamp);store(0x94,std::uint16_t(0xf0));
        store(0xd0,std::uint32_t(0x100000));
        std::memcpy(page.data()+0x188,".text",6);store(0x190,std::uint32_t(0x5000));store(0x194,std::uint32_t(0x1000));
        std::memcpy(page.data()+0x1b0,".data",6);store(0x1b8,std::uint32_t(0x3000));store(0x1bc,std::uint32_t(0x8000));
    }
    static Input& from(neptune::memory::Handle h){return *reinterpret_cast<Input*>(h);}
    static std::int32_t read(neptune::memory::Handle h,std::uint32_t pid,std::uint64_t address,void* out,
        std::uint32_t size,std::uint32_t* received,std::uint64_t flags){
        auto& self=from(h);self.reads.push_back(address);if(received)*received=0;
        check(flags==0||flags==1,"known read flags only");
        if(address==image+0x100&&pid==404&&size==8){
            const std::uint64_t sentinel=0x123456789abcdef0ull;std::memcpy(out,&sentinel,8);if(received)*received=8;return 1;
        }
        if(address==image||address==image+0x1000000){
            check(pid==(address==image?404u:408u)&&size==4096&&flags==0,"45A8 reads the selected user process, not kernel PID");
            self.image_pids.push_back(pid);
            if(self.stale_cache_mode&&!self.cache_ready)return 0;
        }else check(pid==self.kernel_pid,"kernel access PID is separate from selected PID");
        const auto found=self.bytes.find(address);
        if(found==self.bytes.end()||found->second.size()!=size)return 0;
        if(address==self.failed_address){if(self.transient_failure)self.failed_address=0;return 0;}
        if(address==self.invalid_once){
            check(size==8,"declared transient link width");const std::uint64_t invalid=1;
            std::memcpy(out,&invalid,8);if(received)*received=8;self.invalid_once=0;return 1;
        }
        const auto count=size-(address==self.short_address?1u:0u);
        if(address==self.short_address&&self.transient_failure)self.short_address=0;
        std::memcpy(out,found->second.data(),count);if(received)*received=count;return 1;
    }
    static std::int32_t information(neptune::memory::Handle h,std::uint32_t pid,void* out,std::uint64_t* size){
        auto& self=from(h);++self.information_calls;
        std::uint64_t magic;std::uint16_t version;std::memcpy(&magic,out,8);std::memcpy(&version,static_cast<unsigned char*>(out)+8,2);
        check(magic==0xc0ffee663df9301eull&&version==7&&*size==448,"original VMM information input ABI");
        if(self.fail_information||(self.stale_cache_mode==1&&!self.cache_ready))return 0;
        std::uint64_t process=0;
        for(auto address:{head,first,second})if(self.get<std::uint64_t>(address+self.offsets.fields[7])==pid){process=address;break;}
        if(!process)return 0;
        auto* data=static_cast<unsigned char*>(out);const auto actual_pid=pid+(self.wrong_pid?4u:0u);
        const auto actual_process=process+((self.wrong_process||(self.stale_cache_mode==2&&!self.cache_ready))?0x10000u:0u);
        std::memcpy(data+0x18,&actual_pid,4);std::memcpy(data+0x88,&actual_process,8);
        if(self.short_information)*size=0x88;
        return 1;
    }
    static std::int32_t config(neptune::memory::Handle h,std::uint64_t option,std::uint64_t value){
        auto& self=from(h);check(value==0,"refresh value zero");self.refreshes.push_back(option);
        if(option==0x2001000100000000ull){
            ++self.process_refreshes;
            if(!self.fail_refresh)self.cache_ready=true;
        }
        return !self.fail_refresh;
    }
    static void notice(void* ptr,std::uint64_t option){
        auto& self=*static_cast<Input*>(ptr);check(!self.refreshes.empty()&&self.refreshes.back()==option,"refresh notice argument");++self.notices;
    }
    d::TargetSelectionEnvironment environment(){return {{handle,kernel_pid,read},offsets,fields,mixing,head,information,{handle,config,this,notice}};}
    d::TargetSelectionStatus scan(d::TargetProcess& target){
        ++cases;const auto status=d::select_target_once(target,environment());
        auto expected=std::vector<std::uint64_t>{0x2001100000000000ull,0x2001080000000000ull};
        if(process_refreshes)expected.push_back(0x2001000100000000ull);
        check(process_refreshes<=1&&refreshes==expected,"original ordered refresh pair and conditional single recovery");
        return status;
    }
    unsigned reads_of(std::uint64_t address)const{unsigned count=0;for(auto value:reads)count+=value==address;return count;}
};
void clear_result(const d::TargetProcess& t){check(!t.pid&&!t.flags&&!t.eprocess&&!t.image_base&&!t.creation_time&&!t.working_set,"failure must not retain an old target");}
void stale_cache_regression(){
    for(unsigned mode=1;mode<=2;++mode){
        Input in;in.stale_cache_mode=mode;d::TargetProcess target{};
        in.image_page(image,0x10203040);
        ++cases;
        const auto status=d::select_target_once(target,in.environment());
        if(status!=d::TargetSelectionStatus::found){
            std::cout<<"{\"status\":\"FAIL\",\"case\":\"stale-process-cache\",\"mode\":"<<mode
                <<",\"selection_status\":"<<static_cast<unsigned>(status)
                <<",\"information_calls\":"<<in.information_calls<<",\"process_refreshes\":"<<in.process_refreshes
                <<",\"image_reads\":"<<in.image_pids.size()<<"}\n";
        }
        check(status==d::TargetSelectionStatus::found,"existing kernel candidate must reach original cache recovery, not disappear");
        check(target.pid==404&&target.eprocess==first&&target.creation_time==100&&target.image_base==image,
            "cache recovery preserves the actual selected instance");
        check(in.refreshes==std::vector<std::uint64_t>{0x2001100000000000ull,0x2001080000000000ull,0x2001000100000000ull},
            "original mismatch refresh follows the two scan refreshes exactly once");
        check(in.information_calls==1&&in.process_refreshes==1&&in.cache_ready,"one original information query and one recovery refresh");
        neptune::target_image::SelectedImage selected_image{in.handle,target};
        check(selected_image.inspect(Input::read)==0&&selected_image.state.timestamp==0x10203040,
            "actual image consumer can read only after process cache recovery");
        const p::TargetView view{in.handle,target.pid,target.eprocess,target.creation_time,target.image_base,in.kernel_pid,in.layout};
        p::TargetReader reader{view,{Input::read,Input::information}};
        check(bool(reader.begin()),"same instance passes unchanged TargetReader checks after recovery");
        std::uint64_t sentinel=0;const auto read=reader.reader();
        check(read.read(read.user,image+0x100,&sentinel,8)&&sentinel==0x123456789abcdef0ull,
            "post-discovery consumer reads declared target bytes, not a success flag");
        check(bool(reader.finish()),"post-discovery instance remains stable");
    }
    {
        Input in;in.stale_cache_mode=1;in.fail_refresh=true;in.image_page(image,0x10203040);
        d::TargetProcess target{};++cases;
        check(d::select_target_once(target,in.environment())==d::TargetSelectionStatus::found,
            "original refresh failure still reaches image check");
        check(in.process_refreshes==1&&!in.cache_ready&&in.notices==3,"failed refresh remains visible without fabricating a cache");
        neptune::target_image::SelectedImage selected_image{in.handle,target};
        check(selected_image.inspect(Input::read)==-1,"unreadable target still fails at the actual image read");
        const p::TargetView view{in.handle,target.pid,target.eprocess,target.creation_time,target.image_base,in.kernel_pid,in.layout};
        p::TargetReader reader{view,{Input::read,Input::information}};
        check(!reader.begin(),"failed recovery cannot activate the downstream target reader");
    }
}
}
int main(int argc,char** argv){try{
    char host[256]{};DWORD length=sizeof host;
    check(GetComputerNameA(host,&length)&&std::string(host)=="PC-20260922EB2","EB2 execution identity");
    if(argc==2&&std::string(argv[1])=="--cache-recovery"){
        stale_cache_regression();
        std::cout<<"{\"status\":\"PASS\",\"cases\":"<<cases<<",\"checks\":"<<checks
            <<",\"scope\":\"kernel candidate -> original cache refresh -> actual image and TargetReader consumers\",\"real_DMA\":false,\"whole_application\":false}\n";
        return 0;
    }
    {
        Input in;d::TargetProcess target{};
        check(in.scan(target)==d::TargetSelectionStatus::found,"full selection");
        check(target.pid==404&&target.eprocess==first&&target.image_base==image&&target.creation_time==100
            &&target.working_set==threshold&&target.flags==0x04040001,"equal working set retains first, not newer process");
        check(in.reads_of(second+in.offsets.fields[7])==1&&in.reads_of(second+in.layout.create_time)==0,"loser still reads PID, not creation time");
        check(in.information_calls==1,"confirm selected process using original API");
        const p::TargetView view{in.handle,target.pid,target.eprocess,target.creation_time,target.image_base,in.kernel_pid,in.layout};
        p::TargetReader reader{view,{Input::read,Input::information}};
        check(bool(reader.begin()),"selected owner reaches real TargetReader implementation");
        std::uint64_t sentinel=0;auto read=reader.reader();
        check(read.read(read.user,image+0x100,&sentinel,8)&&sentinel==0x123456789abcdef0ull,"actual target reader consumes declared target bytes");
        check(bool(reader.finish())&&!read.read(read.user,image+0x100,&sentinel,8),"transaction completes and revokes reads");
        ++target.creation_time;check(!reader.begin(),"stale instance rejected by same consumer");
    }
    {
        Input in;d::TargetProcess target{};
        neptune::target_image::SelectedImage selected_image{in.handle,target};
        in.image_page(image,0x10203040);in.image_page(image+0x1000000,0x50607080);
        check(in.scan(target)==d::TargetSelectionStatus::found,"select before original image parser");
        check(selected_image.inspect(Input::read)==0,"selected process reaches actual45A8 source");
        check(selected_image.state.timestamp==0x10203040&&selected_image.state.text_rva==0x1000
            &&selected_image.state.text_size==0x5000&&selected_image.state.text_limit==image+0x6000-31
            &&selected_image.state.data_rva==0x8000&&selected_image.state.data_size==0x3000
            &&selected_image.state.data_limit==image+0xb000-8,"original target-image outputs retained");
        in.put(second+in.layout.vm+in.layout.working_set_page,(threshold+4096)>>12);
        in.refreshes.clear();
        check(in.scan(target)==d::TargetSelectionStatus::found&&target.pid==408,"subsequent selection changes canonical target");
        check(selected_image.inspect(Input::read)==0&&selected_image.state.timestamp==0x50607080
            &&selected_image.state.text_limit==target.image_base+0x6000-31,"image owner follows target reference without rebind");
        const auto previous=selected_image.state;
        in.failed_address=target.image_base;
        check(selected_image.inspect(Input::read)==-1,"original API failure status");
        in.failed_address=0;in.short_address=target.image_base;
        check(selected_image.inspect(Input::read)==-2,"original short-read status");
        in.short_address=0;in.bytes[target.image_base][0]=0;
        check(selected_image.inspect(Input::read)==-3,"original invalid-header status");
        check(previous.timestamp==selected_image.state.timestamp&&previous.text_rva==selected_image.state.text_rva
            &&previous.text_size==selected_image.state.text_size&&previous.text_limit==selected_image.state.text_limit
            &&previous.data_rva==selected_image.state.data_rva&&previous.data_size==selected_image.state.data_size
            &&previous.data_limit==selected_image.state.data_limit,"failed retry cannot invent new image outputs");
        check(in.image_pids==std::vector<std::uint32_t>{404,408,408,408,408},"selected PID consumed on every read");
        target={};bool rejected=false;
        try{selected_image.inspect(Input::read);}catch(const std::logic_error&){rejected=true;}
        check(rejected&&in.image_pids.size()==5,"missing selection cannot read an old PID");
    }
    {
        Input in;d::TargetProcess target{};in.put(second+in.layout.vm+in.layout.working_set_page,(threshold+4096)>>12);
        in.put(second+in.layout.create_time,std::uint64_t(50));
        check(in.scan(target)==d::TargetSelectionStatus::found&&target.pid==408&&target.creation_time==50,"larger working set wins despite older creation time");
    }
    for(unsigned kind=0;kind<5;++kind){
        Input in;d::TargetProcess target{};
        switch(kind){
        case 0:in.bytes[first+in.offsets.fields[9]][0]='t';break;
        case 1:in.put(first+in.offsets.fields[3],std::uint32_t(0x04040005));break;
        case 2:in.put(first+in.layout.vm+in.layout.working_set_page,(threshold-4096)>>12);break;
        case 3:in.put(first+in.layout.section_base,image+1);break;
        case 4:in.failed_address=first+in.offsets.fields[3];break;
        }
        check(in.scan(target)==d::TargetSelectionStatus::found&&target.pid==408,"candidate rejection reaches next actual list entry");
    }
    {
        Input in;d::TargetProcess target{999,1,1,1,1,1};
        in.put(first+in.offsets.fields[3],std::uint32_t(0));in.put(second+in.offsets.fields[3],std::uint32_t(0));
        check(in.scan(target)==d::TargetSelectionStatus::not_found&&in.information_calls==0,"empty target selection is not success");clear_result(target);
    }
    for(unsigned kind=0;kind<3;++kind){
        Input in;d::TargetProcess target{999,1,1,1,1,1};
        in.transient_failure=true;
        if(kind==0)in.failed_address=second+in.offsets.fields[8];
        if(kind==1)in.short_address=second+in.offsets.fields[8];
        if(kind==2)in.invalid_once=second+in.offsets.fields[8];
        check(in.scan(target)==d::TargetSelectionStatus::found&&target.pid==404&&in.information_calls==1,
            "original nonzero head return revisits list and retains the candidate until a complete traversal");
    }
    for(unsigned kind=0;kind<8;++kind){
        Input in;d::TargetProcess target{999,1,1,1,1,1};
        switch(kind){
        case 0:in.fail_information=true;break;
        case 1:in.wrong_pid=true;break;
        case 2:in.wrong_process=true;break;
        case 3:in.short_information=true;break;
        case 4:in.short_address=first+in.offsets.fields[7];break;
        case 5:in.put(first+in.offsets.fields[7],std::uint64_t(0x80000194));break;
        case 6:in.put(first+in.offsets.fields[7],std::uint64_t(405));break;
        case 7:in.put(first+in.layout.create_time,std::uint64_t(0));break;
        }
        const auto result=in.scan(target);
        if(kind<4){
            check(result==d::TargetSelectionStatus::found&&target.pid==404&&target.eprocess==first,
                "original VMM metadata mismatch cannot discard the selected kernel instance");
            check(in.process_refreshes==((kind==0||kind==2)?1u:0u),
                "original E7B10 tests API result and EPROCESS, not returned PID or size");
        }else{
            check(result==d::TargetSelectionStatus::identity_failed,"invalid selected PID or creation time is not published");clear_result(target);
        }
    }
    {
        Input in;d::TargetProcess target{};in.fail_refresh=true;
        check(in.scan(target)==d::TargetSelectionStatus::found&&in.notices==2,"original refresh failures remain observable without changing retry semantics");
    }
    {
        Input in;d::TargetProcess target{999,1,1,1,1,1};auto env=in.environment();env.memory.read=nullptr;
        check(d::select_target_once(target,env)==d::TargetSelectionStatus::unavailable&&in.refreshes.empty(),"missing reader fails before side effects");clear_result(target);
    }
    stale_cache_regression();
    std::cout<<"{\"status\":\"PASS\",\"cases\":"<<cases<<",\"checks\":"<<checks
        <<",\"scope\":\"declared API bytes -> original conditional refresh -> actual TargetReader and45A8 image consumer\","
        "\"live_snapshot\":false,\"real_DMA\":false,\"whole_application\":false,\"original_4900_stack_provenance_resolved\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
