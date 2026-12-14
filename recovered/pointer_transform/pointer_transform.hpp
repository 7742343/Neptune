#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace neptune::pointer_transform {
// A source-level replacement for the dynamic arithmetic decoder. Input bytes
// are parsed as data into IR; no executable allocation or machine-code call.
// The observed local-reference format is bounded and memory-access-free.
enum class Operation : std::uint8_t { nop,mov,movsx,lea,add,sub,xor_,or_,and_,mul,not_,neg,inc,dec,bswap,shl,shr,sar,rol,ror,cmp,test };
enum class Kind : std::uint8_t { none,reg,immediate,address };
struct Operand {
    Kind kind=Kind::none;std::uint8_t reg=0,bits=64,shift=0;
    std::uint64_t immediate=0;
    std::uint8_t base=16,index=16,scale=1,address_bits=64;
};
struct Instruction {Operation op=Operation::nop;Operand dst{},src{},extra{};std::uint32_t offset=0;};
enum class Error : std::uint32_t { ok,bounds,address,prefix,tail,truncated,opcode,memory,register_,undefined_input,partial_input,instruction_length,identity,read,site,gate,binding };
struct Status {Error error=Error::ok;std::size_t offset=0;explicit operator bool()const noexcept{return error==Error::ok;}};
struct Program {
    std::uint64_t initial_rax=0,remote_address=0;
    std::size_t byte_length=0;
    std::vector<Instruction> instructions;
    bool ready=false;
};
Status parse_exact(const std::uint8_t*,std::size_t,std::uint64_t remote_address,Program&);
Status parse_prefix(const std::uint8_t*,std::size_t,std::uint64_t remote_address,Program&);
std::uint64_t evaluate(const Program&,std::uint64_t input);
std::uint64_t callback(void* program,std::uint64_t input);

// read must return true only for a full read from the same current process
// instance; its existing PID/birth-time/provider scope guard remains required.
struct Reader {void* user;bool(*read)(void*,std::uint64_t,void*,std::size_t);};
struct ImageSection {std::uint32_t rva,size,characteristics;};
struct ImageIdentity {
    std::uint64_t base;std::uint32_t size,timestamp;std::array<std::uint8_t,32> headers_sha256;
    std::vector<ImageSection> sections{};
};
struct Binding {Program program;std::uint64_t image_base=0,slot=0,gate=0,target=0;std::vector<std::uint8_t> captured_bytes;};
// This profile belongs to the supplied matching-version local reference. The
// identity must come from the actual currently selected target, not a constant.
Status locate_current(const Reader&,const ImageIdentity&,Binding&);
Status revalidate(const Reader&,const Binding&);
const char* error_name(Error) noexcept;
}
