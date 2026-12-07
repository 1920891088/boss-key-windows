<div align="center">

# :fish: Boss Key · 老板键

> 一键「隐身」，一键「还原」—— 摸鱼也可以很从容。 :relaxed:

[![Windows](https://img.shields.io/badge/Platform-Windows-0078D4?logo=windows&logoColor=white)](https://www.microsoft.com/windows)
[![Qt 6](https://img.shields.io/badge/Qt-6.8.3-41CD52?logo=qt&logoColor=white)](https://www.qt.io/)
[![Python](https://img.shields.io/badge/Python-3.8%2B-3776AB?logo=python&logoColor=white)](https://www.python.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

</div>

---

## :sparkles: 简介

一个跑在 Windows 上的**本地小工具**：按下热键，立刻把当前窗口藏起来；再按一下，窗口原样恢复。

带有一个 **Qt 上位机**（`BossKeyPanel.exe`，图标来自 `上位机/icon_source.jpg`），所有设置都可以在界面里点选完成，不必改代码。

- :fish: **可视化控制台**：启动/停止、开机自启、工作模式、键位设置全在 GUI 里
- :meditation: **无感**：常驻后台，不弹窗、不占任务栏
- :hook: **可靠**：使用低级键盘钩子，热键被别的软件占用也能截获
- :twisted_rightwards_arrows: **双模式**：独立键位（隐藏多个 / 恢复全部）或同键切换（隐藏单个 / 再按恢复）
- :keyboard: **自定义键位**：任意 `Ctrl / Alt / Shift / Win + 按键` 组合，点击输入框直接按键即可
- :lock: **隐私**：纯本地运行，不联网、不上传任何数据
- :shield: **单实例**：开机自启和手动启动同时触发，也只会运行一个
- :memo: **可追溯**：所有操作写入带时间戳的日志

---

## :rocket: 快速开始

### 1. 直接运行上位机

双击 **`BossKeyPanel.exe`** 即可打开控制台。首次打开时：

1. 选择工作模式（默认「独立键位」）
2. 如需改键，点击键位输入框后直接按下组合键（按 `Esc` 清除）
3. 点击 **「保存并应用」**

> 启动时会自动在脚本目录查找 `pythonw.exe`（脚本同目录 → venv → PATH → 常见安装目录 → 注册表），不需要再手动修改 Python 路径。找不到时会回退到 `python.exe`。

### 2. 控制台功能

| 区域 | 功能 |
| :--- | :--- |
| **进程控制** | 启动 / 停止老板键；停止时会自动恢复已隐藏的窗口 |
| **开机自动运行** | 开启 / 关闭开机自启（在「启动」文件夹创建 `BossKey.lnk`）。**启动的是老板键脚本 `启动老板键.vbs`，不是上位机** |
| **工作模式** | 独立键位 / 同键切换 |
| **键位设置** | 隐藏（或切换）键、恢复键、退出键 |
| **托盘** | 双击图标重新打开窗口；右键菜单可快速启动/停止/退出 |
| **:boom: 自我毁灭** | 永久删除整个工程目录（含源码、配置、日志、exe）。会先弹窗警告，并要求输入「删除工程」二次确认 |

### 3. 只用脚本（不运行上位机）

| 操作 | 方法 |
| :--- | :--- |
| :arrow_forward: 启动 | 双击 `启动老板键.vbs` |
| :black_square_for_stop: 停止 | 双击 `停止老板键.vbs`，或按配置好的退出键 |
| :repeat: 开机自启 | 双击 `设置开机自启.vbs` |
| :no_entry_sign: 取消自启 | 双击 `取消开机自启.vbs` |

### 4. 验证

随便打开一个窗口，按隐藏键它应该立刻消失；再按恢复键（或再次按切换键）它就会回来。打开 `boss_key.log` 可以看到类似记录：

```text
[2026-12-07 11:03:12] 启动老板键（模式: split）
[2026-12-07 11:03:12] 热键 -> 隐藏/切换: Alt + W | 恢复: Alt + E | 退出: Ctrl + Alt + Q
[2026-12-07 11:03:20] 隐藏窗口: WorkBuddy（当前共隐藏 1 个）
[2026-12-07 11:03:25] 恢复全部窗口（1 个）: WorkBuddy
```

---

## :bulb: 两种方式设置键位（exe 设置 / 手动改脚本）

配置和键位有**两条路径**，任选其一，效果完全一样：

### 方式 A：用 exe 图形界面设置（推荐）

双击 `BossKeyPanel.exe` → 选模式 → 点击键位输入框后按下你想要的组合键 → 点「保存并应用」。
上位机会把设置写入 `boss_key_config.json`，并在程序运行时自动重启老板键让它立即生效。**全程不用碰代码。**

### 方式 B：不用 exe，手动修改脚本 / 配置

如果你只想用脚本、不想运行上位机，有两种改法：

**B1. 编辑 `boss_key_config.json`**（推荐，改完重启老板键即可）：

```json
{
  "mode": "split",
  "hide":    { "vk": 87, "alt": true,  "ctrl": false, "shift": false, "win": false },
  "restore": { "vk": 69, "alt": true,  "ctrl": false, "shift": false, "win": false },
  "quit":    { "vk": 81, "alt": true,  "ctrl": true,  "shift": false, "win": false }
}
```

- `mode`：`split`（独立键位，可隐藏多个 + 独立键恢复全部）或 `same`（同键切换，隐藏单个再按恢复）
- `hide` / `restore` / `quit`：分别对应隐藏（或切换）、恢复全部、退出
- 每个键位由 `alt` / `ctrl` / `shift` / `win` 四个修饰键开关 + `vk` 主键码组成
- `vk` 是 Windows 虚拟键码：`A~Z` 为 `0x41~0x5A`（十进制 65~90），`0~9` 为 `0x30~0x39`，`F1~F12` 为 `0x70~0x7B`。上例 `87 = W`、`69 = E`、`81 = Q`

**B2. 直接改 `boss_key.py` 顶部的 `DEFAULT_CONFIG`**：

```python
DEFAULT_CONFIG = {
    "mode": "split",
    "hide":    {"vk": 0x57, "alt": True,  "ctrl": False, "shift": False, "win": False},   # Alt+W
    "restore": {"vk": 0x45, "alt": True,  "ctrl": False, "shift": False, "win": False},   # Alt+E
    "quit":    {"vk": 0x51, "alt": True,  "ctrl": True,  "shift": False, "win": False},   # Ctrl+Alt+Q
}
```

> 优先级：`boss_key_config.json` 存在时以它为准；**配置文件缺失或字段不全时，自动回退到这里的默认值**。所以改脚本常量相当于设置「出厂默认」，改 JSON 则是覆盖它。

---

## :keyboard: 两种工作模式

| 模式 | 键位行为 | 适用场景 |
| :--- | :--- | :--- |
| **独立键位** | 隐藏键每按一次隐藏一个窗口（可累积多个）；恢复键一次性恢复全部 | 需要同时藏掉多个窗口 |
| **同键切换** | 同一个键第一次隐藏当前单个窗口，再按一次恢复它 | 只想快速藏一个窗口 |

退出键在两种模式下都可用，退出时自动恢复所有已隐藏的窗口。

默认键位：

| 快捷键 | 功能 | 说明 |
| :--- | :--- | :--- |
| `Alt` + `W` | 隐藏 / 切换 | 独立键位模式下可连续隐藏多个 |
| `Alt` + `E` | 恢复全部 | 仅独立键位模式使用 |
| `Ctrl` + `Alt` + `Q` | 退出程序 | 退出前自动恢复窗口并卸载钩子 |

> :bulb: 按键有 0.25 秒防连发，长按不会误触发多次。

---

## :file_folder: 目录结构

```text
boss-key/
├── BossKeyPanel.exe       # Qt 上位机（图标来自 icon_source.jpg）
├── boss_key.py            # 核心程序（键盘钩子 + 窗口隐藏/恢复）
├── boss_key_config.json   # 键位与模式配置（由上位机生成，也可手动编辑）
├── boss_key_status.json   # 运行状态（由核心程序生成）
├── boss_key_cmd.txt       # 上位机 -> 核心程序的控制指令
├── 启动老板键.vbs          # 静默启动，自动查找 Python
├── 停止老板键.vbs          # 按 PID 结束进程
├── 设置开机自启.vbs        # 在「启动」文件夹创建快捷方式
├── 取消开机自启.vbs        # 删除该快捷方式
├── 上位机/                 # Qt 源码、图标与构建脚本
│   ├── main.cpp
│   ├── BossKeyPanel.pro
│   ├── icon_source.jpg    # 图标源文件
│   ├── make_icon.py       # 初版鱼形图标生成器（可保留参考）
│   ├── fish.ico / fish.png # 由 icon_source.jpg 转换出的当前图标
│   └── app.rc / resources.qrc
├── boss_key.log           # 运行日志（带时间戳）
├── boss_key.pid           # 当前进程号
└── README.md
```

> `boss_key.log`、`boss_key.pid`、`boss_key_config.json`、`boss_key_status.json`、`boss_key_cmd.txt` 是运行产物，已加入 `.gitignore`。

---

## :hammer_and_wrench: 从源码编译上位机

需要 Qt 6.8.3（MinGW 64 位）与 Qt Creator，或命令行：

```bash
mkdir -p 上位机/build
qmake -o 上位机/build/Makefile 上位机/BossKeyPanel.pro
mingw32-make -C 上位机/build -j4
windeployqt --no-translations --compiler-runtime BossKeyPanel.exe
```

`windeployqt` 会把 Qt 运行库复制到 exe 同目录，这样上位机才能独立运行。当前图标由 `上位机/icon_source.jpg` 裁剪缩放为 256×256 后封装为 `fish.ico` / `fish.png`；`make_icon.py` 是初版鱼形图标的生成器，保留作参考。

---

## :question: 常见问题

**Q：为什么不直接改 `boss_key.py` 里的常量？**
A：两种方式都行，见上面「两种方式设置键位」。上位机把配置写到 `boss_key_config.json`，改完立即生效；直接改脚本里 `DEFAULT_CONFIG` 也可以，作为默认值或在没有配置文件时使用。

**Q：为什么不用 `RegisterHotKey`，要用键盘钩子？**
A：`Alt+W`、`Alt+E` 这类组合经常被浏览器、输入法等软件注册占用，全局热键会注册失败。低级钩子直接截获按键，不依赖注册，成功率更高。

**Q：按了没反应怎么办？**
A：先看 `boss_key.log` 有没有新记录。如果日志里有「安装键盘钩子失败」，说明钩子被安全软件拦截了，把 Python 加入白名单再试。

**Q：会不会记录我打开的窗口内容？**
A：不会。日志只记录**窗口标题**用于确认恢复目标，不读取任何窗口内容，也不会发送到网络。

**Q：为什么有时候提示「当前前台窗口不可隐藏，已跳过」？**
A：桌面、任务栏等系统窗口没有标题或不可见，程序会主动跳过，避免把系统界面藏起来。

**Q：换电脑后 exe 打不开？**
A：Qt 上位机需要同目录的 Qt DLL。重新运行一次 `windeployqt` 即可补齐依赖。

**Q：exe 图标看着还是旧的？**
A：Windows 会缓存文件图标。删除 `%LOCALAPPDATA%\IconCache.db` 及 `%LOCALAPPDATA%\Microsoft\Windows\Explorer\iconcache_*.db` 后重启资源管理器即可刷新（exe 内嵌图标本身已是新的）。

---

## :warning: 免责声明

请在工作场合遵守公司规定合理使用。本工具仅供个人学习与本地使用，作者不对误用造成的后果负责。

---

<div align="center">

Made with :coffee: and a little bit of 摸鱼精神.

</div>
