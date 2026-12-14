"""Static-only extraction of audited native islands in startup RVA 0xCB30.

Does not load/execute/emulate the EXE, and does not assume protected handoffs.
Existing evidence is read; new artifacts are created only under --output.
"""
from __future__ import annotations
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path

import capstone
from capstone.x86_const import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

BASE = 0x140000000
IMAGE_SHA256 = "0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824"
# Reviewed boundaries: each post-gap island starts at three self MOV byte ops.
# The marker is evidence of a code boundary, NOT proof of protector return.
ISLANDS = (
    ("entry_before_gap", 0xCB30, 0xCCEC),
    ("native_after_gap_1", 0xCDBB, 0xDA1C),
    ("native_after_gap_2", 0xDC89, 0xE580),
    ("native_after_gap_3", 0xE831, 0xF1CD),
    ("native_after_gap_4", 0xF49B, 0xF5F6),
    ("epilogue_and_side_exits", 0xFE42, 0x10008),
)
PROTECTED = {0xCCE7: 0x14C14B6, 0xDA17: 0x149BB8D,
             0xE57B: 0x14D2882, 0xF1C8: 0x149B04F, 0xF5F1: 0x150F86B}
HELPERS = {
    0xB46F0: "alloc_checked_inferred", 0xB4DD4: "free_if_nonnull_inferred",
    0x108F80: "copy_bytes_inferred", 0x109BE0: "copy_c_string_inferred",
    0x109B40: "append_c_string_inferred", 0x109D30: "strlen_inferred",
    0xF9A20: "find_last_byte_inferred", 0xB21AC: "path_exists_inferred",
    0xB2468: "delete_Neptune_registry_value_inferred",
    0xB2580: "read_Neptune_binary_registry_value_inferred",
    0xB2654: "write_Neptune_binary_registry_value_inferred",
    0xB2734: "boot_time_estimate_inferred", 0xB2968: "boot_time_matches_inferred",
    0xB51C4: "process_id_namehash_match_inferred", 0xCA80: "hash131_signed_bytes_inferred",
    0xB41C8: "initialize_async_log_inferred", 0xE8010: "load_bind_memory_backend_libraries_inferred",
    0x1590: "load_bind_embree4_inferred", 0xB19DC: "file_digest_matches_inferred",
    0x108E4: "download_file_inferred",
}


def ascii_string(data: bytes, rva: int) -> str | None:
    if not 0x10B000 <= rva < 0x280000:
        return None
    end = data.find(b"\0", rva, min(rva + 200, len(data)))
    if end < 0 or end - rva < 2:
        return None
    raw = data[rva:end]
    if all(0x20 <= x < 0x7F or x in (9, 10, 13) for x in raw):
        return raw.decode("ascii")
    return None


def as_tsv(rows: list[dict], fields: list[str]) -> bytes:
    buffer = io.StringIO(newline="")
    writer = csv.DictWriter(buffer, fields, delimiter="\t", lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return buffer.getvalue().encode("utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()
    data = (args.case / "exports/mapped_image-01.bin").read_bytes()
    if hashlib.sha256(data).hexdigest() != IMAGE_SHA256:
        raise ValueError("capture-01 mapped image SHA256 mismatch")
    apis = {}
    emulated_slots = set()
    for name in ("symbols.tsv", "wrapper_symbols.tsv"):
        for row in csv.DictReader((args.case / "exports/api_pointers" / name).open(), delimiter="\t"):
            apis[int(row["rva"], 16)] = row["module"] + "!" + row["name"]
    # Parent task's already-recorded EB3 wrapper resolution; no runtime work
    # is done by this extractor. Require all recorded variants to agree.
    wrapper_evidence = args.case / "exports/wrapper-resolution-startup-8.json"
    if wrapper_evidence.exists():
        for row in json.loads(wrapper_evidence.read_text(encoding="utf-8"))["results"]:
            variants = row["samples"]
            names = {sample["candidate_api_names"][0] for sample in variants
                     if len(sample["candidate_api_names"]) == 1}
            if len(names) != 1 or len(variants) < 2 or any(
                len(sample["candidate_api_names"]) != 1 or sample["fault"] is not None
                for sample in variants
            ):
                raise ValueError(f"unconfirmed wrapper evidence at {row['slotRVA']}")
            slot = int(row["slotRVA"], 16)
            name = next(iter(names))
            if slot in apis and apis[slot] != name:
                raise ValueError(f"conflicting API name at {slot:#x}")
            apis[slot] = name
            emulated_slots.add(slot)
    # Manually audited straight-line load -> call RAX pairs. The original load
    # bytes and call bytes are checked, not inferred from a previous runtime.
    register_api_sites = {0xE518: (0xE50A, 0x5EAB28, bytes.fromhex("488b0517c65d00")),
                          0xF1A1: (0xF190, 0x5EB268, bytes.fromhex("488b05d1c05d00"))}
    for site, (load_site, slot, load_bytes) in register_api_sites.items():
        if data[load_site:load_site + len(load_bytes)] != load_bytes or data[site:site + 2] != b"\xff\xd0":
            raise ValueError(f"register API load/call changed at {site:#x}")
        if slot not in apis:
            raise ValueError(f"API name absent for register-fed slot {slot:#x}")
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    decoder.detail = True
    decoded = {}
    for name, start, end in ISLANDS:
        instructions = list(decoder.disasm(data[start:end], BASE + start))
        if sum(i.size for i in instructions) != end - start:
            raise ValueError(f"incomplete decode for island {name}")
        decoded[name] = instructions
    boundaries = {i.address - BASE for ins in decoded.values() for i in ins}
    calls, branches, refs, island_rows = [], [], [], []
    lines = ["; Audited native islands of startup RVA 0xCB30. Static capture only.",
             "; No protected edge has been replaced by a fallthrough.",
             "; All names ending _inferred are analysis names, not original symbols."]
    for name, start, end in ISLANDS:
        lines.append(f"; ISLAND {name}: RVA [{start:#x}, {end:#x})")
        first_line = len(lines) + 1
        for ins in decoded[name]:
            rva = ins.address - BASE
            comments = []
            if ins.group(capstone.CS_GRP_CALL):
                operand = ins.operands[0]
                target_rva = None
                if operand.type == X86_OP_IMM:
                    target_rva = operand.imm - BASE
                    target = HELPERS.get(target_rva, f"FUN_{operand.imm:x}")
                    kind = "direct_native"
                elif operand.type == X86_OP_MEM and operand.mem.base == X86_REG_RIP:
                    target_rva = rva + ins.size + operand.mem.disp
                    target = apis.get(target_rva, "UNRESOLVED_SLOT")
                    kind = ("emulated_wrapper_named_slot" if target_rva in emulated_slots else
                            "captured_named_slot" if target != "UNRESOLVED_SLOT" else "unresolved_slot")
                elif rva in register_api_sites:
                    target_rva = register_api_sites[rva][1]
                    target = apis[target_rva]
                    kind = "static_register_from_named_slot"
                else:
                    target, kind = "UNRESOLVED_INDIRECT", "indirect_register_or_object"
                comments.append(f"{target} ({kind})")
                calls.append({"siteRVA": hex(rva), "siteVA": hex(ins.address),
                              "island": name, "kind": kind, "target": target,
                              "target_or_slot_RVA": hex(target_rva) if target_rva is not None else "",
                              "assembly_line": len(lines) + 1})
            if ins.group(capstone.CS_GRP_JUMP):
                operand = ins.operands[0]
                target_rva = operand.imm - BASE if operand.type == X86_OP_IMM else None
                target_kind = "indirect_unresolved"
                if target_rva is not None:
                    if rva in PROTECTED:
                        if target_rva != PROTECTED[rva]:
                            raise ValueError("protected edge changed")
                        target_kind = "protected_gap_not_resolved"
                    elif target_rva in boundaries:
                        target_kind = "native_instruction_boundary"
                    else:
                        raise ValueError(f"unreviewed branch target {rva:#x}->{target_rva:#x}")
                branches.append({"siteRVA": hex(rva), "mnemonic": ins.mnemonic,
                                 "targetRVA": hex(target_rva) if target_rva is not None else "",
                                 "kind": target_kind, "assembly_line": len(lines) + 1})
                if target_kind != "native_instruction_boundary":
                    comments.append(target_kind)
            for operand in ins.operands:
                if operand.type == X86_OP_MEM and operand.mem.base == X86_REG_RIP:
                    target_rva = rva + ins.size + operand.mem.disp
                    text = ascii_string(data, target_rva) if ins.mnemonic == "lea" else None
                    comments.append(f"RVA {target_rva:#x}" + (f" {text!r}" if text else ""))
                    refs.append({"siteRVA": hex(rva), "targetRVA": hex(target_rva),
                                 "mnemonic": ins.mnemonic, "ascii": text or "",
                                 "assembly_line": len(lines) + 1})
            suffix = " ; " + " | ".join(comments) if comments else ""
            lines.append(f"{rva:08X}  {ins.address:016X}  {ins.bytes.hex():28s}  {ins.mnemonic:10s} {ins.op_str}{suffix}")
        island_rows.append({"name": name, "startRVA": hex(start), "endRVA": hex(end),
                            "bytes": end - start, "instructions": len(decoded[name]),
                            "assembly_start_line": first_line, "assembly_end_line": len(lines),
                            "reachability": "entry_from_unwind" if start == 0xCB30 else
                            "native_island_static_code_only_protected_handoff_not_proved"})
    gaps = [{"startRVA": hex(ISLANDS[i][2]), "endRVA": hex(ISLANDS[i+1][1]),
             "bytes": ISLANDS[i+1][1] - ISLANDS[i][2],
             "interpretation": "opaque bytes; not decoded as native code; handoff effects unresolved"}
            for i in range(5)]
    summary = {"image_sha256": IMAGE_SHA256, "image_base": hex(BASE),
               "unwind_range": ["0xcb30", "0x10008"], "islands": island_rows, "opaque_ranges": gaps,
               "native_bytes": sum(row["bytes"] for row in island_rows),
               "native_instructions": sum(row["instructions"] for row in island_rows),
               "call_sites": len(calls), "branches": len(branches),
               "protected_edges": len(PROTECTED),
               "important": "Not a proof that all islands execute or that each protector returns to the next island.",
               "runtime_work_this_script": "none"}
    outputs = {
        "startup_native.asm": ("\n".join(lines) + "\n").encode(),
        "startup_calls.tsv": as_tsv(calls, ["siteRVA", "siteVA", "island", "kind", "target", "target_or_slot_RVA", "assembly_line"]),
        "startup_branches.tsv": as_tsv(branches, ["siteRVA", "mnemonic", "targetRVA", "kind", "assembly_line"]),
        "startup_data_refs.tsv": as_tsv(refs, ["siteRVA", "targetRVA", "mnemonic", "ascii", "assembly_line"]),
        "startup_native_index.json": (json.dumps(summary, indent=2) + "\n").encode(),
    }
    for name in outputs:
        if (args.output / name).exists():
            raise FileExistsError(f"refusing overwrite: {args.output / name}")
    args.output.mkdir(parents=True, exist_ok=True)
    for name, blob in outputs.items():
        with (args.output / name).open("xb") as handle:
            handle.write(blob)
    print(json.dumps({k: summary[k] for k in ("native_bytes", "native_instructions", "call_sites", "branches", "protected_edges")}))


if __name__ == "__main__":
    main()
