#include "local_events.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include <cstring>

namespace neptune::business_owner {
void LocalEvents::lock()noexcept{while(lock_.test_and_set(std::memory_order_acquire)){}}
void LocalEvents::unlock()noexcept{lock_.clear(std::memory_order_release);}
void LocalEvents::emit(const char* format,const std::uint64_t* args){
    std::array<char,1024> text;
    const auto size=text_ansi::format(text.data(),format,args);
    if(!size)return;
    lock();auto& entry=entries_[next_];
    if(entry.text)memory_.release(memory_.user,entry.text);
    entry.text=static_cast<char*>(memory_.allocate(memory_.user,size+1));
    std::memcpy(entry.text,text.data(),size);entry.text[size]=0;entry.size=size;
    next_=(next_+1)%10;unlock();
}
std::array<std::string,10> LocalEvents::snapshot(){
    std::array<std::string,10> result;lock();
    try{for(std::size_t i=0;i<entries_.size();++i)if(entries_[i].text)
        result[i].assign(entries_[i].text,entries_[i].size);}
    catch(...){unlock();throw;}
    unlock();return result;
}
LocalEvents::~LocalEvents(){for(auto& entry:entries_)if(entry.text)memory_.release(memory_.user,entry.text);}
}
