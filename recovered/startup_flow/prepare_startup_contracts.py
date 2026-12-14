"""Static extraction and test-input preparation only; never runs/emulates target code.

Creates original byte slices, factored source contracts and deterministic probe
inputs. Native-vs-source execution belongs in the assigned VM. Existing outputs
are not overwritten. This script does not claim behavioral verification.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import random
from pathlib import Path

from capstone import Cs, CS_ARCH_X86, CS_MODE_64

BASE = 0x140000000
IMAGE_SHA256 = "0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824"
RANGES = {
    "clamp_language": (0xD6A5, 0xD6D4),
    "clamp_menu": (0xD752, 0xD781),
    "clamp_arithmetic": (0xD6B4, 0xD6CC),
    "radar_before_store": (0xE376, 0xE3B7),
    "radar_terminate": (0xE3FE, 0xE413),
    "mute_record_producer": (0xD971, 0xD9D6),
    "old_version_record_producer": (0xFF0E, 0xFF53),
    "token_match_full": (0xB2968, 0xB2990),
    "token_match_arithmetic": (0xB2976, 0xB298A),
    "process_snapshot_match_full": (0xB51C4, 0xB5286),
    "boot_token_full": (0xB2734, 0xB276F),
    "unix_seconds_full": (0xB2854, 0xB28A5),
}


def make_inputs() -> list[str]:
    rng = random.Random(0x1111D_CB30)
    lines: list[str] = []
    edge16 = [0, 1, 2, 3, 12, 13, 19, 20, 21, 255, 256, 32766,
              32767, 32768, 32769, 32770, 65533, 65534, 65535]
    for index in edge16:
        for count in edge16:
            lines.append(f"clamp {index:04x} {count:04x}")
    for _ in range(1024):
        lines.append(f"clamp {rng.getrandbits(16):04x} {rng.getrandbits(16):04x}")

    old_inputs = [bytes(range(23)), b"\0" * 23, b"\xff" * 23,
                  b"\x01" + b"ABCDEFGHIJKLMNOP" + b"123456"]
    out_inputs = [b"\xa5" * 38, bytes(range(38)), b"\0" * 38, b"\xff" * 38]
    for old in old_inputs:
        for out in out_inputs:
            lines.append(f"radar {old.hex()} {out.hex()}")
    for _ in range(64):
        lines.append(f"radar {rng.randbytes(23).hex()} {rng.randbytes(38).hex()}")

    lines.extend([
        "record 12345678 9abcdef0 1122334455667788",
        "record 0 0 0",
        "record ffffffff ffffffff ffffffffffffffff",
    ])
    for _ in range(256):
        lines.append(f"record {rng.getrandbits(32):08x} {rng.getrandbits(32):08x} "
                     f"{rng.getrandbits(64):016x}")

    edge64 = [0, 1, 2, 0x7FFFFFFFFFFFFFFE, 0x7FFFFFFFFFFFFFFF,
              0x8000000000000000, 0x8000000000000001, 0xFFFFFFFFFFFFFFFE,
              0xFFFFFFFFFFFFFFFF]
    for recorded in edge64:
        for current in edge64:
            lines.append(f"token {recorded:016x} {current:016x}")
        for delta in [0, 1, 2, -1, -2, 0x8000000000000000]:
            current = (recorded + delta) & 0xFFFFFFFFFFFFFFFF
            lines.append(f"token {recorded:016x} {current:016x}")
    for _ in range(512):
        lines.append(f"token {rng.getrandbits(64):016x} {rng.getrandbits(64):016x}")

    # These are input hash values, not a host-side reference implementation.
    # Single-codeunit matching values and a manually evaluated surrogate pair
    # provide positive cases; longer names exercise the native overflow loop.
    names = [([], [0, 1]), ([0x41], [0, 0x41, 0x61]),
             ([0x41, 0, 0x42], [0, 0x41, 0x61]),
             ([0x80], [0, 0x80, 0xFFFFFF80]),
             ([0x4E2D], [0, 0x4E2D, 1]),
             ([0xFFFF], [0, 0xFFFF, 0xFFFFFFFF]),
             ([0xD800, 0xDC00], [0, 0x006F6400, 0xD800]),
             ([0xFFFF] * 260, [0, 1, 0xFFFFFFFF]),
             ([0x41] * 260, [0, 0x41, 0xFFFFFFFF])]
    for units, hashes in names:
        text = b"".join(unit.to_bytes(2, "little") for unit in units).hex() or "-"
        for expected_hash in hashes:
            for actual_pid in [0x12345678, 0x12345679]:
                lines.append(f"entry 12345678 {expected_hash:08x} {actual_pid:08x} {text}")
    for _ in range(128):
        unit = rng.randrange(1, 65536)
        expected_pid = rng.getrandbits(32)
        lines.append(f"entry {expected_pid:08x} {unit:08x} {expected_pid:08x} "
                     f"{unit.to_bytes(2, 'little').hex()}")
    for _ in range(128):
        units = [rng.randrange(1, 65536) for _ in range(rng.randrange(2, 261))]
        text = b"".join(unit.to_bytes(2, "little") for unit in units).hex()
        expected_pid = rng.getrandbits(32)
        lines.append(f"entry {expected_pid:08x} {rng.getrandbits(32):08x} "
                     f"{expected_pid:08x} {text}")

    # Known layout values are assembled without invoking recovered code.
    for pid in [0, 1, 0xFFFFFFFF]:
        for name_hash in [0, 0x41, 0x61]:
            for recorded in [0, 0xFFFFFFFFFFFFFFFF, 0x8000000000000000]:
                record = (pid.to_bytes(4, "little") + name_hash.to_bytes(4, "little")
                          + recorded.to_bytes(8, "little")).hex()
                for delta in [0, 1, 2, -1, -2, 0x8000000000000000]:
                    current = (recorded + delta) & 0xFFFFFFFFFFFFFFFF
                    lines.append(f"match {record} {current:016x} {pid:08x} 4100")
    return lines


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()
    data = (args.case / "exports/mapped_image-01.bin").read_bytes()
    if hashlib.sha256(data).hexdigest() != IMAGE_SHA256:
        raise ValueError("capture-01 mapped image SHA256 mismatch")

    decoder = Cs(CS_ARCH_X86, CS_MODE_64)
    chunks = []
    outputs: dict[str, bytes] = {}
    asm_lines = ["; Selected original ranges. Static bytes, not executable test glue."]
    for name, (start, end) in RANGES.items():
        blob = data[start:end]
        instructions = list(decoder.disasm(blob, BASE + start))
        if sum(instruction.size for instruction in instructions) != len(blob):
            raise ValueError(f"incomplete decode: {name}")
        path = f"native_bytes/{name}.bin"
        outputs[path] = blob
        chunks.append({"id": name, "startRVA": hex(start), "endRVA_exclusive": hex(end),
                       "bytes": len(blob), "original_bytes_hex": blob.hex(), "path": path})
        asm_lines.append(f"; {name} RVA [{start:#x}, {end:#x})")
        for ins in instructions:
            asm_lines.append(f"{ins.address-BASE:08X}  {ins.address:016X}  "
                             f"{ins.bytes.hex():28s} {ins.mnemonic:8s} {ins.op_str}")

    contracts = {
        "image_base": hex(BASE), "image_sha256": IMAGE_SHA256,
        "image_path_relative_to_case": "exports/mapped_image-01.bin",
        "phase": "static reconstruction and input preparation; behavioral verification not performed here",
        "range_convention": "all end RVAs exclusive; original-byte files contain no added RET or patches",
        "original_ranges": chunks,
        "functions": [
            {"source": "clamp_index_bits_inferred", "original": ["clamp_language", "clamp_menu"],
             "return": "exact low 16 bits stored from R8W; no original standalone return",
             "native_block_input": "at D6B4: R8D=signextend16(index), EDX=zeroextend16(count), DI=1, SI=0",
             "native_block_output": "stop before D6CC; read R8W; no RET is present",
             "edge_cases": "count-1 wraps16; negative ORIGINAL index forces0; count0/nonnegative index returnsFFFF"},
            {"source": "migrate_radar_v1_to_v2_before_store_inferred", "original": ["radar_before_store"],
             "return": "void; modifies output array in place",
             "native_block_input": "old23 at RSP+60; RCX=BASE+2A73E1; RDI=BASE+2A7400; R14=0; output38 at BASE+2A73E0",
             "native_block_output": "stop before E3B7; read38 bytes at BASE+2A73E0",
             "callees": ["RVA108F80 original copy routine, sizes16 and6"],
             "writes": "0..16,32..37", "preserves": "17..31",
             "side_effect_boundary": "this state is written at E3C5; old registry value deleted only after successful write"},
            {"source": "terminate_radar_v2_strings_inferred", "original": ["radar_terminate"],
             "return": "void; only writes zero at31,37", "native_block_input": "R14=0; output38 at BASE+2A73E0",
             "native_block_output": "stop before E413; read38 bytes at BASE+2A73E0",
             "side_effect_boundary": "runs after registry side effects, including new-format read or defaults"},
            {"source": "encode_process_record_inferred", "original": ["mute_record_producer", "old_version_record_producer"],
             "return": "16 bytes; uint32LE pid + uint32LE hash + uint64LE token",
             "external_inputs": "GetCurrentProcessId; ANSI basename signed-byte hash131; helperB2734 token",
             "hash_dependency": "reuse ../native_primitives/hash131_signed_bytes_inferred (RVA CA80); no duplicate hash implementation",
             "native_block_output": "producer FF0E..FF53 leaves record16 at RSP+60; stop before registry writer",
             "native_test_boundary": "a test may model PID, strlen/hash and token return values; disclose those injected inputs, not live OS validation"},
            {"source": "process_token_matches_inferred", "original": ["token_match_full", "token_match_arithmetic"],
             "return": "bool equivalent to AL; native upper RAX bits unspecified",
             "native_block_input": "at B2976: RAX=current_token, RBX=recorded_token",
             "native_block_output": "stop before B298A; AL in{0,1}",
             "edge_cases": "modular deltas0,+1,-1 and8000000000000000 are true; extreme true is preserved, not fixed"},
            {"source": "process_entry_matches_inferred", "original": ["process_snapshot_match_full"],
             "return": "bool equivalent to the match BL/AL for one enumerated entry",
             "external_boundary": "snapshot creation/enumeration/CloseHandle remain outside source predicate",
             "native_test_boundary": "single process-entry model only, using original B51C4 body; no proof of actual process enumeration",
             "input_contract": "uint16 NUL-terminated name; pointer may be unreadable only on early PID-mismatch or hash0 paths",
             "hash": "unsigned UTF16 codeunits, h*131+unit mod2^32; empty name rejects when expected_hash!=0"},
            {"source": "process_record_matches_entry_inferred", "original_callsite_RVAs": ["D951..D969", "D8A8..D8C4"],
             "return": "bool; token_match AND entry_match, short-circuit in that order",
             "scope": "factored composition for one observed process; not an original author function or complete snapshot flow"},
        ],
        "unresolved_startup_edges": ["CCE7->14C14B6", "DA17->149BB8D", "E57B->14D2882",
                                     "F1C8->149B04F", "F5F1->150F86B"],
        "verification_status": "not executed here; inputs and hand-stated examples are not test results",
    }
    inputs = make_inputs()
    known = [
        ["clamp 0000 0000", "clamp ffff"],
        ["clamp ffff 0000", "clamp 0000"],
        ["clamp 0005 0003", "clamp 0002"],
        ["clamp 7fff 8000", "clamp 7fff"],
        ["clamp 0000 8001", "clamp 8000"],
        ["clamp 8000 8001", "clamp 0000"],
        ["clamp 0001 ffff", "clamp fffe"],
        ["record 12345678 9abcdef0 1122334455667788", "record 78563412f0debc9a8877665544332211"],
        ["token 0 0", "token 1"], ["token 0 1", "token 1"],
        ["token 0 ffffffffffffffff", "token 1"], ["token 0 2", "token 0"],
        ["token 0 fffffffffffffffe", "token 0"],
        ["token 0 8000000000000000", "token 1"],
        ["token 1 8000000000000001", "token 1"],
        ["token 0 7fffffffffffffff", "token 0"],
        ["entry 1 0 1 -", "entry 1"], ["entry 1 0 2 -", "entry 0"],
        ["entry 1 41 1 4100", "entry 1"],
        ["entry 1 41 1 410000004200", "entry 1"],
        ["entry 1 41 1 6100", "entry 0"], ["entry 1 1 1 -", "entry 0"],
        ["entry 1 4e2d 1 2d4e", "entry 1"],
        ["entry 1 ffffff80 1 8000", "entry 0"],
        ["entry 1 80 1 8000", "entry 1"],
        ["entry 1 6f6400 1 00d800dc", "entry 1"],
    ]
    counts = {command: sum(line.startswith(command + " ") for line in inputs)
              for command in ["clamp", "radar", "record", "token", "entry", "match"]}
    outputs["contract.json"] = (json.dumps(contracts, indent=2) + "\n").encode()
    outputs["helper_native.asm"] = ("\n".join(asm_lines) + "\n").encode()
    outputs["probe_inputs.txt"] = ("\n".join(inputs) + "\n").encode()
    outputs["known_vectors.json"] = (json.dumps({"status": "manually stated vectors, not executed results",
                                               "vectors": known}, indent=2) + "\n").encode()
    outputs["input_matrix.json"] = (json.dumps({"counts": counts, "total": len(inputs),
                                               "seed": "0x1111D_CB30",
                                               "native_execution": "none on host",
                                               "verification": "pending assigned-VM comparison"}, indent=2) + "\n").encode()
    for name in outputs:
        if (args.output / name).exists():
            raise FileExistsError(f"refusing overwrite: {args.output / name}")
    for name, blob in outputs.items():
        path = args.output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as handle:
            handle.write(blob)
    print(json.dumps({"original_ranges": len(RANGES), "test_input_counts": counts,
                      "test_inputs": len(inputs), "target_execution": "none"}))


if __name__ == "__main__":
    main()
