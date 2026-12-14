#include "local_validation.hpp"
#include <cstring>
namespace neptune::local_validation {
namespace {
bool digit(char16_t c){return std::uint16_t(c-u'0')<=9;}
bool letter(char16_t c){return std::uint16_t(c-u'a')<=25||std::uint16_t(c-u'A')<=25;}
char16_t lower(char16_t c){return std::uint16_t(c-u'A')<=25?char16_t(c+32):c;}
bool prefix(const char16_t* s,const char16_t* p){for(;*p;++s,++p)if(!*s||lower(*s)!=lower(*p))return false;return true;}
}
std::uint8_t ipv4(const char16_t* text){
    if(!text||!*text)return 0;
    unsigned dots=0,length=0,number=0;bool zero=false;
    for(;*text;++text){
        const auto ch=*text;
        if(ch==u'.'){
            if(!length||dots>2||(length>1&&zero)||number>255)return 0;
            ++dots;length=number=0;zero=false;
        }else{
            if(!digit(ch)||++length>3)return 0;
            if(length==1)zero=ch==u'0';
            number=number*10+ch-u'0';if(number>255)return 0;
        }
    }
    return dots==3&&length&&!(length>1&&zero);
}
std::uint8_t port(const char16_t* text){
    if(!text||!*text)return 0;
    unsigned number=0,length=0;
    for(const auto* p=text;*p;++p){
        if(!digit(*p)||number>6553||(number==6553&&*p>u'5'))return 0;
        number=number*10+*p-u'0';if(++length>5)return 0;
    }
    return number>=1&&(length==1||*text!=u'0');
}
std::uint8_t hostname(const char16_t* text){
    if(!text||!*text)return 0;
    if(ipv4(text))return 1;
    unsigned length=0;bool has_letter=false;char16_t previous=0;
    for(;*text;previous=*text,++text){
        const auto ch=*text;
        if(ch==u'.'){if(!length||previous==u'-')return 0;length=0;}
        else{
            if(ch==u'-'){if(!length)return 0;}
            else if(letter(ch))has_letter=true;
            else if(!digit(ch))return 0;
            if(length>62)return 0;
            ++length;
        }
    }
    return length&&previous!=u'-'&&has_letter;
}
std::uint8_t parse_endpoint(const char16_t* input,char16_t* host,std::size_t host_capacity,char16_t* service,std::size_t service_capacity){
    if(!host||host_capacity<2)return 0;
    *host=0;if(service&&service_capacity)*service=0;
    if(!input)return 0;
    while(*input==u' '||*input==u'\t')++input;
    const auto* end=input;while(*end)++end;
    while(end>input&&(end[-1]==u' '||end[-1]==u'\t'))--end;
    if(end==input||end-input>=31)return 0;
    const std::size_t scheme=prefix(input,u"https://")?8:prefix(input,u"http://")?7:0;
    const auto* start=input+scheme;auto* stop=start;
    while(stop<end&&*stop!=u'/'&&*stop!=u'?'&&*stop!=u'#')++stop;
    const char16_t* colon=nullptr;
    for(auto* p=start;p<stop;++p)if(*p==u':'){if(colon)return 0;colon=p;}
    const auto* host_end=colon?colon:stop;
    if(colon){
        const auto count=std::size_t(stop-colon-1);if(count<1||count>5)return 0;
        char16_t number[8]{};
        for(std::size_t i=0;i<count;++i){if(!digit(colon[i+1]))return 0;number[i]=colon[i+1];}
        if(!port(number))return 0;
        if(service){if(service_capacity<=count)return 0;std::memcpy(service,number,(count+1)*2);}
    }
    auto count=std::size_t(host_end-start);
    if(!count)return 0;
    if(start[count-1]==u'.'&&!--count)return 0;
    if(count+scheme>=host_capacity)return 0;
    if(scheme)std::memcpy(host,input,scheme*2);
    std::memcpy(host+scheme,start,count*2);host[scheme+count]=0;
    if(count>=31)return 0;
    char16_t name[32];std::memcpy(name,start,count*2);name[count]=0;
    return hostname(name);
}
std::uint8_t endpoint(const char16_t* text){char16_t host[36],service[8];return parse_endpoint(text,host,31,service,6);}
std::uint8_t parse_resolution(const char16_t* text,std::uint16_t* width,std::uint16_t* height){
    // Original callers always provide a valid terminated string, including empty.
    unsigned x=0,y=0;bool first=true;
    for(;*text;++text){
        if(digit(*text)){
            auto& n=first?x:y;n=n*10+*text-u'0';if(n>10000)return 0;
        }else if(first&&x)first=false;
        else if(y)break;
    }
    if(x<100||x>=10000||y<100||y>=10000||y*2>x*3||x>y*4)return 0;
    if(width)*width=static_cast<std::uint16_t>(x);
    if(height)*height=static_cast<std::uint16_t>(y);
    return 1;
}
std::uint8_t resolution(const char16_t* text){return parse_resolution(text,nullptr,nullptr);}
std::uint8_t uuid(const char16_t*){return 1;} // Matches MOV AL,1; RET at B5888.
}
