"""EB3-only original-instruction differential; never launch the original EXE.

The copied capture is private to this test process. Original business blocks
execute natively; explicit entry/exit glue and external-input models are logged.
No existing process, registry value, service, VM state or network is touched.
"""
from __future__ import annotations

import argparse
import ctypes as C
import datetime
import hashlib
import json
from pathlib import Path
import socket
import struct
import subprocess
import time


def main() -> None:
    if socket.gethostname().upper() != "PC-20260922EB3":
        raise SystemExit("Run only in identity-verified EB3, never on the host")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    contract = json.loads((args.source / "contract.json").read_text(encoding="utf-8"))
    captured = args.image.read_bytes()
    assert hashlib.sha256(captured).hexdigest() == contract["image_sha256"]
    for item in contract["original_ranges"]:
        start, end = int(item["startRVA"], 16), int(item["endRVA_exclusive"], 16)
        original = captured[start:end]
        assert original.hex() == item["original_bytes_hex"]
        assert original == (args.source / item["path"]).read_bytes()

    k = C.WinDLL("kernel32", use_last_error=True)
    k.VirtualAlloc.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.c_ulong]
    k.VirtualAlloc.restype = C.c_void_p
    k.VirtualProtect.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.POINTER(C.c_ulong)]
    k.VirtualFree.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong]
    k.FlushInstructionCache.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t]
    alloc_size, stub_rva = 0x2500000, 0x24F0000
    base = k.VirtualAlloc(None, alloc_size, 0x3000, 4)
    if not base:
        raise C.WinError(C.get_last_error())
    C.memmove(base, captured, len(captured))
    patches: list[dict] = []
    callback_counts: dict[str, int] = {}
    callback_errors: list[str] = []
    state = {"pid": 0, "hash": 0, "token": 0, "observed_pid": 0, "name": b"\0\0"}
    callbacks: list[object] = []

    def write(rva: int, blob: bytes, purpose: str) -> None:
        before = C.string_at(base + rva, len(blob))
        C.memmove(base + rva, blob, len(blob))
        patches.append({"rva": hex(rva), "original_hex": before.hex(),
                        "replacement_hex": blob.hex(), "purpose": purpose,
                        "scope": "private test allocation only; source/capture files unchanged"})

    def rel(opcode: int, site: int, destination: int) -> bytes:
        return bytes([opcode]) + struct.pack("<i", destination - (site + 5))

    def count(name: str) -> None:
        callback_counts[name] = callback_counts.get(name, 0) + 1

    def callback_at(rva: int, callback: object, purpose: str) -> None:
        callbacks.append(callback)
        address = C.cast(callback, C.c_void_p).value
        write(rva, b"\x48\xB8" + struct.pack("<Q", address) + b"\xFF\xE0", purpose)

    def callback_slot(slot: int, callback: object, purpose: str) -> None:
        callbacks.append(callback)
        address = C.cast(callback, C.c_void_p).value
        write(slot, struct.pack("<Q", address), purpose)

    @C.CFUNCTYPE(C.c_uint32)
    def current_pid():
        count("GetCurrentProcessId_input_model")
        return state["pid"]

    @C.CFUNCTYPE(C.c_size_t, C.c_void_p)
    def strlen_model(_):
        count("strlen_input_model")
        return 1

    @C.CFUNCTYPE(C.c_uint32, C.c_void_p, C.c_uint64)
    def producer_hash_model(_, __):
        count("producer_hash_input_model")
        return state["hash"]

    @C.CFUNCTYPE(C.c_uint64)
    def boot_token_model():
        count("B2734_time_token_input_model")
        return state["token"]

    fake_snapshot = 0x13579

    @C.CFUNCTYPE(C.c_void_p, C.c_uint32, C.c_uint32)
    def create_snapshot(flags, pid):
        count("CreateToolhelp32Snapshot_one_entry_model")
        if flags != 2 or pid != 0:
            callback_errors.append(f"unexpected snapshot args {flags}/{pid}")
        return fake_snapshot

    @C.CFUNCTYPE(C.c_int32, C.c_void_p, C.c_void_p)
    def process_first(handle, entry):
        count("Process32FirstW_one_entry_model")
        if handle != fake_snapshot or C.c_uint32.from_address(entry).value != 0x238:
            callback_errors.append("unexpected snapshot handle or PROCESSENTRY32W size")
        blob = bytearray(0x238)
        struct.pack_into("<I", blob, 0, 0x238)
        struct.pack_into("<I", blob, 8, state["observed_pid"])
        name = state["name"]
        if len(name) > 524:
            callback_errors.append("test name does not fit modeled entry storage")
            return 0
        blob[0x2C:0x2C + len(name)] = name
        C.memmove(entry, bytes(blob), len(blob))
        return 1

    @C.CFUNCTYPE(C.c_int32, C.c_void_p, C.c_void_p)
    def process_next(handle, _):
        count("Process32NextW_end_model")
        if handle != fake_snapshot:
            callback_errors.append("unexpected next handle")
        return 0

    @C.CFUNCTYPE(C.c_int32, C.c_void_p)
    def close_snapshot(handle):
        count("CloseHandle_snapshot_model")
        if handle != fake_snapshot:
            callback_errors.append("unexpected close handle")
        return 1

    # Explicit external-value injection. The producer's hash algorithm is NOT
    # being reverified here; ../native_primitives already owns that evidence.
    callback_slot(0x10B2B0, current_pid, "producer PID external input")
    callback_at(0x109D30, strlen_model, "producer basename length external input")
    callback_at(0xCA80, producer_hash_model, "producer precomputed name-hash external input")
    callback_at(0xB2734, boot_token_model, "supplied current/producer token; no clock APIs")
    for thunk, callback, name in [(0xEB155, create_snapshot, "snapshot create"),
                                  (0xEB15B, process_first, "snapshot first"),
                                  (0xEB161, process_next, "snapshot next")]:
        assert captured[thunk:thunk + 2] == b"\xFF\x25"
        slot = thunk + 6 + struct.unpack_from("<i", captured, thunk + 2)[0]
        callback_slot(slot, callback, name + " boundary model")
    callback_slot(0x10B1F0, close_snapshot, "snapshot close boundary model")
    basename = C.create_string_buffer(b"A\0")
    write(0x28EFF8, struct.pack("<Q", C.addressof(basename)), "test basename pointer")

    # ABI glue is not original source and is kept separate from original ranges.
    # Clamp calls the untouched arithmetic range, then normalizes R8W into EAX.
    clamp_stub = stub_rva
    clamp_code = bytearray.fromhex("57564883ec2833f6bf01000000440fbfc1")
    clamp_code += rel(0xE8, clamp_stub + len(clamp_code), 0xD6B4)
    clamp_code += bytes.fromhex("4883c4285e5fc3")
    write(clamp_stub, bytes(clamp_code), "Windows x64 ABI entry/exit for index arithmetic")
    write(0xD6CC, bytes.fromhex("410fb7c0c3"), "test-only return R8W after original arithmetic slice")

    # Radar enters by JMP so its RSP+60 input offset and original call alignment
    # are exact. The original memcpy routine runs unmodified for lengths16,6.
    radar_stub = stub_rva + 0x100
    radar_code = bytearray.fromhex(
        "5741564881ec98000000"
        "488b014889442460488b41084889442468488b410f488944246f4533f6")
    for prefix, target in [(bytes.fromhex("488d0d"), 0x2A73E1),
                           (bytes.fromhex("488d3d"), 0x2A7400)]:
        site = radar_stub + len(radar_code)
        radar_code += prefix + struct.pack("<i", target - (site + 7))
    radar_code += rel(0xE9, radar_stub + len(radar_code), 0xE376)
    radar_exit = radar_stub + len(radar_code)
    radar_code += bytes.fromhex("4881c498000000415e5fc3")
    write(radar_stub, bytes(radar_code), "radar original-block stack/register glue")
    write(0xE3B7, rel(0xE9, 0xE3B7, radar_exit), "stop before registry side effects")

    terminate_stub = stub_rva + 0x200
    terminate_code = bytearray.fromhex("41564883ec204533f6")
    terminate_code += rel(0xE8, terminate_stub + len(terminate_code), 0xE3FE)
    terminate_code += bytes.fromhex("4883c420415ec3")
    write(terminate_stub, bytes(terminate_code), "radar finalization ABI glue")
    write(0xE413, b"\xC3", "stop after original final terminator stores")

    record_stub = stub_rva + 0x300
    record_code = bytearray.fromhex("534881ec80000000488bd9")
    record_code += rel(0xE9, record_stub + len(record_code), 0xFF0E)
    record_exit = record_stub + len(record_code)
    record_code += bytes.fromhex("f30f6f442460f30f7f034881c4800000005bc3")
    write(record_stub, bytes(record_code), "record producer stack/output glue")
    write(0xFF53, rel(0xE9, 0xFF53, record_exit), "stop before process-record registry write")

    old_protection = C.c_ulong()
    for address, size in [(base, 0x200000), (base + stub_rva, 0x1000)]:
        if not k.VirtualProtect(address, size, 0x20, C.byref(old_protection)):
            raise C.WinError(C.get_last_error())
    if not k.FlushInstructionCache(C.c_void_p(-1), base, alloc_size):
        raise C.WinError(C.get_last_error())

    native_clamp = C.CFUNCTYPE(C.c_uint32, C.c_uint16, C.c_uint16)(base + clamp_stub)
    native_radar = C.CFUNCTYPE(None, C.c_void_p)(base + radar_stub)
    native_terminate = C.CFUNCTYPE(None)(base + terminate_stub)
    native_record = C.CFUNCTYPE(None, C.c_void_p)(base + record_stub)
    native_token = C.CFUNCTYPE(C.c_uint64, C.c_uint64)(base + 0xB2968)
    native_entry = C.CFUNCTYPE(C.c_uint64, C.c_uint32, C.c_uint32)(base + 0xB51C4)
    guards_checked = 0

    def token_result(recorded: int, current: int) -> int:
        state["token"] = current
        result = native_token(recorded) & 0xFF
        assert result in (0, 1)
        return result

    def entry_result(expected_pid: int, expected_hash: int, actual_pid: int, name: bytes) -> int:
        state["observed_pid"] = actual_pid
        state["name"] = name + b"\0\0"
        result = native_entry(expected_pid, expected_hash) & 0xFF
        assert result in (0, 1)
        return result

    def reference(line: str) -> str:
        nonlocal guards_checked
        fields = line.split()
        command = fields[0]
        if command == "clamp":
            result = native_clamp(int(fields[1], 16), int(fields[2], 16))
            return f"clamp {result:04x}"
        if command == "radar":
            old_data, initial = bytes.fromhex(fields[1]), bytes.fromhex(fields[2])
            guard = b"\xA7" * 32
            source = C.create_string_buffer(old_data)
            original_source = source.raw
            C.memmove(base + 0x2A73E0 - 32, guard + initial + guard, 102)
            native_radar(C.addressof(source))
            before = C.string_at(base + 0x2A73E0, 38)
            native_terminate()
            after = C.string_at(base + 0x2A73E0, 38)
            assert C.string_at(base + 0x2A73E0 - 32, 32) == guard
            assert C.string_at(base + 0x2A73E0 + 38, 32) == guard
            assert source.raw == original_source
            guards_checked += 1
            return f"radar {before.hex()} {after.hex()}"
        if command == "record":
            state["pid"], state["hash"], state["token"] = (int(value, 16) for value in fields[1:])
            guard = b"\xA7" * 32
            output = C.create_string_buffer(guard + b"\xCC" * 16 + guard)
            native_record(C.addressof(output) + 32)
            assert output.raw[:32] == guard and output.raw[48:80] == guard
            guards_checked += 1
            return "record " + output.raw[32:48].hex()
        if command == "token":
            return f"token {token_result(int(fields[1], 16), int(fields[2], 16))}"
        if command == "entry":
            name = b"" if fields[4] == "-" else bytes.fromhex(fields[4])
            return f"entry {entry_result(int(fields[1], 16), int(fields[2], 16), int(fields[3], 16), name)}"
        if command == "match":
            pid, name_hash, recorded = struct.unpack("<IIQ", bytes.fromhex(fields[1]))
            result = token_result(recorded, int(fields[2], 16))
            if result:
                name = b"" if fields[4] == "-" else bytes.fromhex(fields[4])
                result = entry_result(pid, name_hash, int(fields[3], 16), name)
            return f"match {result}"
        raise ValueError(f"unknown test command: {command}")

    started = time.monotonic()
    inputs = (args.source / "probe_inputs.txt").read_text().splitlines()
    known = json.loads((args.source / "known_vectors.json").read_text())["vectors"]
    counts = {name: sum(line.startswith(name + " ") for line in inputs)
              for name in ["clamp", "radar", "record", "token", "entry", "match"]}
    expected = []
    for index, line in enumerate(inputs):
        if index == 0 or (index and inputs[index - 1].split()[0] != line.split()[0]):
            print(json.dumps({"phase": "original-native", "command": line.split()[0], "index": index}), flush=True)
        expected.append(reference(line))
    known_native = [reference(line) for line, _ in known]
    for (line, manual), actual in zip(known, known_native):
        assert manual == actual, (line, manual, actual)
    assert not callback_errors, callback_errors
    all_inputs = inputs + [line for line, _ in known]
    all_expected = expected + known_native
    rebuilt = subprocess.run([str(args.probe)], input="\n".join(all_inputs) + "\n",
                             text=True, capture_output=True, timeout=90,
                             cwd=args.probe.parent)
    assert rebuilt.returncode == 0, (rebuilt.returncode, rebuilt.stderr)
    actual = rebuilt.stdout.splitlines()
    assert len(actual) == len(all_expected), (len(actual), len(all_expected))
    mismatches = [{"index": index, "input": all_inputs[index], "native": want, "cpp": got}
                  for index, (want, got) in enumerate(zip(all_expected, actual)) if want != got]
    report = {
        "status": "PASS" if not mismatches else "FAIL",
        "guest": socket.gethostname(), "bios_identity_gate": "Build-StartupFlow.ps1",
        "utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "comparison": "original native blocks versus independently compiled C++17",
        "source_sha256": {name: hashlib.sha256((args.source / name).read_bytes()).hexdigest()
                          for name in ["startup_flow.hpp", "startup_flow.cpp", "probe.cpp",
                                       "CMakeLists.txt", "verify_startup_flow.py", "contract.json",
                                       "probe_inputs.txt"]},
        "image_sha256": contract["image_sha256"],
        "probe_sha256": hashlib.sha256(args.probe.read_bytes()).hexdigest(),
        "compiler": "MinGW-W64 g++16.2.0; -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static",
        "matrix_counts": counts, "matrix_total": len(inputs), "known_vector_checks": len(known),
        "total_native_cpp_comparisons": len(all_inputs), "mismatch_count": len(mismatches),
        "mismatches": mismatches[:20], "output_guard_and_input_immutability_checks": guards_checked,
        "callback_counts": callback_counts, "callback_errors": callback_errors,
        "native_callees_unmodified": ["RVA108F80 memcpy lengths16,6", "RVAFEE90 UTF16 strlen"],
        "models": ["record PID/precomputed hash/token supplied at explicit external call boundaries",
                   "single synthetic PROCESSENTRY32W and snapshot APIs; original B51C4 predicate/loop executes",
                   "match command composes original B2968 and B51C4; not original complete caller flow"],
        "exclusions": ["no original EXE launch or existing process access", "no real process enumeration or registry operations",
                       "not clock-helper validation", "not hash producer revalidation", "not whole-application equivalence",
                       "not five-protected-edge restoration", "not hardware/game acceptance", "valid-pointer inputs only"],
        "seconds": time.monotonic() - started,
    }
    (args.output / "native-test-glue.json").write_text(json.dumps(patches, indent=2), encoding="utf-8")
    (args.output / "verification.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    (args.output / "native_expected.txt").write_text("\n".join(all_expected) + "\n", encoding="utf-8")
    (args.output / "cpp_actual.txt").write_text(rebuilt.stdout, encoding="utf-8")
    (args.output / "probe_stderr.txt").write_text(rebuilt.stderr, encoding="utf-8")
    k.VirtualFree(base, 0, 0x8000)
    print(json.dumps({"status": report["status"], "matrix_counts": counts,
                      "matrix_total": len(inputs), "known_vectors": len(known),
                      "mismatches": len(mismatches), "seconds": report["seconds"]}), flush=True)
    if mismatches:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
