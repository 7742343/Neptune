"""Static evidence extraction only; does not execute the supplied image."""
import argparse
import hashlib
import json
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--image", type=Path, required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
blob = args.image.read_bytes()
digest = hashlib.sha256(blob).hexdigest()
assert digest == "0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824"
start, end, state = 0x1E18C, 0x1E2E4, 0x296840
original = blob[start:end]
instructions = list(Cs(CS_ARCH_X86, CS_MODE_64).disasm(original, 0x140000000 + start))
assert len(instructions) == 56 and sum(x.size for x in instructions) == end - start
assert instructions[-1].address == 0x14001E2DD and instructions[-1].mnemonic == "jmp"
writes = [
    (0x296909, 1, 0), (0x296858, 8, 0xFFFFFFFFFFFFFFFF), (0x296910, 8, 0),
    (0x29F85C, 4, 30), (0x29F860, 4, 0x01010101), (0x29F864, 2, 0x0101),
    (0x29F87A, 2, 0xEF7B), (0x29F87C, 4, 0), (0x29F866, 4, 0x00500100),
    (0x29F86A, 1, 1), (0x29F86C, 4, 0x00640050), (0x29F870, 4, 0x05DCF700),
    (0x29F874, 1, 1), (0x29F876, 4, 0x000A000C), (0x29F910, 4, 0),
    (0x297674, 4, 0), (0x297678, 4, 0xFFFFFFFF), (0x29767C, 4, 0), (0x297680, 4, 0),
    (0x29F770, 8, 0), (0x29980C, 4, 0), (0x299810, 4, 0xFFFFFFFF),
    (0x299814, 4, 0), (0x299818, 4, 0), (0x2998FC, 4, 0),
    (0x299900, 4, 0xFFFFFFFF), (0x299904, 4, 0), (0x299908, 4, 0),
    (0x29F956, 2, 0), (0x296944, 4, 0), (0x296948, 4, 0),
]
contract = {
    "scope": "Complete native initialization function only; not complete application",
    "image_sha256": digest, "image_size": len(blob), "preferred_base": "0x140000000",
    "function_rva": hex(start), "function_end_exclusive": hex(end),
    "original_bytes_hex": original.hex(), "instruction_count": len(instructions),
    "state_rva": hex(state), "state_size": "0x9148", "outside_wsa_flag_rva": "0x29F988",
    "zero_ranges": [["0x296840", "0x29F988"], ["0x29E1B0", "0x29E9B0"]],
    "static_writes": [{"rva": hex(rva), "offset": rva - state, "size": size,
                       "value": value} for rva, size, value in writes],
    "atomic_exchange": {"instruction_rva": "0x1E1CE", "target_rva": "0x29F85C", "value": 30},
    "api_boundaries": [
        {"site_rva": "0x1E1A1", "target_rva": "0x109620", "api": "memset"},
        {"site_rva": "0x1E251", "slot_rva": "0x10B2A0", "api": "CreateEventW",
         "arguments": [0, 0, 0, 0], "return_store_rva": "0x296978", "failure_checked": False},
        {"site_rva": "0x1E2B3", "target_rva": "0x109620", "api": "memset"},
        {"site_rva": "0x1E2CB", "slot_rva": "0x10B290", "api": "RtlInitializeCriticalSection",
         "argument_rva": "0x296950", "return_ignored": True},
        {"site_rva": "0x1E2DD", "slot_rva": "0x10B328", "api": "RtlInitializeSRWLock",
         "argument_rva": "0x29F880", "tail_call": True,
         "captured_address_aliases": ["RtlInitializeConditionVariable", "RtlInitializeSRWLock", "RtlRunOnceInitialize"],
         "consumer_evidence": ["0x1CB50", "0x1DDC4"], "interpretation_scope": "this consumer only"},
    ],
    "source_evidence": [
        "exports/decompiled-best-v3/functions/0001e18c_FUN_14001e18c.pseudo.c",
        "exports/decompiled-best-v3/functions/0001cb50_FUN_14001cb50.pseudo.c",
        "exports/decompiled-best-v3/functions/0001ddc4_FUN_14001ddc4.pseudo.c",
        "exports/decompiled-best-v3/functions/0009f0b0_FUN_14009f0b0.pseudo.c",
        "exports/decompiled-best-v3/functions/0009f940_FUN_14009f940.pseudo.c",
        "exports/wrapper-resolution-live-170.json", "exports/module-exports-01.json",
    ],
    "limits": ["No thread entry, network path, protected caller continuation or whole-application recovery",
               "A separate defaults-menu routine uses distance 500; startup here uses 1500",
               "0x1E2E4 is a separate function, not this routine's fall-through continuation"],
}
cases = []
for i, event in enumerate((0, 0x1234, 0x7FFFABCD1234, 0xFFFFFFFFFFFFFFFF)):
    for j, status in enumerate((0, 0xC0000017, 0x7FFFFFFF, 0xFFFFFFFF)):
        cases.append({"id": f"event{i}_status{j}", "kind": 0,
                      "seed": (0x1928A7B1 + len(cases) * 0x1020304) & 0xFFFFFFFF,
                      "event": event, "status": status, "cs_seed": 0xA1020304 + len(cases)})
for fill, event, status in ((0xA7, 0, 0), (0xFF, 0x1234, 0),
                            (0xCC, 0, 0xC0000017), (0x01, 0x7FFFABCD1234, 0xFFFFFFFF)):
    cases.append({"id": f"filled_{fill:02x}", "kind": 1, "seed": fill,
                  "event": event, "status": status, "cs_seed": 0xE1923081 + len(cases)})
args.output.mkdir(parents=True, exist_ok=True)
for filename in ("contract.json", "original_0001e18c.bin", "original_0001e18c.asm", "model_cases.json", "model_cases.txt"):
    if (args.output / filename).exists():
        raise SystemExit(f"Refusing to overwrite existing evidence: {filename}")
(args.output / "contract.json").write_text(json.dumps(contract, indent=2) + "\n", encoding="utf-8")
(args.output / "original_0001e18c.bin").write_bytes(original)
(args.output / "original_0001e18c.asm").write_text("\n".join(
    f"{i.address - 0x140000000:08X} {i.bytes.hex():24s} {i.mnemonic} {i.op_str}"
    for i in instructions) + "\n", encoding="utf-8")
(args.output / "model_cases.json").write_text(json.dumps(cases, indent=2) + "\n", encoding="utf-8")
(args.output / "model_cases.txt").write_text("\n".join(
    f"{x['id']} {x['kind']:x} {x['seed']:x} {x['event']:x} {x['status']:x} {x['cs_seed']:x}"
    for x in cases) + "\n", encoding="utf-8")
print(json.dumps({"native_bytes": len(original), "instructions": len(instructions), "cases": len(cases)}))
