<div align="center">

# 🪟 Boss Key · 老板键

> 一键「隐身」，一键「还原」—— 摸鱼也可以很从容。 😌

[![Windows](https://img.shields.io/badge/Platform-Windows-0078D4?logo=windows&logoColor=white)](https://www.microsoft.com/windows)
[![Python](https://img.shields.io/badge/Python-3.8%2B-3776AB?logo=python&logoColor=white)](https://www.python.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

</div>

---

## ✨ 简介

一个跑在 Windows 上的**本地小工具**：按下热键，立刻把当前窗口藏起来；再按一下，所有被藏起来的窗口原样恢复。

- 🧘 **无感**：常驻后台，不弹窗、不占任务栏
- 🪝 **可靠**：使用低级键盘钩子，`Alt+W` 被别的软件占用也能截获
- 🪟 **多窗口**：可以连续隐藏多个窗口，再一次性全部恢复
- 🔒 **隐私**：纯本地运行，不联网、不上传任何数据
- 🛡️ **单实例**：开机自启和手动双击同时触发，也只会运行一个
- 📝 **可追溯**：所有操作写入带时间戳的日志

---

## ⌨️ 快捷键

| 快捷键 | 功能 | 说明 |
| :--- | :--- | :--- |
| `Alt` + `W` | 隐藏窗口 | 每按一次隐藏当前前台窗口，可连续隐藏多个 |
| `Alt` + `E` | 恢复全部 | 一次性恢复所有被隐藏的窗口 |
| `Ctrl` + `Alt` + `Q` | 退出程序 | 退出前自动恢复所有窗口，并卸载键盘钩子 |

> 💡 按键有 0.25 秒防连发，长按不会误触发多次。

---

## 🚀 快速开始

### 1. 配置 Python 路径

打开 `启动老板键.vbs`，把 `pythonw` 改成你本机的 Python 路径：

```vbs
pythonw = "C:\Users\admin\.workbuddy\binaries\python\versions\3.13.12\pythonw.exe"
```

> 使用 `pythonw.exe` 而不是 `python.exe`，这样运行时不会弹出黑色控制台窗口。

### 2. 启动 / 停止

| 操作 | 方法 |
| :--- | :--- |
| ▶️ 启动 | 双击 `启动老板键.vbs` |
| ⏹️ 停止 | 双击 `停止老板键.vbs`，或直接按 `Ctrl+Alt+Q` |
| 🔁 开机自启 | 双击 `设置开机自启.vbs` |
| 🚫 取消自启 | 双击 `取消开机自启.vbs` |

### 3. 验证

随便打开一个窗口，按 `Alt+W` 它应该立刻消失；再按 `Alt+E` 它就会回来。打开 `boss_key.log` 可以看到类似记录：

```text
[2026-12-07 10:41:52] 隐藏窗口: WorkBuddy（当前共隐藏 1 个）
[2026-12-07 10:41:57] 恢复全部窗口（1 个）: WorkBuddy
```

---

## 📂 目录结构

```text
boss-key/
├── boss_key.py           # 核心程序（键盘钩子 + 窗口隐藏/恢复）
├── 启动老板键.vbs         # 静默启动（无控制台窗口）
├── 停止老板键.vbs         # 按 PID 结束进程
├── 设置开机自启.vbs       # 在「启动」文件夹创建快捷方式
├── 取消开机自启.vbs       # 删除该快捷方式
├── boss_key.log          # 运行日志（带时间戳）
├── boss_key.pid          # 当前进程号
└── README.md
```

> `boss_key.log` 和 `boss_key.pid` 是运行产物，已加入 `.gitignore`，不会提交到仓库。

---

## ⚙️ 自定义键位

编辑 `boss_key.py` 顶部的常量即可（键位是 Windows 虚拟键码）：

```python
VK_W = 0x57   # 隐藏
VK_E = 0x45   # 恢复
VK_Q = 0x51   # 退出
```

改完重启程序生效。常见虚拟键码：`0x41~0x5A` 对应 `A~Z`，`0x70~0x7B` 对应 `F1~F12`。

---

## ❓ 常见问题

**Q：为什么不用 `RegisterHotKey`，要用键盘钩子？**
A：`Alt+W`、`Alt+E` 这类组合经常被浏览器、输入法等软件注册占用，全局热键会注册失败。低级钩子直接截获按键，不依赖注册，成功率更高。

**Q：按了没反应怎么办？**
A：先看 `boss_key.log` 有没有新记录。如果日志里有「安装键盘钩子失败」，说明钩子被安全软件拦截了，把 Python 加入白名单再试。

**Q：会不会记录我打开的窗口内容？**
A：不会。日志只记录**窗口标题**用于确认恢复目标，不读取任何窗口内容，也不会发送到网络。

**Q：为什么有时候提示「当前前台窗口不可隐藏，已跳过」？**
A：桌面、任务栏等系统窗口没有标题或不可见，程序会主动跳过，避免把系统界面藏起来。

---

## ⚠️ 免责声明

请在工作场合遵守公司规定合理使用。本工具仅供个人学习与本地使用，作者不对误用造成的后果负责。

---

<div align="center">

Made with ☕ and a little bit of 摸鱼精神.

</div>
