#include "text_format_ansi.hpp"
#include <cstring>
#include <cmath>

namespace neptune::text_ansi {
namespace {
template<class T,class U> T bits(const U& v) {
    static_assert(sizeof(T)==sizeof(U));T r;std::memcpy(&r,&v,sizeof(r));return r;
}
template<class T> T read(const void* p) {T r;std::memcpy(&r,p,sizeof(r));return r;}
std::size_t finish_integer(char* out,std::size_t at,char* b,std::size_t n,
    bool negative,std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    if(!(flags&left)) {
        if(width && (flags&zero) && (negative || (flags&(plus|space))))--width;
        while(n<precision && n<32)b[n++]='0';
        if(flags&zero)while(n<width && n<32)b[n++]='0';
    }
    if(flags&alternate) {
        if(!(flags&precision_set) && n && (n==precision || n==width)) {
            --n;if(n && base==16)--n;
        }
        if(base==16 || base==2) {
            if(n>=32)return reverse(out,at,b,n,width,flags);
            b[n++]=base==2?'b':((flags&upper)?'X':'x');
        }
        if(n>=32)return reverse(out,at,b,n,width,flags);
        b[n++]='0';
    }
    if(n<32) {
        if(negative)b[n++]='-';
        else if(flags&plus)b[n++]='+';
        else if(flags&space)b[n++]=' ';
    }
    return reverse(out,at,b,n,width,flags);
}
template<class T> std::size_t integer(char* out,std::size_t at,T value,bool negative,
    std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    char b[32];std::size_t n=0;
    if(value==0)flags&=~alternate;
    if(!(flags&precision_set) || value) {
        do {
            const auto digit=static_cast<unsigned>(value%base);
            b[n++]=static_cast<char>(digit<10?'0'+digit:((flags&upper)?'A':'a')+digit-10);
            value/=base;
        }while(value && n<32);
    }
    return finish_integer(out,at,b,n,negative,base,precision,width,flags);
}
template<class C> std::size_t string(char* out,std::size_t at,const C* str,
    std::uint32_t precision,std::uint32_t width,std::uint32_t flags, C terminator=C{},bool complement=false) {
    std::size_t length=0;const std::size_t limit=precision?precision:SIZE_MAX;
    while(str[length]!=terminator && length<limit)++length;
    std::uint32_t count=static_cast<std::uint32_t>(length);
    if((flags&precision_set) && count>precision)count=precision;
    if(!(flags&left))while(count<width){out[at++]=' ';++count;}
    std::size_t i=0;
    while(str[i]!=terminator && (!(flags&precision_set) || i<precision)) {
        const auto value=static_cast<std::uint8_t>(str[i++]);
        out[at++]=static_cast<char>(complement?static_cast<std::uint8_t>(~value):value);
    }
    if(flags&left)while(count<width){out[at++]=' ';++count;}
    return at;
}
}
std::uint32_t decimal(const char*& p) {
    std::uint32_t value=0;
    while(static_cast<std::uint8_t>(*p-'0')<10)value=value*10u+(*p++-'0');
    return value;
}
std::size_t reverse(char* out,std::size_t at,const char* b,std::size_t n,
    std::uint32_t width,std::uint32_t flags) {
    const auto initial=at;
    if(!(flags&(left|zero)))for(std::size_t i=n;i<width;++i)out[at++]=' ';
    while(n)out[at++]=b[--n];
    if(flags&left)while(at-initial<width)out[at++]=' ';
    return at;
}
std::size_t unsigned32(char* o,std::size_t a,std::uint32_t v,bool n,std::uint32_t b,std::uint32_t p,std::uint32_t w,std::uint32_t f) {
    return integer(o,a,v,n,b,p,w,f);
}
std::size_t unsigned64(char* o,std::size_t a,std::uint64_t v,bool n,std::uint32_t b,std::uint32_t p,std::uint32_t w,std::uint32_t f) {
    return integer(o,a,v,n,b,p,w,f);
}
std::size_t floating(char* out,std::size_t at,double value,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    if(!std::isfinite(value) || value>1e9 || value< -1e9)return reverse(out,at,"0.0",3,width,flags);
    const bool negative=value<0.0;const double magnitude=negative?0.0-value:value;
    if(!(flags&precision_set))precision=6;
    static constexpr double powers[]={1.0,10.0,100.0,1000.0,10000.0,100000.0,1000000.0,10000000.0,100000000.0,1000000000.0};
    char b[32];std::size_t n=0;
    while(precision>9 && n<32){b[n++]='0';--precision;}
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
        do{--precision;b[n++]=static_cast<char>('0'+digits%10);digits/=10;}while(digits && n<32);
        while(n<32) {
            const auto previous=precision--;
            if(previous==0){b[n++]='.';output_whole=true;break;}
            b[n++]='0';
        }
    }
    if(output_whole) {
        do{if(n>=32)break;b[n++]=static_cast<char>('0'+whole%10);whole/=10;}while(whole);
    }
    if((flags&3)==zero) {
        if(width && (negative || (flags&(plus|space))))--width;
        while(n<width && n<32)b[n++]='0';
    }
    if(n<32) {
        if(negative)b[n++]='-';
        else if(flags&plus)b[n++]='+';
        else if(flags&space)b[n++]=' ';
    }
    return reverse(out,at,b,n,width,flags);
}
std::uint32_t format(char* out,const char* p,const std::uint64_t* args) {
    std::size_t at=0;
    while(*p) {
        if(*p++!='%'){out[at++]=p[-1];continue;}
        std::uint32_t flags=0,width=0,precision=0;
        for(bool more=true;more;) {
            switch(*p) {
                case '0':flags|=zero;break;case '-':flags|=left;break;
                case '+':flags|=plus;break;case ' ':flags|=space;break;
                case '#':flags|=alternate;break;default:more=false;continue;
            }
            ++p;
        }
        if(static_cast<std::uint8_t>(*p-'0')<10)width=decimal(p);
        else if(*p=='*') {
            width=static_cast<std::uint32_t>(*args++);++p;
            if(width&0x80000000u){flags|=left;width=0u-width;}
        }
        if(*p=='.') {
            ++p;flags|=precision_set;
            if(static_cast<std::uint8_t>(*p-'0')<10)precision=decimal(p);
            else if(*p=='*') {
                const auto v=static_cast<std::uint32_t>(*args++);++p;
                if(v && !(v&0x80000000u))precision=v;
            }
        }
        if(*p=='h'){++p;flags|=short_integer;if(*p=='h'){++p;flags|=character;}}
        else if(*p=='l'){++p;flags|=long_integer;if(*p=='l'){++p;flags|=long_long;}}
        else if(*p=='z'){++p;flags|=long_long;}
        const char type=*p++;
        switch(type) {
        case '%':out[at++]='%';break;
        case 'c': {
            std::uint32_t count=1;
            if(!(flags&left))while(count<width){out[at++]=' ';++count;}
            out[at++]=static_cast<char>(*args++);
            if(flags&left)while(count<width){out[at++]=' ';++count;}
            break;
        }
        case 's':at=string(out,at,reinterpret_cast<const char*>(*args++),precision,width,flags);break;
        case 'S':at=string(out,at,reinterpret_cast<const char16_t*>(*args++),precision,width,flags);break;
        case 'e':at=string(out,at,reinterpret_cast<const std::uint8_t*>(*args++),precision,width,flags,std::uint8_t{0xff},true);break;
        case 'f':case 'F':
            at=floating(out,at,bits<double>(*args++),precision,width,flags|(type=='F'?upper:0u));break;
        case 'v': {
            unsigned count=3;if(*p>='2' && *p<='4')count=*p++-'0';
            if(!(flags&precision_set))precision=2;
            const float* vector=count==2?reinterpret_cast<const float*>(args):reinterpret_cast<const float*>(*args);
            for(unsigned i=0;i<count;++i) {
                if(i){out[at++]=',';out[at++]=' ';}
                at=floating(out,at,static_cast<double>(read<float>(reinterpret_cast<const char*>(vector)+i*4)),precision,0,precision_set);
            }
            ++args;break;
        }
        case 'p':at=unsigned64(out,at,*args++,false,16,precision,16,flags|0x21);break;
        case 'd':case 'i':case 'u':case 'x':case 'X':case 'o':case 'b': {
            std::uint32_t radix=10;
            if(type=='x'||type=='X')radix=16;else if(type=='o')radix=8;else if(type=='b')radix=2;
            else flags&=~alternate;
            if(type=='X')flags|=upper;
            const bool is_signed=type=='d'||type=='i';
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
