"""EB2-only differential of the complete original native function and C++.

All copied-code patches affect a test-private allocation, not the original
sample or capture. memset and three Windows API boundaries are explicit models.
No original process, registry entry, network endpoint or VM service is touched.
"""
from __future__ import annotations
import argparse
import ctypes as C
import datetime
import hashlib
import json
from pathlib import Path
import re
import socket
import struct
import subprocess

STATE_RVA, STATE_SIZE, GUARD = 0x296840, 0x9148, 64
SNAPSHOT_SIZE = STATE_SIZE + GUARD * 2


def pattern(length: int, kind: int, seed: int) -> bytes:
    if kind == 1:
        return bytes([seed & 0xFF]) * length
    x = seed or 0x6D2B79F5
    result = bytearray()
    for _ in range(length):
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        result.append(x & 0xFF)
    return bytes(result)


def main() -> None:
    if socket.gethostname().upper() != "PC-20260922EB2":
        raise SystemExit("Run only in identity-verified EB2, never on the host")
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "probe", "image", "output", "objdump"):
        p.add_argument("--" + name, type=Path, required=True)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=False)
    contract = json.loads((a.source / "contract.json").read_text(encoding="utf-8"))
    cases = json.loads((a.source / "model_cases.json").read_text(encoding="utf-8"))
    captured = a.image.read_bytes()
    assert len(captured) == contract["image_size"]
    assert hashlib.sha256(captured).hexdigest() == contract["image_sha256"]
    assert captured[0x1E18C:0x1E2E4].hex() == contract["original_bytes_hex"]
    assert captured[0x1E18C:0x1E2E4] == (a.source / "original_0001e18c.bin").read_bytes()

    command = [str(a.probe), "--models", str(a.source / "model_cases.txt"),
               str(a.output / "cpp-events.jsonl"), str(a.output / "cpp-snapshots.bin")]
    probe = subprocess.run(command, capture_output=True, text=True, timeout=45)
    (a.output / "cpp-probe-stdout.txt").write_text(probe.stdout, encoding="utf-8")
    (a.output / "cpp-probe-stderr.txt").write_text(probe.stderr, encoding="utf-8")
    if probe.returncode:
        raise RuntimeError(f"C++ model probe exit {probe.returncode}: {probe.stderr}")
    cpp_events = [json.loads(x) for x in (a.output / "cpp-events.jsonl").read_text().splitlines()]
    cpp_snapshots = (a.output / "cpp-snapshots.bin").read_bytes()
    assert len(cpp_events) == len(cases)
    assert len(cpp_snapshots) == len(cases) * 6 * SNAPSHOT_SIZE

    # Static inspection of the actual EB2-built source. This is not an atomic
    # concurrency stress test; it confirms that the recovered operation remains
    # a 32-bit memory XCHG at the original field offset, rather than a store.
    assembly = subprocess.run([str(a.objdump), "-d", "-C", str(a.probe)],
                              check=True, capture_output=True, text=True, timeout=30).stdout
    match = re.search(r"(?m)^[0-9a-f]+ <neptune::position_sharing::initialize\([^\n]+>:\n", assembly)
    assert match is not None, "Compiled initializer symbol not found"
    following = assembly[match.end():]
    next_symbol = re.search(r"(?m)^[0-9a-f]+ <[^\n]+>:\n", following)
    initializer_assembly = assembly[match.start():match.end()] + following[:next_symbol.start() if next_symbol else len(following)]
    atomic_lines = [x for x in initializer_assembly.splitlines() if "xchg" in x and "0x901c(" in x]
    assert len(atomic_lines) == 1, f"Expected one update-field XCHG: {atomic_lines}"
    (a.output / "compiled-initialize.asm").write_text(initializer_assembly, encoding="utf-8")

    kernel = C.WinDLL("kernel32", use_last_error=True)
    kernel.VirtualAlloc.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.c_ulong]
    kernel.VirtualAlloc.restype = C.c_void_p
    kernel.VirtualProtect.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.POINTER(C.c_ulong)]
    kernel.VirtualFree.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong]
    kernel.FlushInstructionCache.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t]
    size = (len(captured) + 0xFFF) & ~0xFFF
    base = kernel.VirtualAlloc(None, size, 0x3000, 4)
    if not base:
        raise C.WinError(C.get_last_error())
    callbacks, patches, errors = [], [], []
    active: dict = {}

    def snapshot() -> None:
        active["snapshots"].append(C.string_at(base + STATE_RVA - GUARD, SNAPSHOT_SIZE))

    def record(event: dict) -> None:
        active["events"].append(event)
        snapshot()

    @C.WINFUNCTYPE(C.c_void_p, C.c_void_p, C.c_int32, C.c_size_t)
    def memset_model(destination, value, length):
        offset = destination - (base + STATE_RVA)
        record({"name": "memset", "offset": offset, "value": value, "size": length})
        if (offset, length, value) not in ((0, STATE_SIZE, 0), (0x7970, 0x800, 0)):
            errors.append(f"Unexpected memset {offset:x}/{length:x}/{value}")
            return destination
        C.memset(destination, value, length)
        return destination

    @C.WINFUNCTYPE(C.c_void_p, C.c_void_p, C.c_int32, C.c_int32, C.c_void_p)
    def event_model(attributes, manual, initial, name):
        record({"name": "CreateEventW", "attributes": attributes or 0,
                "manual_reset": manual, "initial_state": initial, "event_name": name or 0})
        return active["case"]["event"]

    @C.WINFUNCTYPE(C.c_int32, C.c_void_p)
    def critical_section_model(destination):
        offset = destination - (base + STATE_RVA)
        record({"name": "RtlInitializeCriticalSection", "offset": offset})
        if offset != 0x110:
            errors.append(f"Unexpected critical-section offset {offset:x}")
        else:
            C.memmove(destination, pattern(40, 0, active["case"]["cs_seed"]), 40)
        return C.c_int32(active["case"]["status"]).value

    @C.WINFUNCTYPE(None, C.c_void_p)
    def srw_model(destination):
        offset = destination - (base + STATE_RVA)
        record({"name": "RtlInitializeSRWLock", "offset": offset})
        if offset != 0x9040:
            errors.append(f"Unexpected SRW offset {offset:x}")
        else:
            C.memset(destination, 0, 8)

    def patch(rva: int, value: bytes, purpose: str) -> None:
        before = C.string_at(base + rva, len(value))
        C.memmove(base + rva, value, len(value))
        patches.append({"rva": hex(rva), "original_hex": before.hex(), "replacement_hex": value.hex(),
                        "purpose": purpose, "scope": "private test allocation only; files unchanged"})

    expected_events = [
        {"name": "memset", "offset": 0, "value": 0, "size": STATE_SIZE},
        {"name": "CreateEventW", "attributes": 0, "manual_reset": 0, "initial_state": 0, "event_name": 0},
        {"name": "memset", "offset": 0x7970, "value": 0, "size": 0x800},
        {"name": "RtlInitializeCriticalSection", "offset": 0x110},
        {"name": "RtlInitializeSRWLock", "offset": 0x9040},
    ]
    results = []
    mismatch_count = 0
    native_bytes = bytearray()
    native_metadata = []
    try:
        C.memmove(base, captured, len(captured))
        for slot, callback, name in ((0x10B2A0, event_model, "CreateEventW boundary model"),
                                     (0x10B290, critical_section_model, "RtlInitializeCriticalSection boundary model"),
                                     (0x10B328, srw_model, "RtlInitializeSRWLock, this consumer only")):
            callbacks.append(callback)
            patch(slot, struct.pack("<Q", C.cast(callback, C.c_void_p).value), name)
        callbacks.append(memset_model)
        patch(0x109620, b"\x48\xB8" + struct.pack("<Q", C.cast(memset_model, C.c_void_p).value) + b"\xFF\xE0",
              "Explicit memset model; original 344-byte initializer untouched")
        for rva in (0x1E000, 0x109000):
            old = C.c_ulong()
            if not kernel.VirtualProtect(base + rva, 0x1000, 0x20, C.byref(old)):
                raise C.WinError(C.get_last_error())
        if not kernel.FlushInstructionCache(C.c_void_p(-1), base, size):
            raise C.WinError(C.get_last_error())
        assert C.string_at(base + 0x1E18C, 344).hex() == contract["original_bytes_hex"]
        (a.output / "native-test-glue.json").write_text(json.dumps({
            "original_function_unchanged": True, "entry_rva": "0x1E18C", "return_kind": "native tail-call returns to test caller",
            "next_function_1E2E4_executed": False, "patches": patches,
        }, indent=2) + "\n", encoding="utf-8")
        native = C.WINFUNCTYPE(None)(base + 0x1E18C)
        for case, cpp in zip(cases, cpp_events, strict=True):
            assert case["id"] == cpp["id"]
            initial = pattern(SNAPSHOT_SIZE, case["kind"], case["seed"])
            C.memmove(base + STATE_RVA - GUARD, initial, len(initial))
            active.clear()
            active.update(case=case, events=[], snapshots=[])
            native()
            snapshot()
            assert not errors, errors
            assert len(active["snapshots"]) == cpp["snapshots"] == 6
            assert active["events"] == cpp["events"] == expected_events
            native_metadata.append({"id": case["id"], "snapshot_offset": len(native_bytes),
                                    "snapshot_size": SNAPSHOT_SIZE, "snapshots": 6, "events": active["events"]})
            native_bytes.extend(b"".join(active["snapshots"]))
            different_snapshots = []
            for index, observed in enumerate(active["snapshots"]):
                begin = cpp["snapshot_offset"] + index * SNAPSHOT_SIZE
                rebuilt = cpp_snapshots[begin:begin + SNAPSHOT_SIZE]
                if observed != rebuilt:
                    mismatch_count += 1
                    different_snapshots.append({"index": index, "first_differences": [
                        {"offset_from_state": j - GUARD, "native": x, "cpp": y}
                        for j, (x, y) in enumerate(zip(observed, rebuilt)) if x != y][:16]})
                assert observed[:GUARD] == initial[:GUARD]
                assert observed[-GUARD:] == initial[-GUARD:]
            expected_state = bytearray(STATE_SIZE)
            for write in contract["static_writes"]:
                off, width = write["offset"], write["size"]
                expected_state[off:off + width] = write["value"].to_bytes(width, "little")
            struct.pack_into("<Q", expected_state, 0x138, case["event"])
            expected_state[0x110:0x138] = pattern(40, 0, case["cs_seed"])
            expected_final = initial[:GUARD] + expected_state + initial[-GUARD:]
            assert active["snapshots"][-1] == expected_final, f"Raw contract mismatch in {case['id']}"
            results.append({"id": case["id"], "snapshot_comparisons": 6, "event_comparisons": 5,
                            "guards_unchanged": True, "raw_contract_matches": True,
                            "event_failure_null": case["event"] == 0,
                            "ntstatus_sign_bit_set": bool(case["status"] & 0x80000000),
                            "differences": different_snapshots})
    finally:
        kernel.VirtualFree(base, 0, 0x8000)
    (a.output / "native-snapshots.bin").write_bytes(native_bytes)
    (a.output / "native-events.jsonl").write_text("\n".join(json.dumps(x) for x in native_metadata) + "\n", encoding="utf-8")
    smoke_command = [str(a.probe), "--windows-smoke", str(a.output / "windows-smoke.json")]
    smoke_process = subprocess.run(smoke_command, capture_output=True, text=True, timeout=30)
    (a.output / "windows-smoke-stdout.txt").write_text(smoke_process.stdout, encoding="utf-8")
    (a.output / "windows-smoke-stderr.txt").write_text(smoke_process.stderr, encoding="utf-8")
    smoke = json.loads((a.output / "windows-smoke.json").read_text()) if (a.output / "windows-smoke.json").exists() else {}
    report = {
        "status": "PASS" if mismatch_count == 0 and smoke_process.returncode == 0 and smoke.get("status") == "PASS" else "FAIL",
        "utc": datetime.datetime.now(datetime.timezone.utc).isoformat(), "guest": socket.gethostname(),
        "scope": "Entire native initialization function, with modeled memset and OS boundaries; separate real Windows adapter smoke",
        "function_rva": "0x1E18C", "function_size": 344, "original_instruction_count": 56,
        "state_size": STATE_SIZE, "guard_bytes_each_side": GUARD, "matrix_cases": len(cases),
        "state_snapshot_comparisons": len(cases) * 6, "api_event_comparisons": len(cases) * 5,
        "raw_contract_final_checks": len(cases), "mismatch_count": mismatch_count,
        "null_event_cases": sum(x["event"] == 0 for x in cases),
        "negative_ntstatus_cases": sum(bool(x["status"] & 0x80000000) for x in cases),
        "compiled_atomic_exchange": atomic_lines, "native_callback_errors": errors,
        "native_function_bytes_untouched": True, "windows_smoke_exit_code": smoke_process.returncode,
        "windows_smoke_checks": len(smoke.get("checks", [])),
        "commands": [command, smoke_command], "cases": results,
        "limits": ["Boundary models are not failure injection into Windows itself",
                   "No whole-application, network, position-thread, protected-caller, real-game or DMA acceptance",
                   "No concurrent atomic stress test; original and rebuilt machine instructions retain XCHG",
                   "No conclusion about adjacent native function 0x1E2E4 or the caller's protected continuation"],
    }
    (a.output / "verification.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("status", "matrix_cases", "state_snapshot_comparisons", "api_event_comparisons", "mismatch_count", "windows_smoke_checks")}))
    if report["status"] != "PASS":
        raise SystemExit(1)


if __name__ == "__main__":
    main()

