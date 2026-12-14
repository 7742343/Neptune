"""Prepare static fragments/contracts; never executes or emulates target code.

Run with the already captured mapped image. Output paths must be new. Expectations
are calculated from reconstructed formulas, not observed original-code results.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

import capstone
from capstone.x86_const import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

IMAGE_SHA256 = "0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824"
IMAGE_SIZE = 0x24EC000
IMAGE_BASE = 0x140000000
FUNCTIONS = (
    ("mix_valid32_inferred", 0x1000, 195),
    ("hash131_signed_bytes_inferred", 0xCA80, 33),
    ("gf256_multiply_inferred", 0xACEF8, 83),
)
MASK32 = (1 << 32) - 1


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def rotl32(value: int, shift: int) -> int:
    shift &= 31
    return ((value << shift) | (value >> ((32 - shift) & 31))) & MASK32


def mix32(value: int, seed: int, initial: bytes) -> bytes:
    out = bytearray(initial)
    if value == 0:
        out[0] = 0
        return bytes(out)
    lo, hi = value & MASK32, value >> 32
    sl, sh = seed & MASK32, seed >> 32
    state = (rotl32(hi, 5) + (sh ^ lo)) & MASK32
    for index in range(4):
        state = ((rotl32(state, 7) ^ state) + (((sh << index) & MASK32) ^ lo)) & MASK32
        state = ((rotl32(state, 13) ^ state) + (rotl32(sh, index + 1) ^ hi)) & MASK32
    out[0] = 1
    out[4:8] = (state ^ sl).to_bytes(4, "little")
    return bytes(out)


def hash131(data: bytes) -> int:
    result = 0
    for byte in data:
        result = (result * 131 + (byte if byte < 128 else byte - 256)) & MASK32
    return result


def gf256(a: int, b: int) -> int:
    product = 0
    for _ in range(8):
        if b & 1:
            product ^= a
        high = a & 128
        a = (a << 1) & 255
        if high:
            a ^= 0x1B
        b >>= 1
    return product


def make_cases() -> dict:
    cases = []
    mix_inputs = (
        (0, 0, "a5a5a5a5a5a5a5a5"),
        (0, 0xFFFFFFFFFFFFFFFF, "0011223344556677"),
        (1, 0, "a5a5a5a5a5a5a5a5"),
        (1, 0xFFFFFFFFFFFFFFFF, "0011223344556677"),
        (0x100000000, 0, "a5a5a5a5a5a5a5a5"),
        (0xFFFFFFFF, 0, "0011223344556677"),
        (0xFFFFFFFFFFFFFFFF, 0, "a5a5a5a5a5a5a5a5"),
        (0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, "0011223344556677"),
        (0x8000000000000000, 0x8000000000000000, "a5a5a5a5a5a5a5a5"),
        (0x0123456789ABCDEF, 0xFEDCBA9876543210, "0011223344556677"),
        (0xDEADBEEF76543210, 0xA55AA55A, "a5a5a5a5a5a5a5a5"),
        (0xDEADBEEF76543210, 0xA55AA55A00000000, "0011223344556677"),
    )
    for number, (value, seed, initial_hex) in enumerate(mix_inputs):
        out = mix32(value, seed, bytes.fromhex(initial_hex))
        cases.append({
            "id": f"mix32-{number:02d}", "function": "mix_valid32_inferred",
            "register_inputs": {"RCX": f"0x{value:016x}", "RDX": "out_pointer", "R8": f"0x{seed:016x}"},
            "initial_out_hex": initial_hex, "expected_out_hex": out.hex(),
            "expected_return": "out_pointer",
            "probe_input": f"mix32 {value:016x} {seed:016x} {initial_hex}",
            "probe_expected": f"mix32 {out.hex()} 1",
        })
    hash_inputs = (
        b"", b"\0", b"\x7f", b"\x80", b"\xff", b"Neptune1111D",
        b"a\0b\xffc", bytes(range(256)), b"\xff" * 257, b"a" * 1024,
    )
    for number, data in enumerate(hash_inputs):
        result = hash131(data)
        cases.append({
            "id": f"hash131-{number:02d}", "function": "hash131_signed_bytes_inferred",
            "register_inputs": {"RCX": "input_pointer" if data else "0x0", "RDX": f"0x{len(data):x}"},
            "input_hex": data.hex(), "expected_eax": f"0x{result:08x}",
            "probe_input": f"hash131 {data.hex() or '-'}",
            "probe_expected": f"hash131 {result:08x}",
        })
    gf_inputs = [(0, 0), (0, 255), (255, 0), (1, 255), (255, 1),
                 (255, 255), (0x57, 0x13), (0x80, 2), (0x80, 0x80),
                 (0x53, 0xCA), (0xAE, 0x09)]
    gf_inputs += [(1 << a, 1 << b) for a in range(8) for b in range(8)]
    gf_inputs = list(dict.fromkeys(gf_inputs))
    for number, (a, b) in enumerate(gf_inputs):
        result = gf256(a, b)
        cases.append({
            "id": f"gf256-{number:02d}", "function": "gf256_multiply_inferred",
            "register_inputs": {"CL": f"0x{a:02x}", "DL": f"0x{b:02x}"},
            "expected_al": f"0x{result:02x}",
            "probe_input": f"gf256 {a:02x} {b:02x}",
            "probe_expected": f"gf256 {result:02x}",
        })
    return {
        "schema": "neptune-primitives-cases-v1",
        "expectations_kind": "calculated_from_reconstructed_formulas_not_observed_machine_results",
        "original_machine_execution": "not_performed_by_this_script",
        "cpp_build_execution": "not_performed_by_this_script",
        "case_count": len(cases), "cases": cases,
        "recommended_extension": {
            "function": "gf256_multiply_inferred", "mode": "all_65536_uint8_pairs",
            "required_environment": "identity-verified EB3 or EB2; parent handles execution",
        },
    }


def inspect_fragment(code: bytes, rva: int) -> tuple[str, dict]:
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    decoder.detail = True
    start, end = IMAGE_BASE + rva, IMAGE_BASE + rva + len(code)
    instructions = list(decoder.disasm(code, start))
    if sum(item.size for item in instructions) != len(code):
        raise ValueError(f"incomplete linear decode at RVA {rva:#x}")
    boundaries = {item.address for item in instructions}
    branches = []
    memory = []
    cursor = start
    for item in instructions:
        if item.address != cursor:
            raise ValueError("non-contiguous decode")
        cursor += item.size
        if item.group(capstone.CS_GRP_CALL):
            raise ValueError(f"CALL not allowed: {item.address:#x}")
        if item.group(capstone.CS_GRP_INT) or item.mnemonic in {"syscall", "sysenter"}:
            raise ValueError(f"system transfer not allowed: {item.address:#x}")
        if item.group(capstone.CS_GRP_JUMP):
            if len(item.operands) != 1 or item.operands[0].type != X86_OP_IMM:
                raise ValueError(f"indirect jump at {item.address:#x}")
            target = item.operands[0].imm
            if target not in boundaries or not start <= target < end:
                raise ValueError(f"external or misaligned branch at {item.address:#x}")
            branches.append({"source_va": hex(item.address), "target_va": hex(target)})
        for operand in item.operands:
            if operand.type != X86_OP_MEM:
                continue
            if operand.mem.base == X86_REG_RIP:
                raise ValueError(f"RIP-relative dependency at {item.address:#x}")
            if item.mnemonic == "lea":  # address arithmetic, not a memory read
                continue
            if operand.mem.base == 0:
                raise ValueError(f"absolute memory dependency at {item.address:#x}")
            memory.append({
                "instruction_va": hex(item.address), "instruction": f"{item.mnemonic} {item.op_str}",
                "size": operand.size, "base": item.reg_name(operand.mem.base),
                "index": item.reg_name(operand.mem.index) if operand.mem.index else None,
                "scale": operand.mem.scale, "displacement": operand.mem.disp,
            })
    if not any(item.group(capstone.CS_GRP_RET) for item in instructions):
        raise ValueError("missing RET")
    assembly = "\n".join(
        f"{item.address:016X}  {item.bytes.hex():24s}  {item.mnemonic} {item.op_str}".rstrip()
        for item in instructions
    ) + "\n"
    return assembly, {
        "linear_decode_bytes": len(code), "instruction_count": len(instructions),
        "all_bytes_decoded": True, "external_calls": 0, "indirect_jumps": 0,
        "rip_relative_memory_operands": 0, "absolute_memory_operands": 0,
        "all_direct_branches_inside_fragment_on_instruction_boundaries": True,
        "direct_branches": branches, "explicit_memory_operands": memory,
        "limitation": "Static byte/control-flow inspection; no runtime observation or execution proof.",
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()
    data = args.image.read_bytes()
    if len(data) != IMAGE_SIZE or sha256(data) != IMAGE_SHA256:
        raise ValueError("mapped-image identity differs from capture-01")
    outputs: dict[str, bytes] = {}
    functions = []
    contracts = {
        "mix_valid32_inferred": {
            "inputs": {"RCX": "uint64 value", "RDX": "writable out[8]", "R8": "uint64 seed"},
            "return": "RAX == original RDX",
            "external_reads": [],
            "external_writes": {"value==0": ["out[0]=0"], "value!=0": ["out[0]=1", "out[4:8]=little-endian result"]},
            "preserved_output": {"value==0": "out[1:8]", "value!=0": "out[1:4]"},
            "stack_written_ranges_relative_entry_rsp": [[-8, 0], [8, 40]],
            "saved_restored_nonvolatile": ["RBX", "RSI", "RDI"],
            "semantic_compare": ["RAX pointer identity", "all 8 output bytes", "no other external memory changes"],
        },
        "hash131_signed_bytes_inferred": {
            "inputs": {"RCX": "read-only byte buffer, may be null iff length==0", "RDX": "uint64 length"},
            "return": "EAX hash, RAX high32 zero",
            "external_reads": ["exactly length bytes at input_pointer"], "external_writes": [],
            "stack_written_ranges_relative_entry_rsp": [], "saved_restored_nonvolatile": [],
            "semantic_compare": ["EAX uint32 value", "input unchanged", "no external memory changes"],
            "important": "movsx byte: bytes 80..ff contribute -128..-1, no 0x7fffffff final mask",
        },
        "gf256_multiply_inferred": {
            "inputs": {"CL": "uint8 a; RCX high bits irrelevant", "DL": "uint8 b; RDX high bits irrelevant"},
            "return": "AL product; original fragment also zero-extends RAX, C++ uint8 ABI comparison uses AL",
            "external_reads": [], "external_writes": [],
            "stack_written_ranges_relative_entry_rsp": [[8, 16]], "saved_restored_nonvolatile": ["RBX"],
            "semantic_compare": ["AL uint8 value", "no external memory changes"],
        },
    }
    for name, rva, size in FUNCTIONS:
        fragment = data[rva:rva + size]
        assembly, checks = inspect_fragment(fragment, rva)
        binary_path, assembly_path = f"native_bytes/{name}.bin", f"native_bytes/{name}.asm"
        outputs[binary_path] = fragment
        outputs[assembly_path] = assembly.encode("utf-8")
        functions.append({
            "name": name, "name_provenance": "inferred_not_original_author_name",
            "rva": hex(rva), "va": hex(IMAGE_BASE + rva), "length": size,
            "sha256": sha256(fragment), "bytes_file": binary_path,
            "assembly_file": assembly_path, "static_checks": checks, "abi": contracts[name],
        })
    source_dir = Path(__file__).resolve().parent
    source_identity = {name: sha256((source_dir / name).read_bytes()) for name in (
        "primitives.hpp", "primitives.cpp", "probe.cpp", "CMakeLists.txt", "prepare_contracts.py")}
    contract = {
        "schema": "neptune-primitives-contract-v1", "scope": "three isolated native primitives, not complete application source",
        "image": {"sha256": IMAGE_SHA256, "size": IMAGE_SIZE, "base": hex(IMAGE_BASE), "file_offset_rule": "RVA equals mapped-image file offset"},
        "decoder": {"name": "capstone", "version": capstone.__version__, "architecture": "x86-64"},
        "source_sha256": source_identity,
        "execution_state": "static_only; source not built here; fragments not executed or emulated here",
        "common_abi": {
            "platform": "Windows x64", "entry_rsp_mod_16": 8,
            "entry_stack": "[RSP] contains valid return address; [RSP+8,RSP+40) caller home space read/write; [RSP-8,RSP) writable for mix push",
            "exit_rsp": "entry RSP + 8 after RET",
            "preserved": "RBX,RBP,RDI,RSI,RSP,R12..R15 and XMM6..XMM15 follow Windows x64 nonvolatile contract",
            "do_not_compare_to_cpp": "volatile registers, RFLAGS, unused return-register high bits or caller home-space contents",
            "pointer_preconditions": "valid, nonwrapping pointer ranges; out/input separate from code and live call stack; invalid-pointer/fault behavior not reconstructed",
        },
        "functions": functions,
    }
    cases = make_cases()
    outputs["contract.json"] = (json.dumps(contract, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    outputs["differential_cases.json"] = (json.dumps(cases, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    collisions = [str(args.output / name) for name in outputs if (args.output / name).exists()]
    if collisions:
        raise FileExistsError("refusing to overwrite existing artifacts: " + ", ".join(collisions))
    for name, contents in outputs.items():
        destination = args.output / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        with destination.open("xb") as stream:
            stream.write(contents)
    print(json.dumps({"artifacts_created": len(outputs), "functions": len(functions),
                      "cases": cases["case_count"], "status": "static_contracts_prepared_not_runtime_validated"}))


if __name__ == "__main__":
    main()
