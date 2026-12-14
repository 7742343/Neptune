#include "startup_business.hpp"
#include <cstring>
#include <stdexcept>

namespace neptune::startup_business {
void Storage::initialize(const object_task_reset::Memory& memory){
    if(initialized_)throw std::logic_error("local business storage already initialized");
    if(identities_.account_flags)throw std::logic_error("identity table already has an owner");
    memory_=memory;
    identities_.account_flags=static_cast<identity_task_advance::AccountFlag*>(memory_.allocate(memory_.user,0x180000));
    std::memset(identities_.account_flags,0,0x180000);
    InitializeCriticalSectionEx(&identity_lock,0xffffff,0x1000000); //B21DC
    requests.head=nullptr;
    requests.tail=nullptr;
    InitializeCriticalSectionEx(&requests.lock,0xffffff,0x1000000); //1C63C -> B21DC
    initialized_=true;
}
void Storage::enqueue(std::uint32_t identifier,std::uint8_t operation){
    auto* node=static_cast<Request*>(memory_.allocate(memory_.user,sizeof(Request)));
    node->identifier=identifier;node->operation=operation;node->next=nullptr;
    EnterCriticalSection(&requests.lock);
    if(!requests.tail)requests.head=node;
    else requests.tail->next=node;
    requests.tail=node;
    LeaveCriticalSection(&requests.lock);
}
std::int32_t Storage::load_marks(const recovered::StartupEnvironment& registry){
    if(!initialized_)throw std::logic_error("local marks require initialized identity storage");
    std::uint32_t bytes=0;
    auto status=registry.get_binary(registry.context,recovered::RegistryArea::neptune,marks_key,nullptr,&bytes);
    if(status==ERROR_FILE_NOT_FOUND)return ERROR_SUCCESS;
    if(status!=ERROR_SUCCESS)return status;
    if(bytes<8||bytes%8)return ERROR_INVALID_DATA;
    auto* data=static_cast<std::uint32_t*>(memory_.allocate(memory_.user,bytes));
    auto got=bytes;status=registry.get_binary(registry.context,recovered::RegistryArea::neptune,marks_key,data,&got);
    if(status==ERROR_SUCCESS){
        if(got!=bytes||data[0]!=0x314d504eu||data[1]!=(bytes-8)/8)status=ERROR_INVALID_DATA;
        if(status==ERROR_SUCCESS)for(std::uint32_t i=0;i<data[1];++i)
            if(data[3+i*2]<1||data[3+i*2]>2){status=ERROR_INVALID_DATA;break;}
        // Validate the entire value before applying any entry to the real table.
        if(status==ERROR_SUCCESS)for(std::uint32_t i=0;i<data[1];++i){
            const auto key=data[2+i*2];auto* node=identities_.account_flags+std::uint16_t(key);
            while(node->valid&&node->identifier!=key){
                if(!node->next){
                    node->next=static_cast<identity_task_advance::AccountFlag*>(memory_.allocate(memory_.user,sizeof(*node)));
                    std::memset(node->next,0,sizeof(*node));
                }
                node=node->next;
            }
            node->identifier=key;node->flags=std::uint8_t((node->flags&0xfcu)|data[3+i*2]);node->valid=1;
        }
    }
    memory_.release(memory_.user,data);return status;
}
std::int32_t Storage::save_marks(const recovered::StartupEnvironment& registry){
    if(!initialized_)throw std::logic_error("local marks require initialized identity storage");
    std::uint64_t count=0;
    for(std::size_t i=0;i<65536;++i)for(auto* n=identities_.account_flags+i;n&&n->valid;n=n->next)
        if(n->flags&3u)++count;
    if(count>(UINT32_MAX-8u)/8u)return ERROR_BUFFER_OVERFLOW;
    const auto bytes=static_cast<std::uint32_t>(8+count*8);
    auto* data=static_cast<std::uint32_t*>(memory_.allocate(memory_.user,bytes));
    data[0]=0x314d504eu;data[1]=static_cast<std::uint32_t>(count);std::uint32_t at=2;
    for(std::size_t i=0;i<65536;++i)for(auto* n=identities_.account_flags+i;n&&n->valid;n=n->next)
        if(n->flags&3u){data[at++]=n->identifier;data[at++]=n->flags&3u;}
    // RegSetKeyValue replaces one binary value. No original server queue or
    // login cache is involved, and a failed write leaves the old value intact.
    const auto status=registry.set_binary(registry.context,recovered::RegistryArea::neptune,marks_key,data,bytes);
    memory_.release(memory_.user,data);return status;
}
Storage::~Storage(){
    if(!initialized_)return;
    // Reconstructed owner teardown, after worker join; the original normal
    // process exit delegates reclamation to the OS rather than this routine.
    while(requests.head){auto* node=requests.head;requests.head=node->next;memory_.release(memory_.user,node);}
    requests.tail=nullptr;
    for(std::size_t i=0;i<65536;++i){
        auto* node=identities_.account_flags[i].next;
        while(node){auto* next=node->next;memory_.release(memory_.user,node);node=next;}
    }
    memory_.release(memory_.user,identities_.account_flags);identities_.account_flags=nullptr;
    DeleteCriticalSection(&requests.lock);DeleteCriticalSection(&identity_lock);
}
}
