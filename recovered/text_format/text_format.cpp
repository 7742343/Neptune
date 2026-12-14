#include "text_format.hpp"
#include <cstring>
#include <cmath>

namespace neptune::text {
namespace {
template<class T,class U> T bits(const U& v) {
    static_assert(sizeof(T)==sizeof(U));T r;std::memcpy(&r,&v,sizeof(r));return r;
}
template<class T> T read(const void* p) {T r;std::memcpy(&r,p,sizeof(r));return r;}
std::size_t finish_integer(char16_t* out,std::size_t at,char16_t* b,std::size_t n,
    bool negative,std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    if(!(flags&left)) {
        if(width && (flags&zero) && (negative || (flags&(plus|space))))--width;
        while(n<precision && n<32)b[n++]=u'0';
        if(flags&zero)while(n<width && n<32)b[n++]=u'0';
    }
    if(flags&alternate) {
        if(!(flags&precision_set) && n && (n==precision || n==width)) {
            --n;if(n && base==16)--n;
        }
        if(base==16 || base==2) {
            if(n>=32)return reverse(out,at,b,n,width,flags);
            b[n++]=base==2?u'b':((flags&upper)?u'X':u'x');
        }
        if(n>=32)return reverse(out,at,b,n,width,flags);
        b[n++]=u'0';
    }
    if(n<32) {
        if(negative)b[n++]=u'-';
        else if(flags&plus)b[n++]=u'+';
        else if(flags&space)b[n++]=u' ';
    }
    return reverse(out,at,b,n,width,flags);
}
template<class T> std::size_t integer(char16_t* out,std::size_t at,T value,bool negative,
    std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    char16_t b[32];std::size_t n=0;
    if(value==0)flags&=~alternate;
    if(!(flags&precision_set) || value) {
        do {
            const auto digit=static_cast<unsigned>(value%base);
            b[n++]=static_cast<char16_t>(digit<10?u'0'+digit:((flags&upper)?u'A':u'a')+digit-10);
            value/=base;
        }while(value && n<32);
    }
    return finish_integer(out,at,b,n,negative,base,precision,width,flags);
}
template<class C> std::size_t string(char16_t* out,std::size_t at,const C* str,
    std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    std::size_t length=0;const std::size_t limit=precision?precision:SIZE_MAX;
    while(str[length] && length<limit)++length;
    std::uint32_t count=static_cast<std::uint32_t>(length);
    if((flags&precision_set) && count>precision)count=precision;
    if(!(flags&left))while(count<width){out[at++]=u' ';++count;}
    std::size_t i=0;
    while(str[i] && (!(flags&precision_set) || i<precision))out[at++]=static_cast<char16_t>(str[i++]);
    if(flags&left)while(count<width){out[at++]=u' ';++count;}
    return at;
}
}
std::uint32_t decimal(const char16_t*& p) {
    std::uint32_t value=0;
    while(static_cast<std::uint16_t>(*p-u'0')<10)value=value*10u+(*p++-u'0');
    return value;
}
std::size_t reverse(char16_t* out,std::size_t at,const char16_t* b,std::size_t n,
    std::uint32_t width,std::uint32_t flags) {
    const auto initial=at;
    if(!(flags&(left|zero)))for(std::size_t i=n;i<width;++i)out[at++]=u' ';
    while(n)out[at++]=b[--n];
    if(flags&left)while(at-initial<width)out[at++]=u' ';
    return at;
}
std::size_t unsigned32(char16_t* o,std::size_t a,std::uint32_t v,bool n,std::uint32_t b,std::uint32_t p,std::uint32_t w,std::uint32_t f) {
    return integer(o,a,v,n,b,p,w,f);
}
std::size_t unsigned64(char16_t* o,std::size_t a,std::uint64_t v,bool n,std::uint32_t b,std::uint32_t p,std::uint32_t w,std::uint32_t f) {
    return integer(o,a,v,n,b,p,w,f);
}
std::size_t floating(char16_t* out,std::size_t at,double value,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    if(!std::isfinite(value) || value>1e9 || value< -1e9)return reverse(out,at,u"0.0",3,width,flags);
    const bool negative=value<0.0;const double magnitude=negative?0.0-value:value;
    if(!(flags&precision_set))precision=6;
    static constexpr double powers[]={1.0,10.0,100.0,1000.0,10000.0,100000.0,1000000.0,10000000.0,100000000.0,1000000000.0};
    char16_t b[32];std::size_t n=0;
    while(precision>9 && n<32){b[n++]=u'0';--precision;}
    auto whole=static_cast<std::uint32_t>(static_cast<std::int32_t>(magnitude));
    double fraction=(magnitude-static_cast<double>(static_cast<std::int32_t>(whole)))*powers[precision];
    auto digits=static_cast<std::uint32_t>(static_cast<std::int64_t>(fraction));
    fraction-=static_cast<double>(digits);
    if(fraction>0.5) {
        ++digits;
        if(static_cast<double>(digits)>=powers[precision]){++whole;digits=0;}
    } else if(fraction>=0.5 && (digits==0 || (digits&1)))++digits;
    bool output_whole=precision==0;
    if(precision==0) {
        if(magnitude-static_cast<double>(static_cast<std::int32_t>(whole))>=0.5 && (whole&1))++whole;
    } else if(n<32) {
        do{--precision;b[n++]=static_cast<char16_t>(u'0'+digits%10);digits/=10;}while(digits && n<32);
        while(n<32) {
            const auto previous=precision--;
            if(previous==0){b[n++]=u'.';output_whole=true;break;}
            b[n++]=u'0';
        }
    }
    if(output_whole) {
        do{if(n>=32)break;b[n++]=static_cast<char16_t>(u'0'+whole%10);whole/=10;}while(whole);
    }
    if((flags&3)==zero) {
        if(width && (negative || (flags&(plus|space))))--width;
        while(n<width && n<32)b[n++]=u'0';
    }
    if(n<32) {
        if(negative)b[n++]=u'-';
        else if(flags&plus)b[n++]=u'+';
        else if(flags&space)b[n++]=u' ';
    }
    return reverse(out,at,b,n,width,flags);
}
std::uint32_t format(char16_t* out,const char16_t* p,const std::uint64_t* args) {
    std::size_t at=0;
    while(*p) {
        if(*p++!=u'%'){out[at++]=p[-1];continue;}
        std::uint32_t flags=0,width=0,precision=0;
        for(bool more=true;more;) {
            switch(*p) {
                case u'0':flags|=zero;break;case u'-':flags|=left;break;
                case u'+':flags|=plus;break;case u' ':flags|=space;break;
                case u'#':flags|=alternate;break;default:more=false;continue;
            }
            ++p;
        }
        if(static_cast<std::uint16_t>(*p-u'0')<10)width=decimal(p);
        else if(*p==u'*') {
            width=static_cast<std::uint32_t>(*args++);++p;
            if(width&0x80000000u){flags|=left;width=0u-width;}
        }
        if(*p==u'.') {
            ++p;flags|=precision_set;
            if(static_cast<std::uint16_t>(*p-u'0')<10)precision=decimal(p);
            else if(*p==u'*') {
                const auto v=static_cast<std::uint32_t>(*args++);++p;
                if(v && !(v&0x80000000u))precision=v;
            }
        }
        if(*p==u'h'){++p;flags|=short_integer;if(*p==u'h'){++p;flags|=character;}}
        else if(*p==u'l'){++p;flags|=long_integer;if(*p==u'l'){++p;flags|=long_long;}}
        else if(*p==u'z'){++p;flags|=long_long;}
        const char16_t type=*p++;
        switch(type) {
        case u'%':out[at++]=u'%';break;
        case u'c': {
            std::uint32_t count=1;
            if(!(flags&left))while(count<width){out[at++]=u' ';++count;}
            out[at++]=static_cast<char16_t>(*args++);
            if(flags&left)while(count<width){out[at++]=u' ';++count;}
            break;
        }
        case u's':at=string(out,at,reinterpret_cast<const char16_t*>(*args++),precision,width,flags);break;
        case u'S':at=string(out,at,reinterpret_cast<const signed char*>(*args++),precision,width,flags);break;
        case u'f':case u'F':
            at=floating(out,at,bits<double>(*args++),precision,width,flags|(type==u'F'?upper:0u));break;
        case u'v': {
            unsigned count=3;if(*p>=u'2' && *p<=u'4')count=*p++-u'0';
            if(!(flags&precision_set))precision=2;
            const float* vector=count==2?reinterpret_cast<const float*>(args):reinterpret_cast<const float*>(*args);
            for(unsigned i=0;i<count;++i) {
                if(i){out[at++]=u',';out[at++]=u' ';}
                at=floating(out,at,static_cast<double>(read<float>(reinterpret_cast<const char*>(vector)+i*4)),precision,0,precision_set);
            }
            ++args;break;
        }
        case u'p':at=unsigned64(out,at,*args++,false,16,precision,16,flags|0x21);break;
        case u'd':case u'i':case u'u':case u'x':case u'X':case u'o':case u'b': {
            std::uint32_t radix=10;
            if(type==u'x'||type==u'X')radix=16;else if(type==u'o')radix=8;else if(type==u'b')radix=2;
            else flags&=~alternate;
            if(type==u'X')flags|=upper;
            const bool is_signed=type==u'd'||type==u'i';
            if(!is_signed)flags&=~(plus|space);
            if(flags>>10)flags&=~zero;
            const auto raw=*args++;
            if(flags&long_long) {
                const bool negative=is_signed && (raw>>63);
                at=unsigned64(out,at,negative?0ull-raw:raw,negative,radix,precision,width,flags);
            } else {
                std::uint32_t value=static_cast<std::uint32_t>(raw);
                if(!(flags&long_integer)) {
                    if(flags&character)value=is_signed?static_cast<std::uint32_t>(static_cast<std::int32_t>(bits<std::int8_t>(static_cast<std::uint8_t>(raw)))):static_cast<std::uint8_t>(raw);
                    else if(flags&short_integer)value=is_signed?static_cast<std::uint32_t>(static_cast<std::int32_t>(bits<std::int16_t>(static_cast<std::uint16_t>(raw)))):static_cast<std::uint16_t>(raw);
                }
                const bool negative=is_signed && (value>>31);
                at=unsigned32(out,at,negative?0u-value:value,negative,radix,precision,width,flags);
            }
            break;
        }
        default:out[at++]=type;break;
        }
    }
    out[at]=0;return static_cast<std::uint32_t>(at);
}
}
