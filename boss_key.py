# -*- coding: utf-8 -*-
"""
老板键（Windows）— 配置驱动版

键位、模式均由 boss_key_config.json 决定，可用随附的 Qt 上位机修改。
两种模式：
  split  独立键位：隐藏键可连续隐藏多个窗口，恢复键一次性恢复全部
  same   同键切换：同一个键第一次隐藏当前窗口，再按一次恢复该窗口

默认键位（无配置文件时）：
  Alt+W          隐藏 / 切换
  Alt+E          恢复全部（仅 split 模式）
  Ctrl+Alt+Q     退出（自动恢复已隐藏窗口）

实现说明：Alt+W 常被其他软件占用，RegisterHotKey 会注册失败。
这里使用低级键盘钩子直接截获按键，不依赖全局热键注册。
"""

import ctypes
import datetime
import json
import os
import threading
import time
import traceback
from ctypes import wintypes

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

# ---- Windows 常量 ----
ERROR_ALREADY_EXISTS = 183
WH_KEYBOARD_LL = 13
WM_KEYDOWN = 0x0100
WM_SYSKEYDOWN = 0x0104
WM_QUIT = 0x0012
PM_REMOVE = 0x0001
LLKHF_ALTDOWN = 0x20
VK_MENU = 0x12
VK_CONTROL = 0x11
VK_SHIFT = 0x10
VK_LWIN = 0x5B
VK_RWIN = 0x5C
SW_HIDE = 0
SW_RESTORE = 9

LRESULT = ctypes.c_ssize_t
MODIFIERS = ("alt", "ctrl", "shift", "win")

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
LOG_PATH = os.path.join(BASE_DIR, "boss_key.log")
PID_PATH = os.path.join(BASE_DIR, "boss_key.pid")
CONFIG_PATH = os.path.join(BASE_DIR, "boss_key_config.json")
CMD_PATH = os.path.join(BASE_DIR, "boss_key_cmd.txt")
STATUS_PATH = os.path.join(BASE_DIR, "boss_key_status.json")

DEFAULT_CONFIG = {
    "mode": "split",
    "hide": {"vk": 0x57, "alt": True, "ctrl": False, "shift": False, "win": False},   # Alt+W
    "restore": {"vk": 0x45, "alt": True, "ctrl": False, "shift": False, "win": False},  # Alt+E
    "quit": {"vk": 0x51, "alt": True, "ctrl": True, "shift": False, "win": False},     # Ctrl+Alt+Q
}


class KBDLLHOOKSTRUCT(ctypes.Structure):
    _fields_ = [
        ("vkCode", wintypes.DWORD),
        ("scanCode", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("dwExtraInfo", ctypes.c_size_t),
    ]


HOOKPROC = ctypes.WINFUNCTYPE(LRESULT, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM)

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
user32.PeekMessageW.argtypes = [ctypes.POINTER(wintypes.MSG), wintypes.HWND,
                                wintypes.UINT, wintypes.UINT, wintypes.UINT]
user32.PeekMessageW.restype = wintypes.BOOL
user32.TranslateMessage.argtypes = [ctypes.POINTER(wintypes.MSG)]
user32.DispatchMessageW.argtypes = [ctypes.POINTER(wintypes.MSG)]
user32.PostQuitMessage.argtypes = [ctypes.c_int]
kernel32.CreateMutexW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.LPCWSTR]
kernel32.CreateMutexW.restype = ctypes.c_void_p

hidden = []           # [(hwnd, title), ...]
hook_handle = None
hook_proc = None
mutex_handle = None
last_action = 0.0
stop_event = threading.Event()
config = json.loads(json.dumps(DEFAULT_CONFIG))


def log(message):
    """写入日志，每条记录（包括多行堆栈的每一行）都带上本地时间戳。"""
    try:
        timestamp = datetime.datetime.now().strftime("[%Y-%m-%d %H:%M:%S]")
        with open(LOG_PATH, "a", encoding="utf-8") as handle:
            for line in message.splitlines():
                handle.write("%s %s\n" % (timestamp, line))
    except Exception:
        pass


def normalize_definition(value, default):
    result = dict(default)
    if not isinstance(value, dict):
        return result
    try:
        result["vk"] = int(value.get("vk", default["vk"])) & 0xFF
    except (TypeError, ValueError):
        pass
    for name in MODIFIERS:
        result[name] = bool(value.get(name, default[name]))
    return result


def load_config():
    """读取上位机写入的配置；缺失或损坏时回退到默认键位。"""
    cfg = json.loads(json.dumps(DEFAULT_CONFIG))
    try:
        with open(CONFIG_PATH, "r", encoding="utf-8") as handle:
            data = json.load(handle)
        mode = str(data.get("mode", "split")).lower()
        cfg["mode"] = "same" if mode in ("same", "toggle", "single") else "split"
        for name in ("hide", "restore", "quit"):
            cfg[name] = normalize_definition(data.get(name), DEFAULT_CONFIG[name])
        if cfg["mode"] == "same":
            cfg["restore"] = dict(cfg["hide"])   # 同键模式下恢复键与隐藏键一致
    except FileNotFoundError:
        pass
    except Exception as exc:
        log("读取配置失败，使用默认键位: %s" % exc)
    return cfg


def describe(definition):
    parts = []
    for name, label in (("ctrl", "Ctrl"), ("alt", "Alt"), ("shift", "Shift"), ("win", "Win")):
        if definition.get(name):
            parts.append(label)
    vk = definition.get("vk", 0)
    if 0x41 <= vk <= 0x5A or 0x30 <= vk <= 0x39:
        parts.append(chr(vk))
    elif 0x70 <= vk <= 0x7B:
        parts.append("F%d" % (vk - 0x6F))
    else:
        parts.append("VK_%02X" % vk)
    return " + ".join(parts) or "(未设置)"


def key_state(key):
    return {
        "alt": bool(key.flags & LLKHF_ALTDOWN) or user32.GetKeyState(VK_MENU) < 0,
        "ctrl": user32.GetKeyState(VK_CONTROL) < 0,
        "shift": user32.GetKeyState(VK_SHIFT) < 0,
        "win": user32.GetKeyState(VK_LWIN) < 0 or user32.GetKeyState(VK_RWIN) < 0,
    }


def matches(definition, vk, state):
    if not definition.get("vk") or vk != definition["vk"]:
        return False
    return all(state[name] == definition[name] for name in MODIFIERS)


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


def write_status():
    try:
        payload = {
            "running": True,
            "pid": os.getpid(),
            "hidden": len(hidden),
            "mode": config["mode"],
            "hide": describe(config["hide"]),
            "restore": describe(config["restore"]),
            "quit": describe(config["quit"]),
        }
        with open(STATUS_PATH, "w", encoding="utf-8") as handle:
            json.dump(payload, handle, ensure_ascii=False)
    except Exception:
        pass


def clear_status():
    try:
        with open(STATUS_PATH, "w", encoding="utf-8") as handle:
            json.dump({"running": False, "hidden": 0}, handle, ensure_ascii=False)
    except Exception:
        pass


def hide_current_window():
    """隐藏当前前台窗口。"""
    hwnd = user32.GetForegroundWindow()
    if not hideable(hwnd):
        log("当前前台窗口不可隐藏，已跳过")
        return

    if any(item[0] == hwnd for item in hidden):
        log("该窗口已在隐藏列表中，已跳过: " + window_title(hwnd))
        return

    title = window_title(hwnd)
    if user32.ShowWindow(hwnd, SW_HIDE):
        hidden.append((hwnd, title))
        log("隐藏窗口: %s（当前共隐藏 %d 个）" % (title, len(hidden)))
        write_status()
    else:
        log("隐藏窗口失败: " + title)


def restore_hidden_windows():
    """恢复所有被隐藏的窗口。"""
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
    write_status()


def toggle_single_window():
    """同键模式：第一次隐藏单个窗口，再按一次恢复。"""
    if hidden:
        hwnd, title = hidden.pop(0)
        if user32.IsWindow(hwnd):
            user32.ShowWindow(hwnd, SW_RESTORE)
        log("恢复窗口: " + title)
        write_status()
    else:
        hide_current_window()


def keyboard_hook(nCode, wParam, lParam):
    """低级键盘钩子：按当前配置匹配隐藏/恢复/退出键。"""
    global last_action
    try:
        if nCode >= 0 and wParam in (WM_KEYDOWN, WM_SYSKEYDOWN):
            key = ctypes.cast(lParam, ctypes.POINTER(KBDLLHOOKSTRUCT)).contents
            state = key_state(key)
            now = time.monotonic()

            if matches(config["hide"], key.vkCode, state):
                if now - last_action > 0.25:       # 防连发
                    last_action = now
                    if config["mode"] == "same":
                        toggle_single_window()
                    else:
                        hide_current_window()
                return 1                           # 吞掉按键

            if config["mode"] == "split" and matches(config["restore"], key.vkCode, state):
                if now - last_action > 0.25:
                    last_action = now
                    restore_hidden_windows()
                return 1

            if matches(config["quit"], key.vkCode, state):
                if now - last_action > 0.25:
                    last_action = now
                    log("收到退出热键")
                    stop_event.set()
                return 1
    except Exception:
        log("钩子异常:\n" + traceback.format_exc())

    return user32.CallNextHookEx(hook_handle, nCode, wParam, lParam)


def command_watcher():
    """轮询上位机写入的停止指令，避免强杀进程导致窗口无法恢复。"""
    while not stop_event.wait(0.15):
        try:
            if os.path.exists(CMD_PATH):
                with open(CMD_PATH, "r", encoding="utf-8") as handle:
                    command = handle.read().strip().lower()
                try:
                    os.remove(CMD_PATH)
                except OSError:
                    pass
                if command in ("quit", "stop", "exit"):
                    log("收到上位机停止指令")
                    stop_event.set()
        except Exception:
            pass


def cleanup():
    for hwnd, title in hidden:
        if user32.IsWindow(hwnd):
            user32.ShowWindow(hwnd, SW_RESTORE)
    hidden.clear()
    if hook_handle:
        user32.UnhookWindowsHookEx(hook_handle)
    for path in (PID_PATH, CMD_PATH):
        try:
            if os.path.exists(path):
                os.remove(path)
        except OSError:
            pass
    clear_status()
    log("已退出，键盘钩子已卸载")


def main():
    global config, hook_handle, hook_proc, mutex_handle

    log("=" * 40)
    config = load_config()

    # 单实例保护：开机自启和手动双击同时触发时只保留一个
    mutex_handle = kernel32.CreateMutexW(None, False, "BossKey_Single_Instance")
    if ctypes.get_last_error() == ERROR_ALREADY_EXISTS:
        log("已有实例在运行，本次启动退出")
        return 0

    try:
        if os.path.exists(CMD_PATH):
            os.remove(CMD_PATH)
    except OSError:
        pass

    log("启动老板键（模式: %s）" % config["mode"])
    log("热键 -> 隐藏/切换: %s | 恢复: %s | 退出: %s"
        % (describe(config["hide"]), describe(config["restore"]), describe(config["quit"])))

    with open(PID_PATH, "w", encoding="utf-8") as handle:
        handle.write(str(os.getpid()))

    watcher = threading.Thread(target=command_watcher, daemon=True)
    watcher.start()

    hook_proc = HOOKPROC(keyboard_hook)   # 保持引用，防止被回收
    hook_handle = user32.SetWindowsHookExW(WH_KEYBOARD_LL, hook_proc, None, 0)
    if not hook_handle:
        log("安装键盘钩子失败，错误码: %d" % ctypes.get_last_error())
        stop_event.set()
        cleanup()
        return 1

    write_status()
    log("热键就绪，等待操作")

    msg = wintypes.MSG()
    while not stop_event.is_set():
        if user32.PeekMessageW(ctypes.byref(msg), None, 0, 0, PM_REMOVE):
            if msg.message == WM_QUIT:
                break
            user32.TranslateMessage(ctypes.byref(msg))
            user32.DispatchMessageW(ctypes.byref(msg))
        else:
            time.sleep(0.02)

    cleanup()
    return 0


if __name__ == "__main__":
    try:
        exit_code = main()
    except Exception:
        log("异常:\n" + traceback.format_exc())
        exit_code = 1
    raise SystemExit(exit_code)
