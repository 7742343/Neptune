"""EB2 real Services and terminal-path validation; no host execution.

Only this test's child MessageBox is acknowledged. Heap failure is requested
with SIZE_MAX, not by filling memory. Existing programs/dialogs are untouched.
"""
import argparse
import ctypes as C
from ctypes import wintypes as W
import json
import pathlib
import socket
import subprocess
import time

assert socket.gethostname().upper() == 'PC-20260922EB2'
p = argparse.ArgumentParser()
p.add_argument('--probe', type=pathlib.Path, required=True)
p.add_argument('--output', type=pathlib.Path, required=True)
a = p.parse_args()
a.output.mkdir()
u = C.WinDLL('user32', use_last_error=True)
CALLBACK = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
u.EnumWindows.argtypes = [CALLBACK, W.LPARAM]
u.EnumChildWindows.argtypes = [W.HWND, CALLBACK, W.LPARAM]
u.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]
u.GetWindowTextW.argtypes = [W.HWND, W.LPWSTR, C.c_int]
u.GetClassNameW.argtypes = [W.HWND, W.LPWSTR, C.c_int]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.IsWindowVisible.argtypes = [W.HWND]
u.GetDlgCtrlID.argtypes = [W.HWND]
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM,
                                  W.UINT, W.UINT, C.POINTER(C.c_size_t)]
u.SendMessageTimeoutW.restype = W.LPARAM

def window_text(hwnd):
    out = C.create_unicode_buffer(12000)
    result = C.c_size_t()
    # GetWindowText cannot retrieve another process's control text. Use the
    # marshalled system message, bounded to this test's own child controls.
    u.SendMessageTimeoutW(hwnd, 0xD, len(out), C.addressof(out), 2, 1000, C.byref(result))
    return out.value

rows = []
for mode in ('normal', 'oom', 'render'):
    output = a.output / mode
    output.mkdir()
    command = [str(a.probe), mode, str(output)]
    child = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    dialogs, acknowledged = [], set()
    deadline = time.monotonic() + 35
    try:
        while child.poll() is None:
            assert time.monotonic() < deadline, (mode, 'terminal timeout', dialogs)

            @CALLBACK
            def visit(hwnd, _):
                pid = W.DWORD()
                u.GetWindowThreadProcessId(hwnd, C.byref(pid))
                if pid.value != child.pid or hwnd in acknowledged:
                    return True
                name = C.create_unicode_buffer(256)
                u.GetClassNameW(hwnd, name, len(name))
                if name.value != '#32770' or not u.IsWindowVisible(hwnd):
                    return True
                texts, buttons = [], []

                @CALLBACK
                def label(control, _):
                    text = window_text(control)
                    if text:
                        texts.append(text)
                    kind = C.create_unicode_buffer(256)
                    u.GetClassNameW(control, kind, len(kind))
                    if kind.value == 'Button' and u.IsWindowVisible(control):
                        buttons.append(control)
                    return True

                u.EnumChildWindows(hwnd, label, 0)
                if len(buttons) != 1 or not any(len(text) > 20 for text in texts):
                    return True  # creation observed before message/dialog ready
                dialogs.append(dict(title=window_text(hwnd), texts=texts,
                                    button_id=u.GetDlgCtrlID(buttons[0])))
                acknowledged.add(hwnd)
                # EB2's MB_OK message box has one Button with ID 2, not IDOK.
                # Activate the observed child control, not a guessed command ID.
                result = C.c_size_t()
                assert u.SendMessageTimeoutW(buttons[0], 0xF5, 0, 0, 2, 1000,
                                             C.byref(result)), C.get_last_error()
                return True

            u.EnumWindows(visit, 0)
            time.sleep(.025)
        stdout, stderr = child.communicate(timeout=2)
    finally:
        if child.poll() is None:
            child.kill()
            child.communicate()
    row = dict(mode=mode, command=command, pid=child.pid, exit_code=child.returncode,
               stdout=stdout, stderr=stderr, dialogs=dialogs)
    rows.append(row)
    (a.output / 'runs.json').write_text(json.dumps(rows, ensure_ascii=False, indent=2), encoding='utf-8')
    assert child.returncode == 0, row
    if mode == 'normal':
        assert not dialogs and json.loads(stdout)['status'] == 'PASS', row
    else:
        assert len(dialogs) == 1, row
        if mode == 'oom':
            reports = list((output / 'crash').glob('*_OOM.crash'))
            assert len(reports) == 1, row
            report = reports[0].read_text(encoding='ascii')
            assert 'exception_type=OUT_OF_MEMORY\n' in report, report
            assert 'requested_size=18446744073709551615\n' in report, report
            assert f'pid={child.pid}\n' in report and 'hw_mem=total=' in report, report
            assert 'memory' in ' '.join(dialogs[0]['texts']).lower(), row
        else:
            text = ' '.join(dialogs[0]['texts'])
            assert dialogs[0]['title'] == 'Neptune' and '6-1234' in text and 'UTC+8:' in text, row
summary = dict(status='PASS', normal=json.loads(rows[0]['stdout']),
               oom_log_dialog_shutdown=True, render_error_dialog_shutdown=True,
               original_shutdown_exit_codes=[rows[1]['exit_code'], rows[2]['exit_code']],
               dialogs_acknowledged_only_for_owned_children=True,
               simulated_device=False, real_DMA=False, whole_application=False)
(a.output / 'verification.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
print(json.dumps(summary), flush=True)
