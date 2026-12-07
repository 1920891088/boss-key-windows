# -*- coding: utf-8 -*-
"""
老板键（Windows）

- Alt+W        隐藏当前前台窗口，可连续按多次隐藏多个窗口
- Alt+E        一次性恢复所有被隐藏的窗口
- Ctrl+Alt+Q   退出本工具（并自动恢复所有被隐藏的窗口）

说明：Alt+W 常被其他软件占用，普通 RegisterHotKey 会注册失败。
这里改用低级键盘钩子直接截获按键，不依赖全局热键注册。
"""

import ctypes
import datetime
import os
import time
import traceback
from ctypes import wintypes

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

# ---- Windows 常量 ----
ERROR_ALREADY_EXISTS = 183
WH_KEYBOARD_LL = 13
HC_ACTION = 0
WM_KEYDOWN = 0x0100
WM_SYSKEYDOWN = 0x0104
LLKHF_ALTDOWN = 0x20
VK_MENU = 0x12
VK_CONTROL = 0x11
VK_W = 0x57  # 想换键位就改这里
VK_E = 0x45
VK_Q = 0x51
SW_HIDE = 0
SW_RESTORE = 9

LRESULT = ctypes.c_ssize_t


class KBDLLHOOKSTRUCT(ctypes.Structure):
    _fields_ = [
        ("vkCode", wintypes.DWORD),
        ("scanCode", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("dwExtraInfo", ctypes.c_size_t),
    ]


HOOKPROC = ctypes.WINFUNCTYPE(LRESULT, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM)

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
LOG_PATH = os.path.join(BASE_DIR, "boss_key.log")
PID_PATH = os.path.join(BASE_DIR, "boss_key.pid")

# ---- 函数签名 ----
user32.GetForegroundWindow.restype = wintypes.HWND
user32.GetForegroundWindow.argtypes = []
user32.GetWindowTextLengthW.restype = ctypes.c_int
user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
user32.GetWindowTextW.restype = ctypes.c_int
user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user32.ShowWindow.restype = wintypes.BOOL
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
user32.IsWindow.restype = wintypes.BOOL
user32.IsWindow.argtypes = [wintypes.HWND]
user32.IsWindowVisible.restype = wintypes.BOOL
user32.IsWindowVisible.argtypes = [wintypes.HWND]
user32.GetKeyState.restype = ctypes.c_short
user32.GetKeyState.argtypes = [ctypes.c_int]
user32.SetWindowsHookExW.argtypes = [ctypes.c_int, HOOKPROC, ctypes.c_void_p, wintypes.DWORD]
user32.SetWindowsHookExW.restype = ctypes.c_void_p
user32.CallNextHookEx.argtypes = [ctypes.c_void_p, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM]
user32.CallNextHookEx.restype = LRESULT
user32.UnhookWindowsHookEx.argtypes = [ctypes.c_void_p]
user32.UnhookWindowsHookEx.restype = wintypes.BOOL
user32.GetMessageW.restype = ctypes.c_int
user32.GetMessageW.argtypes = [ctypes.POINTER(wintypes.MSG), wintypes.HWND, wintypes.UINT, wintypes.UINT]
user32.TranslateMessage.argtypes = [ctypes.POINTER(wintypes.MSG)]
user32.DispatchMessageW.argtypes = [ctypes.POINTER(wintypes.MSG)]
user32.PostQuitMessage.argtypes = [ctypes.c_int]
kernel32.CreateMutexW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.LPCWSTR]
kernel32.CreateMutexW.restype = ctypes.c_void_p

hidden = []          # [(hwnd, title), ...]
hook_handle = None
hook_proc = None
mutex_handle = None
last_action = 0.0


def log(message):
    """写入日志，每条记录（包括多行堆栈的每一行）都带上本地时间戳。"""
    try:
        timestamp = datetime.datetime.now().strftime("[%Y-%m-%d %H:%M:%S]")
        with open(LOG_PATH, "a", encoding="utf-8") as handle:
            for line in message.splitlines():
                handle.write("%s %s\n" % (timestamp, line))
    except Exception:
        pass


def window_title(hwnd):
    length = user32.GetWindowTextLengthW(hwnd)
    if not length:
        return ""
    buffer = ctypes.create_unicode_buffer(length + 1)
    user32.GetWindowTextW(hwnd, buffer, length + 1)
    return buffer.value


def hideable(hwnd):
    """只隐藏有标题的可见窗口，避免误伤桌面/任务栏等系统窗口。"""
    if not hwnd or not user32.IsWindow(hwnd):
        return False
    if not user32.IsWindowVisible(hwnd):
        return False
    return bool(window_title(hwnd))


def hide_current_window():
    """Alt+W：每次隐藏当前前台窗口，可累积隐藏多个。"""
    hwnd = user32.GetForegroundWindow()
    if not hideable(hwnd):
        log("当前前台窗口不可隐藏，已跳过")
        return

    # 同一个窗口不要重复记录
    if any(item[0] == hwnd for item in hidden):
        log("该窗口已在隐藏列表中，已跳过: " + window_title(hwnd))
        return

    title = window_title(hwnd)
    if user32.ShowWindow(hwnd, SW_HIDE):
        hidden.append((hwnd, title))
        log("隐藏窗口: %s（当前共隐藏 %d 个）" % (title, len(hidden)))
    else:
        log("隐藏窗口失败: " + title)


def restore_hidden_windows():
    """Alt+E：一次性恢复所有被隐藏的窗口。"""
    if not hidden:
        log("当前没有已隐藏的窗口")
        return

    names = []
    for hwnd, title in hidden:
        if user32.IsWindow(hwnd):
            user32.ShowWindow(hwnd, SW_RESTORE)
            names.append(title)
    hidden.clear()
    log("恢复全部窗口（%d 个）: %s" % (len(names), ", ".join(names)))


def keyboard_hook(nCode, wParam, lParam):
    """低级键盘钩子：截获 Alt+W、Alt+E 与 Ctrl+Alt+Q。"""
    global last_action
    try:
        if nCode >= 0 and wParam in (WM_KEYDOWN, WM_SYSKEYDOWN):
            key = ctypes.cast(lParam, ctypes.POINTER(KBDLLHOOKSTRUCT)).contents
            alt = bool(key.flags & LLKHF_ALTDOWN) or user32.GetKeyState(VK_MENU) < 0
            ctrl = user32.GetKeyState(VK_CONTROL) < 0
            now = time.monotonic()

            if alt and not ctrl and key.vkCode == VK_W:
                if now - last_action > 0.25:   # 防连发
                    last_action = now
                    hide_current_window()
                return 1                       # 吞掉按键

            if alt and not ctrl and key.vkCode == VK_E:
                if now - last_action > 0.25:
                    last_action = now
                    restore_hidden_windows()
                return 1

            if alt and ctrl and key.vkCode == VK_Q:
                if now - last_action > 0.25:
                    last_action = now
                    log("收到退出热键")
                    user32.PostQuitMessage(0)
                return 1
    except Exception:
        log("钩子异常:\n" + traceback.format_exc())

    return user32.CallNextHookEx(hook_handle, nCode, wParam, lParam)


def cleanup():
    for hwnd, title in hidden:
        if user32.IsWindow(hwnd):
            user32.ShowWindow(hwnd, SW_RESTORE)
    hidden.clear()
    if hook_handle:
        user32.UnhookWindowsHookEx(hook_handle)
    try:
        if os.path.exists(PID_PATH):
            os.remove(PID_PATH)
    except Exception:
        pass
    log("已退出，键盘钩子已卸载")


def main():
    global hook_handle, hook_proc, mutex_handle

    log("=" * 40)

    # 单实例保护：开机自启和手动双击同时触发时只保留一个
    mutex_handle = kernel32.CreateMutexW(None, False, "BossKey_Single_Instance")
    if ctypes.get_last_error() == ERROR_ALREADY_EXISTS:
        log("已有实例在运行，本次启动退出")
        return 0

    log("启动老板键")
    with open(PID_PATH, "w", encoding="utf-8") as handle:
        handle.write(str(os.getpid()))

    hook_proc = HOOKPROC(keyboard_hook)   # 保持引用，防止被回收
    hook_handle = user32.SetWindowsHookExW(WH_KEYBOARD_LL, hook_proc, None, 0)
    if not hook_handle:
        log("安装键盘钩子失败，错误码: %d" % ctypes.get_last_error())
        return 1

    log("热键就绪: Alt+W 隐藏当前窗口(可多个), Alt+E 恢复全部, Ctrl+Alt+Q 退出")

    msg = wintypes.MSG()
    while True:
        result = user32.GetMessageW(ctypes.byref(msg), None, 0, 0)
        if result <= 0:
            break
        user32.TranslateMessage(ctypes.byref(msg))
        user32.DispatchMessageW(ctypes.byref(msg))

    cleanup()
    return 0


if __name__ == "__main__":
    try:
        exit_code = main()
    except Exception:
        log("异常:\n" + traceback.format_exc())
        exit_code = 1
    raise SystemExit(exit_code)
