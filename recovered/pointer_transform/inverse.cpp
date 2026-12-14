#include "inverse.hpp"
namespace neptune::pointer_transform {
namespace {
enum class KindOf {xor_,add,rotate,multiply,negate,swap};
struct Step {KindOf kind;unsigned bits,shift;std::uint64_t value;};
std::uint64_t mask(unsigned bits){return bits==64?~std::uint64_t(0):(std::uint64_t(1)<<bits)-1;}
bool same(const Operand& a,const Operand& b){return a.kind==Kind::reg&&b.kind==Kind::reg&&a.reg==b.reg&&a.bits==b.bits&&a.shift==b.shift;}
void append(std::vector<Step>& out,Step step){
    for(;;){
        if(((step.kind==KindOf::xor_||step.kind==KindOf::add||step.kind==KindOf::rotate)&&!step.value)
            ||(step.kind==KindOf::multiply&&step.value==1))return;
        if(out.empty()||out.back().kind!=step.kind||out.back().bits!=step.bits||out.back().shift!=step.shift){out.push_back(step);return;}
        const auto old=out.back().value;out.pop_back();
        switch(step.kind){
        case KindOf::xor_:step.value^=old;break;
        case KindOf::add:step.value=(step.value+old)&mask(step.bits);break;
        case KindOf::rotate:step.value=(step.value+old)%step.bits;break;
        case KindOf::multiply:step.value=(step.value*old)&mask(step.bits);break;
        case KindOf::negate:case KindOf::swap:return;
        }
    }
}
bool operations(const Program& program,std::vector<Step>& out){
    if(!program.ready||program.instructions.empty())return false;
    std::array<std::uint64_t,16> constants{};std::array<bool,16> known{};
    constants[0]=program.initial_rax;known[0]=true;
    const auto constant=[&](const Operand& operand,std::uint64_t& value){
        if(operand.kind==Kind::immediate){value=operand.immediate;return true;}
        if(operand.kind==Kind::reg&&known[operand.reg]){value=(constants[operand.reg]>>operand.shift)&mask(operand.bits);return true;}
        return false;
    };
    // parse_exact already established the final MOV RAX,RCX; it is not part
    // of the accumulator transformation, matching reference rows[:-1].
    for(std::size_t index=0;index+1<program.instructions.size();++index){
        const auto& ins=program.instructions[index];const auto& dst=ins.dst;
        if(ins.op==Operation::nop||ins.op==Operation::cmp||ins.op==Operation::test)continue;
        if(dst.kind!=Kind::reg)return false;
        const auto bound=mask(dst.bits);std::uint64_t value=0;
        if(dst.reg!=1){
            if(ins.op==Operation::mov&&(ins.src.kind==Kind::immediate||ins.src.bits==dst.bits)){
                if(!constant(ins.src,value))return false;
                value&=bound;
            }else if((ins.op==Operation::xor_||ins.op==Operation::sub)&&same(dst,ins.src))value=0;
            else return false;
            if(dst.bits>=32){constants[dst.reg]=value;known[dst.reg]=true;}
            else if(known[dst.reg])constants[dst.reg]=(constants[dst.reg]&~(bound<<dst.shift))|(value<<dst.shift);
            else return false;
            continue;
        }
        if(dst.bits!=8&&dst.bits!=16&&dst.bits!=64)return false;
        Step step{KindOf::add,dst.bits,dst.shift,0};
        switch(ins.op){
        case Operation::xor_:case Operation::add:case Operation::sub:case Operation::rol:case Operation::ror:
            if(!constant(ins.src,value))return false;
            if(ins.op==Operation::xor_){step.kind=KindOf::xor_;step.value=value&bound;}
            else if(ins.op==Operation::add||ins.op==Operation::sub)step.value=(ins.op==Operation::add?value:0-value)&bound;
            else {step.kind=KindOf::rotate;const auto count=(value&(dst.bits==64?63u:31u))%dst.bits;step.value=(ins.op==Operation::rol?count:dst.bits-count)%dst.bits;}
            break;
        case Operation::inc:step.value=1;break;
        case Operation::dec:step.value=bound;break;
        case Operation::not_:step.kind=KindOf::xor_;step.value=bound;break;
        case Operation::neg:step.kind=KindOf::negate;break;
        case Operation::bswap:if(dst.bits!=64)return false;step.kind=KindOf::swap;break;
        case Operation::mul:
            if(ins.extra.kind!=Kind::none&&!same(dst,ins.src))return false;
            if(!constant(ins.extra.kind==Kind::none?ins.src:ins.extra,value))return false;
            step.kind=KindOf::multiply;step.value=value&bound;if(!(step.value&1))return false;break;
        default:return false;
        }
        append(out,step);
    }
    return true;
}
bool cancels(const std::vector<Step>& first,const std::vector<Step>& second){
    std::vector<Step> reduced;for(auto step:first)append(reduced,step);for(auto step:second)append(reduced,step);return reduced.empty();
}
}
bool prove_inverse(const Program& decoder,const Program& encoder){
    std::vector<Step> a,b;return operations(decoder,a)&&operations(encoder,b)&&cancels(a,b)&&cancels(b,a);
}
}
