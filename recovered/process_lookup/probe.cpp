#include "process_lookup.hpp"
#include "win32_process_lookup.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace neptune::recovered;
namespace {
struct Item { std::uint32_t pid; std::vector<std::uint16_t> name; };
struct Model {
    std::uint64_t handle;
    std::int32_t first_result, next_result, close_result;
    std::size_t next_limit;
    std::vector<Item> entries;
    std::vector<std::string> calls;
    std::size_t index=0, next_count=0;
    ProcessEntry64* entry_address=nullptr;
};
std::uint64_t create(void* p, std::uint32_t flags, std::uint32_t pid) {
    auto& m=*static_cast<Model*>(p);m.calls.push_back("create:"+std::to_string(flags)+":"+std::to_string(pid));return m.handle;
}
void validate(Model& m,std::uint64_t h,ProcessEntry64* entry) {
    if(h!=m.handle||entry->byte_size!=0x238)throw std::runtime_error("snapshot callback contract");
    if(m.entry_address && m.entry_address!=entry)throw std::runtime_error("entry address changed");
    m.entry_address=entry;
}
void copy_item(Model& m,ProcessEntry64* entry) {
    const auto& item=m.entries[m.index];
    entry->process_id=item.pid;
    entry->executable_name.fill(0xcdcd);
    if(item.name.size()>259)throw std::runtime_error("name outside supported domain");
    std::copy(item.name.begin(),item.name.end(),entry->executable_name.begin());
    entry->executable_name[item.name.size()]=0;
}
std::int32_t first(void* p,std::uint64_t h,ProcessEntry64* entry) {
    auto& m=*static_cast<Model*>(p);validate(m,h,entry);m.calls.push_back("first:"+std::to_string(h)+":"+std::to_string(entry->byte_size));
    m.index=0;
    if(!m.first_result||m.entries.empty())return 0;
    copy_item(m,entry);return m.first_result;
}
std::int32_t next(void* p,std::uint64_t h,ProcessEntry64* entry) {
    auto& m=*static_cast<Model*>(p);validate(m,h,entry);m.calls.push_back("next:"+std::to_string(h)+":"+std::to_string(entry->byte_size));
    ++m.next_count;++m.index;
    if(!m.next_result||m.next_count>m.next_limit||m.index>=m.entries.size())return 0;
    copy_item(m,entry);return m.next_result;
}
std::int32_t close(void* p,std::uint64_t h) { auto& m=*static_cast<Model*>(p);m.calls.push_back("close:"+std::to_string(h));return m.close_result; }
std::vector<std::uint16_t> units(const std::string& s) {
    std::vector<std::uint16_t> out;if(s=="_")return out;if(s.size()%4)throw std::runtime_error("unit encoding");
    for(std::size_t i=0;i<s.size();i+=4)out.push_back(static_cast<std::uint16_t>(std::stoul(s.substr(i,4),nullptr,16)));
    return out;
}
int smoke() {
    wchar_t path[32768];const DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(n==0||n>=32768)return 10;
    const wchar_t* name=path;for(const wchar_t* p=path;*p;++p)if(*p==L'\\'||*p==L'/')name=p+1;
    std::vector<std::uint16_t> own_name;for(auto p=name;*p;++p)own_name.push_back(static_cast<std::uint16_t>(*p));own_name.push_back(0);
    const auto target=process_name_hash131_inferred(own_name.data());
    const auto got=find_process_id_by_name_hash_inferred(target,make_win32_process_lookup_environment());
    // Independent reference enumeration; no unrelated process names are retained.
    DWORD expected=0;HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(h==INVALID_HANDLE_VALUE||h==nullptr)return 11;
    PROCESSENTRY32W e{};e.dwSize=sizeof(e);
    if(Process32FirstW(h,&e))do {
        std::uint32_t v=0;for(auto p=e.szExeFile;*p;++p)v=v*131U+static_cast<std::uint16_t>(*p);
        if(v==target){expected=e.th32ProcessID;break;}
    }while(Process32NextW(h,&e));
    CloseHandle(h);
    const bool ok=got!=0&&got==expected&&got==GetCurrentProcessId();
    std::cout<<"{\"status\":\""<<(ok?"PASS":"FAIL")<<"\",\"scope\":\"real Win32 snapshot adapter self-process lookup\",\"matched_self\":"<<(ok?"true":"false")<<"}\n";
    return ok?0:12;
}
}
int main(int argc,char** argv) {
    try {
        if(argc==2&&std::string(argv[1])=="--win32-smoke")return smoke();
        std::string line;
        while(std::getline(std::cin,line)) {
            if(line.empty())continue;
            std::istringstream in(line);std::string id;std::uint32_t expected;std::size_t count;
            Model m{};in>>id>>expected>>m.handle>>m.first_result>>m.next_result>>m.close_result>>m.next_limit>>count;
            for(std::size_t i=0;i<count;++i){Item item;std::string encoded;in>>item.pid>>encoded;item.name=units(encoded);m.entries.push_back(std::move(item));}
            if(!in)throw std::runtime_error("input parse failed");
            auto result=find_process_id_by_name_hash_inferred(expected,{&m,create,first,next,close});
            std::cout<<"{\"id\":\""<<id<<"\",\"pid\":"<<result<<",\"calls\":[";
            for(std::size_t i=0;i<m.calls.size();++i){if(i)std::cout<<',';std::cout<<'"'<<m.calls[i]<<'"';}std::cout<<"]}\n";
        }
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 2;}
}
