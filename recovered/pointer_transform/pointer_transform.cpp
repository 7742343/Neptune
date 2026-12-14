#include "pointer_transform.hpp"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace neptune::pointer_transform {
namespace {
std::uint64_t mask(unsigned bits){return bits==64?~std::uint64_t(0):(std::uint64_t(1)<<bits)-1;}
std::uint64_t sext(std::uint64_t v,unsigned bits){const auto sign=std::uint64_t(1)<<(bits-1);return (v^sign)-sign;}
bool allowed(unsigned r){return r<3||(r>=8&&r<=11);}
struct Failure {Error error;std::size_t offset;};
struct Parser {
    const std::uint8_t* bytes;std::size_t size,pos=10,start=10;unsigned rex=0;bool has_rex=false,operand16=false,address32=false;
    std::array<bool,16> defined{};
    Parser(const std::uint8_t* p,std::size_t n):bytes(p),size(n){defined[0]=defined[1]=true;}
    [[noreturn]] void fail(Error e)const{throw Failure{e,start};}
    unsigned byte(){if(pos>=size)fail(Error::truncated);return bytes[pos++];}
    std::uint64_t immediate(unsigned n,bool sign=false){if(n>size-pos)fail(Error::truncated);std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint64_t(byte())<<(i*8);return sign?sext(v,n*8):v;}
    unsigned width()const{return rex&8?64:operand16?16:32;}
    Operand imm(std::uint64_t value){Operand o;o.kind=Kind::immediate;o.immediate=value;return o;}
    Operand reg(unsigned code,unsigned bits){
        Operand o;o.kind=Kind::reg;o.bits=static_cast<std::uint8_t>(bits);
        if(bits==8&&!has_rex&&code>=4&&code<8){o.reg=static_cast<std::uint8_t>(code-4);o.shift=8;}
        else o.reg=static_cast<std::uint8_t>(code);
        if(!allowed(o.reg))fail(Error::register_);
        return o;
    }
    Operand rm(unsigned modrm,unsigned bits,bool address=false,bool ignored=false){
        const auto mode=modrm>>6,low=modrm&7;const auto code=low+((rex&1)?8:0);
        if(mode==3){if(address)fail(Error::memory);return ignored?Operand{}:reg(code,bits);}
        if(!address&&!ignored)fail(Error::memory);
        Operand o;o.kind=Kind::address;o.address_bits=address32?32:64;
        unsigned base=code,index=16,scale=1;bool disp32=false;
        if(low==4){const auto sib=byte();scale=1u<<(sib>>6);const auto ilow=(sib>>3)&7;index=ilow+((rex&2)?8:0);if(ilow==4&&!(rex&2))index=16;base=(sib&7)+((rex&1)?8:0);if((sib&7)==5&&mode==0){base=16;disp32=true;}}
        else if(low==5&&mode==0){if(!ignored)fail(Error::register_);base=16;disp32=true;}
        if(mode==1)o.immediate=immediate(1,true);else if(mode==2||disp32)o.immediate=immediate(4,true);
        if(!ignored&&((base!=16&&!allowed(base))||(index!=16&&!allowed(index))))fail(Error::register_);
        o.base=static_cast<std::uint8_t>(base);o.index=static_cast<std::uint8_t>(index);o.scale=static_cast<std::uint8_t>(scale);return o;
    }
    bool same(const Operand& a,const Operand& b)const{return a.kind==Kind::reg&&b.kind==Kind::reg&&a.reg==b.reg&&a.bits==b.bits&&a.shift==b.shift;}
    void need(const Operand& o){
        if(o.kind==Kind::reg&&!defined[o.reg])fail(Error::undefined_input);
        if(o.kind==Kind::address&&((o.base!=16&&!defined[o.base])||(o.index!=16&&!defined[o.index])))fail(Error::undefined_input);
    }
    void validate(const Instruction& i){
        if(i.op==Operation::nop)return;
        const bool zero=(i.op==Operation::xor_||i.op==Operation::sub)&&same(i.dst,i.src);
        if(!zero){
            if(i.op!=Operation::mov&&i.op!=Operation::movsx&&i.op!=Operation::lea&&!(i.op==Operation::mul&&i.extra.kind!=Kind::none))need(i.dst);
            need(i.src);need(i.extra);
        }
        if(i.op==Operation::cmp||i.op==Operation::test)return;
        if(i.dst.kind!=Kind::reg)fail(Error::memory);
        if(i.dst.bits<32&&!defined[i.dst.reg])fail(Error::partial_input);
        defined[i.dst.reg]=true;
    }
    Operation binary(unsigned group){switch(group){case 0:return Operation::add;case 1:return Operation::or_;case 4:return Operation::and_;case 5:return Operation::sub;case 6:return Operation::xor_;case 7:return Operation::cmp;default:fail(Error::opcode);}}
    Instruction next(){
        start=pos;rex=0;has_rex=operand16=address32=false;unsigned op=byte();
        while(op==0x66||op==0x67||(op>=0x40&&op<=0x4f)){
            if(op==0x66){operand16=true;rex=0;has_rex=false;}else if(op==0x67){address32=true;rex=0;has_rex=false;}else{rex=op&15;has_rex=true;}
            if(pos-start>=15)fail(Error::instruction_length);
            op=byte();
        }
        Instruction i;i.offset=static_cast<std::uint32_t>(start);const auto bits=width();
        auto modreg=[&](unsigned m,unsigned w){return reg(((m>>3)&7)+((rex&4)?8:0),w);};
        if(op==0x90){if(rex&1)fail(Error::opcode);i.op=Operation::nop;}
        else if((op<=0x3d)&&(op&7)<=5){
            i.op=binary(op>>3);const auto form=op&7,w=(form&1)?bits:8;
            if(form<4){const auto m=byte();const auto r=modreg(m,w),v=rm(m,w);if(form&2){i.dst=r;i.src=v;}else{i.dst=v;i.src=r;}}
            else{i.dst=reg(0,w);i.src=imm(immediate(w==8?1:w==16?2:4,w==64));}
        }
        else if(op==0x80||op==0x81||op==0x83){const auto m=byte();i.op=binary((m>>3)&7);const auto w=op==0x80?8:bits;i.dst=rm(m,w);i.src=imm(immediate(op==0x81?(w==16?2:4):1,op==0x83||w==64));}
        else if(op>=0x88&&op<=0x8b){const auto m=byte(),w=(op&1)?bits:8;const auto r=modreg(m,w),v=rm(m,w);i.op=Operation::mov;if(op&2){i.dst=r;i.src=v;}else{i.dst=v;i.src=r;}}
        else if(op>=0xb0&&op<=0xbf){const auto w=op<0xb8?8:bits;i.op=Operation::mov;i.dst=reg((op&7)+((rex&1)?8:0),w);i.src=imm(immediate(w/8));}
        else if(op==0xc6||op==0xc7){const auto m=byte(),w=op==0xc6?8:bits;if(((m>>3)&7)!=0||(rex&4))fail(Error::opcode);i.op=Operation::mov;i.dst=rm(m,w);i.src=imm(immediate(w==8?1:w==16?2:4,w==64));}
        else if(op==0x8d){const auto m=byte();i.op=Operation::lea;i.dst=modreg(m,bits);i.src=rm(m,bits,true);}
        else if(op==0x63){if(bits==16)fail(Error::opcode);const auto m=byte();i.op=Operation::movsx;i.dst=modreg(m,bits);i.src=rm(m,32);}
        else if(op==0x69||op==0x6b){const auto m=byte();i.op=Operation::mul;i.dst=modreg(m,bits);i.src=rm(m,bits);i.extra=imm(immediate(op==0x6b?1:bits==16?2:4,true));}
        else if(op==0x84||op==0x85){const auto m=byte(),w=op==0x84?8:bits;i.op=Operation::test;i.dst=rm(m,w);i.src=modreg(m,w);}
        else if(op==0xa8||op==0xa9){const auto w=op==0xa8?8:bits;i.op=Operation::test;i.dst=reg(0,w);i.src=imm(immediate(w==8?1:w==16?2:4,w==64));}
        else if(op==0xf6||op==0xf7){const auto m=byte(),group=(m>>3)&7,w=op==0xf6?8:bits;i.dst=rm(m,w);if(group==0){i.op=Operation::test;i.src=imm(immediate(w==8?1:w==16?2:4,w==64));}else if(group==2)i.op=Operation::not_;else if(group==3)i.op=Operation::neg;else fail(Error::opcode);}
        else if(op==0xfe||op==0xff){const auto m=byte(),group=(m>>3)&7;i.dst=rm(m,op==0xfe?8:bits);if(group==0)i.op=Operation::inc;else if(group==1)i.op=Operation::dec;else fail(Error::opcode);}
        else if(op==0xc0||op==0xc1||(op>=0xd0&&op<=0xd3)){
            const auto m=byte(),group=(m>>3)&7,w=(op&1)?bits:8;i.dst=rm(m,w);
            switch(group){case 0:i.op=Operation::rol;break;case 1:i.op=Operation::ror;break;case 4:case 6:i.op=Operation::shl;break;case 5:i.op=Operation::shr;break;case 7:i.op=Operation::sar;break;default:fail(Error::opcode);}
            i.src=op<0xd0?imm(byte()):op<0xd2?imm(1):reg(1,8);
        }
        else if(op==0x0f){
            const auto second=byte();
            if(second==0x1f){const auto m=byte();if(((m>>3)&7)!=0)fail(Error::opcode);rm(m,bits,false,true);i.op=Operation::nop;}
            else if(second>=0xc8&&second<=0xcf){if(bits==16)fail(Error::opcode);i.op=Operation::bswap;i.dst=reg((second&7)+((rex&1)?8:0),bits);}
            else if(second==0xaf){const auto m=byte();i.op=Operation::mul;i.dst=modreg(m,bits);i.src=rm(m,bits);}
            else if(second==0xb6||second==0xb7||second==0xbe||second==0xbf){const auto m=byte();i.op=second<0xbe?Operation::mov:Operation::movsx;i.dst=modreg(m,bits);i.src=rm(m,(second&1)?16:8);}
            else fail(Error::opcode);
        }
        else fail(Error::opcode);
        if(pos-start>15)fail(Error::instruction_length);
        validate(i);return i;
    }
};
bool span(std::uint64_t address,std::size_t size){return address>=0x10000&&address<0x800000000000ull&&size<=0x800000000000ull-address;}
Status parse(const std::uint8_t* code,std::size_t size,std::uint64_t address,bool prefix,Program& result){
    result=Program{};
    if(!code||size<14||size>4096)return {Error::bounds,0};
    if(!span(address,size))return {Error::address,0};
    if(code[0]!=0x48||code[1]!=0x8d||code[2]!=0x05||code[7]!=0x48||code[8]!=0x8b||code[9]!=0xca)return {Error::prefix,0};
    Program p;p.remote_address=address;
    std::int32_t delta;std::memcpy(&delta,code+3,4);p.initial_rax=address+7+static_cast<std::uint64_t>(static_cast<std::int64_t>(delta));
    Parser parser(code,size);
    try{
        while(parser.pos<size){
            if(code[parser.pos]==0xc3){
                const auto at=parser.pos;
                if(at<13||code[at-3]!=0x48||code[at-2]!=0x8b||code[at-1]!=0xc1||p.instructions.empty()||p.instructions.back().offset!=at-3)return {Error::tail,at};
                if(!prefix&&at+1!=size)return {Error::tail,at+1};
                p.byte_length=at+1;p.ready=true;result=std::move(p);return {};
            }
            p.instructions.push_back(parser.next());
        }
    }catch(const Failure& f){return {f.error,f.offset};}
    return {Error::tail,parser.pos};
}
}
Status parse_exact(const std::uint8_t* p,std::size_t n,std::uint64_t address,Program& result){return parse(p,n,address,false,result);}
Status parse_prefix(const std::uint8_t* p,std::size_t n,std::uint64_t address,Program& result){return parse(p,n,address,true,result);}
std::uint64_t evaluate(const Program& p,std::uint64_t input){
    if(!p.ready)throw std::logic_error("pointer-transform-not-ready");
    std::array<std::uint64_t,16> regs{};regs[0]=p.initial_rax;regs[1]=input;
    const auto value=[&](const Operand& o)->std::uint64_t{
        switch(o.kind){case Kind::reg:return (regs[o.reg]>>o.shift)&mask(o.bits);case Kind::immediate:return o.immediate;
        case Kind::address:return ((o.base==16?0:regs[o.base])+(o.index==16?0:regs[o.index])*o.scale+o.immediate)&mask(o.address_bits);
        default:return 0;}
    };
    for(const auto& i:p.instructions){
        if(i.op==Operation::nop||i.op==Operation::cmp||i.op==Operation::test)continue;
        const auto bits=i.dst.bits;const auto m=mask(bits);const auto x=value(i.dst),y=value(i.src);std::uint64_t v=0;
        switch(i.op){
        case Operation::mov:case Operation::lea:v=y;break;
        case Operation::movsx:v=sext(y,i.src.bits);break;
        case Operation::add:v=x+y;break;case Operation::sub:v=x-y;break;
        case Operation::xor_:v=x^y;break;case Operation::or_:v=x|y;break;case Operation::and_:v=x&y;break;
        case Operation::mul:v=i.extra.kind==Kind::none?x*y:y*value(i.extra);break;
        case Operation::not_:v=~x;break;case Operation::neg:v=0-x;break;case Operation::inc:v=x+1;break;case Operation::dec:v=x-1;break;
        case Operation::bswap:for(unsigned j=0;j<bits;j+=8)v|=((x>>j)&255)<<(bits-8-j);break;
        case Operation::shl:{const auto n=unsigned(y&(bits==64?63:31));v=n>=bits?0:x<<n;break;}
        case Operation::shr:{const auto n=unsigned(y&(bits==64?63:31));v=n>=bits?0:x>>n;break;}
        case Operation::sar:{const auto n=unsigned(y&(bits==64?63:31));const auto sign=x>>(bits-1);v=n>=bits?(sign?m:0):n?(x>>n)|(sign?(m^(m>>n)):0):x;break;}
        case Operation::rol:{const auto n=unsigned(y&(bits==64?63:31))%bits;v=n?(x<<n)|(x>>(bits-n)):x;break;}
        case Operation::ror:{const auto n=unsigned(y&(bits==64?63:31))%bits;v=n?(x>>n)|(x<<(bits-n)):x;break;}
        default:throw std::logic_error("invalid-pointer-transform-ir");
        }
        v&=m;if(bits>=32)regs[i.dst.reg]=v;else regs[i.dst.reg]=(regs[i.dst.reg]&~(m<<i.dst.shift))|(v<<i.dst.shift);
    }
    return regs[0];
}
std::uint64_t callback(void* p,std::uint64_t input){return evaluate(*static_cast<const Program*>(p),input);}
const char* error_name(Error e)noexcept{
    static constexpr const char* names[]={"ok","input-resource-or-format-bound","remote-user-span","abi-prefix-not-established","return-contract-not-established","truncated-instruction","unsupported-static-operation","body-memory-access","unsupported-register","undefined-register-live-in","partial-undefined-register","instruction-length","current-build-mismatch","read-failed","caller-or-stub-changed","gate-not-zero","binding-changed"};
    const auto i=static_cast<unsigned>(e);return i<sizeof(names)/sizeof(*names)?names[i]:"unknown-error";
}
}
