// BossKeyPanel - Qt frontend for the Windows boss-key utility.
// Build with Qt 6.8.3 (MinGW 64-bit). No Q_OBJECT / moc is used.

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objidl.h>
#include <objbase.h>

#ifndef PROCESS_QUERY_LIMITED_INFORMATION
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QKeyEvent>
#include <QInputDialog>
#include <QMessageBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

// ---------------------------------------------------------------- path helpers
static QString appDir() { return QCoreApplication::applicationDirPath(); }
static QString configPath() { return appDir() + "/boss_key_config.json"; }
static QString pidPath() { return appDir() + "/boss_key.pid"; }
static QString statusPath() { return appDir() + "/boss_key_status.json"; }
static QString cmdPath() { return appDir() + "/boss_key_cmd.txt"; }
static QString logPath() { return appDir() + "/boss_key.log"; }
static QString startVbsPath() { return appDir() + "/启动老板键.vbs"; }

static QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QJsonObject();
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return QJsonObject();
    return doc.object();
}

static bool isPidAlive(int pid)
{
    if (pid <= 0)
        return false;
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!handle)
        return false;
    DWORD code = 0;
    const BOOL ok = GetExitCodeProcess(handle, &code);
    CloseHandle(handle);
    return ok && code == STILL_ACTIVE;
}

static int currentPid()
{
    const QJsonObject status = readJson(statusPath());
    const int pid = status.value("pid").toInt(0);
    if (status.value("running").toBool(false) && isPidAlive(pid))
        return pid;

    QFile file(pidPath());
    if (file.open(QIODevice::ReadOnly)) {
        bool ok = false;
        const int fallback = QString::fromUtf8(file.readAll()).trimmed().toInt(&ok);
        if (ok && isPidAlive(fallback))
            return fallback;
    }
    return 0;
}

static QString startupDir()
{
    wchar_t buffer[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, 0, buffer)))
        return QString::fromWCharArray(buffer);
    return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) + "/Startup";
}

static QString shortcutPath() { return startupDir() + "/BossKey.lnk"; }

static QString systemDirectory()
{
    wchar_t buffer[MAX_PATH] = {};
    const UINT length = GetSystemDirectoryW(buffer, MAX_PATH);
    return QString::fromWCharArray(buffer, static_cast<int>(length));
}

static bool createShortcut(const QString &link, const QString &target,
                           const QString &arguments, const QString &workingDir,
                           const QString &iconPath)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW *shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void **>(&shellLink));
    bool ok = false;
    if (SUCCEEDED(hr) && shellLink) {
        shellLink->SetPath(reinterpret_cast<const wchar_t *>(target.utf16()));
        shellLink->SetArguments(reinterpret_cast<const wchar_t *>(arguments.utf16()));
        shellLink->SetWorkingDirectory(reinterpret_cast<const wchar_t *>(workingDir.utf16()));
        shellLink->SetIconLocation(reinterpret_cast<const wchar_t *>(iconPath.utf16()), 0);

        IPersistFile *persist = nullptr;
        hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&persist));
        if (SUCCEEDED(hr) && persist) {
            hr = persist->Save(reinterpret_cast<const wchar_t *>(link.utf16()), TRUE);
            ok = SUCCEEDED(hr);
            persist->Release();
        }
        shellLink->Release();
    }
    CoUninitialize();
    return ok;
}

static bool enableAutoStart()
{
    if (!QFile::exists(startVbsPath()))
        return false;
    const QString wscript = systemDirectory() + "\\wscript.exe";
    const QString arguments = "\"" + startVbsPath() + "\"";
    return createShortcut(shortcutPath(), wscript, arguments, appDir(),
                          QCoreApplication::applicationFilePath());
}

// ---------------------------------------------------------------- key helper
struct KeyCombo {
    quint32 vk = 0;
    bool alt = false;
    bool ctrl = false;
    bool shift = false;
    bool win = false;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["vk"] = static_cast<int>(vk);
        o["alt"] = alt;
        o["ctrl"] = ctrl;
        o["shift"] = shift;
        o["win"] = win;
        return o;
    }

    static KeyCombo fromJson(const QJsonObject &o, const KeyCombo &fallback)
    {
        KeyCombo c = fallback;
        if (o.isEmpty())
            return c;
        if (o.contains("vk"))
            c.vk = static_cast<quint32>(o.value("vk").toInt(static_cast<int>(c.vk)));
        c.alt = o.value("alt").toBool(c.alt);
        c.ctrl = o.value("ctrl").toBool(c.ctrl);
        c.shift = o.value("shift").toBool(c.shift);
        c.win = o.value("win").toBool(c.win);
        return c;
    }

    bool sameAs(const KeyCombo &other) const
    {
        return vk == other.vk && alt == other.alt && ctrl == other.ctrl
               && shift == other.shift && win == other.win;
    }

    QString display() const
    {
        if (!vk)
            return QString::fromUtf8("未设置");
        QStringList parts;
        if (ctrl) parts << "Ctrl";
        if (alt) parts << "Alt";
        if (shift) parts << "Shift";
        if (win) parts << "Win";
        parts << keyName(vk);
        return parts.join(" + ");
    }

    static QString keyName(quint32 vk)
    {
        if (vk >= 0x41 && vk <= 0x5A)
            return QString(QChar(static_cast<int>(vk)));
        if (vk >= 0x30 && vk <= 0x39)
            return QString(QChar(static_cast<int>(vk)));
        if (vk >= 0x70 && vk <= 0x7B)
            return QString("F%1").arg(static_cast<int>(vk - 0x6F));
        switch (vk) {
        case VK_SPACE: return "Space";
        case VK_RETURN: return "Enter";
        case VK_TAB: return "Tab";
        case VK_BACK: return "Backspace";
        case VK_UP: return "Up";
        case VK_DOWN: return "Down";
        case VK_LEFT: return "Left";
        case VK_RIGHT: return "Right";
        case VK_OEM_PLUS: return "+";
        case VK_OEM_MINUS: return "-";
        case VK_OEM_1: return ";";
        case VK_OEM_2: return "/";
        case VK_OEM_3: return "`";
        default: break;
        }
        return QString("VK_%1").arg(static_cast<int>(vk), 2, 16, QChar('0')).toUpper();
    }
};

static quint32 qtToVk(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return static_cast<quint32>(key);
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return static_cast<quint32>(key);
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        return static_cast<quint32>(key - Qt::Key_F1 + 0x70);
    switch (key) {
    case Qt::Key_Space: return VK_SPACE;
    case Qt::Key_Return: case Qt::Key_Enter: return VK_RETURN;
    case Qt::Key_Tab: return VK_TAB;
    case Qt::Key_Backspace: return VK_BACK;
    case Qt::Key_Up: return VK_UP;
    case Qt::Key_Down: return VK_DOWN;
    case Qt::Key_Left: return VK_LEFT;
    case Qt::Key_Right: return VK_RIGHT;
    default: return 0;
    }
}

// ---------------------------------------------------------------- widgets
class DragBar : public QWidget
{
public:
    explicit DragBar(QWidget *target, QWidget *parent = nullptr)
        : QWidget(parent), m_target(target)
    {
        setFixedHeight(58);
        setCursor(Qt::SizeAllCursor);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton)
            m_offset = event->globalPosition().toPoint() - m_target->pos();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (event->buttons() & Qt::LeftButton)
            m_target->move(event->globalPosition().toPoint() - m_offset);
    }

private:
    QWidget *m_target = nullptr;
    QPoint m_offset;
};

class KeyCapture : public QLineEdit
{
public:
    explicit KeyCapture(QWidget *parent = nullptr) : QLineEdit(parent)
    {
        setReadOnly(true);
        setAlignment(Qt::AlignCenter);
        setPlaceholderText(QString::fromUtf8("点击后按下组合键"));
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumHeight(38);
    }

    std::function<void()> onChanged;

    void setCombo(const KeyCombo &combo)
    {
        m_combo = combo;
        setText(combo.display());
    }

    KeyCombo combo() const { return m_combo; }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        QLineEdit::mousePressEvent(event);
        m_capturing = true;
        setText(QString::fromUtf8("按下键位..."));
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (!m_capturing) {
            QLineEdit::keyPressEvent(event);
            return;
        }

        const int key = event->key();
        if (key == Qt::Key_Escape) {
            m_combo = KeyCombo();
            setText(m_combo.display());
            m_capturing = false;
            if (onChanged) onChanged();
            return;
        }
        if (key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Shift
            || key == Qt::Key_Meta)
            return;

        quint32 vk = event->nativeVirtualKey();
        if (!vk)
            vk = qtToVk(key);
        if (!vk)
            return;

        KeyCombo combo;
        combo.vk = vk;
        combo.ctrl = event->modifiers().testFlag(Qt::ControlModifier);
        combo.alt = event->modifiers().testFlag(Qt::AltModifier);
        combo.shift = event->modifiers().testFlag(Qt::ShiftModifier);
        combo.win = event->modifiers().testFlag(Qt::MetaModifier);

        m_combo = combo;
        setText(combo.display());
        m_capturing = false;
        if (onChanged) onChanged();
    }

    void focusOutEvent(QFocusEvent *event) override
    {
        if (m_capturing) {
            m_capturing = false;
            setText(m_combo.display());
        }
        QLineEdit::focusOutEvent(event);
    }

private:
    KeyCombo m_combo;
    bool m_capturing = false;
};

// Build an ASCII-only VBScript string expression, even for paths with CJK chars.
static QString vbsLiteral(const QString &text)
{
    QString out = "\"";
    for (QChar ch : text) {
        const ushort code = ch.unicode();
        if (code < 128) {
            if (ch == QLatin1Char('"'))
                out += "\"\"";
            else
                out += ch;
        } else {
            out += QString("\" & ChrW(%1) & \"").arg(code);
        }
    }
    out += "\"";
    return out;
}

static QPushButton *makeButton(const QString &text, const QString &objectName)
{
    QPushButton *button = new QPushButton(text);
    button->setObjectName(objectName);
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(42);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

// ---------------------------------------------------------------- main panel
class Panel : public QWidget
{
public:
    Panel()
    {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowSystemMenuHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedSize(880, 648);
        buildUi();
        loadConfigToUi();
        refreshStatus();

        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this] { refreshStatus(); });
        m_timer->start(700);

        setupTray();
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        hide();
        if (!m_trayHintShown && m_tray) {
            m_tray->showMessage(QString::fromUtf8("Boss Key"),
                                QString::fromUtf8("已最小化到托盘，双击鱼图标可重新打开。"),
                                QSystemTrayIcon::Information, 3500);
            m_trayHintShown = true;
        }
        event->ignore();
    }

private:
    void buildUi()
    {
        m_root = new QFrame(this);
        m_root->setObjectName("root");
        m_root->setGeometry(12, 12, 856, 624);
        auto *shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(30);
        shadow->setColor(QColor(15, 42, 70, 52));
        shadow->setOffset(0, 8);
        m_root->setGraphicsEffect(shadow);

        m_root->setStyleSheet(QString::fromUtf8(R"(
            #root { background:#FFFFFF; border:1px solid #DCE5F0; border-radius:18px; }
            QLabel { color:#1E293B; }
            #title { font-size:20px; font-weight:700; }
            #subtitle { color:#64748B; font-size:12px; }
            #section { font-size:13px; font-weight:700; color:#0F172A; }
            #card { background:#F8FAFC; border:1px solid #E2E8F0; border-radius:12px; }
            #statusCard { background:qlineargradient(spread:pad, x1:0,y1:0,x2:1,y2:1,
                          stop:0 #EFF6FF, stop:1 #F0FDFA);
                          border:1px solid #DBEAFE; border-radius:14px; }
            #statusText { font-size:18px; font-weight:700; }
            #detail { color:#64748B; font-size:12px; }
            #autoState { color:#64748B; font-size:12px; }
            QPushButton { background:#FFFFFF; color:#334155; border:1px solid #CBD5E1;
                          border-radius:10px; padding:8px 14px; font-weight:600; }
            QPushButton:hover { background:#F1F5F9; }
            QPushButton:disabled { color:#94A3B8; background:#F8FAFC; border-color:#E2E8F0; }
            QPushButton#btnStart { background:#2563EB; color:#FFFFFF; border:none; }
            QPushButton#btnStart:hover { background:#1D4ED8; }
            QPushButton#btnStart:disabled { background:#E2E8F0; color:#94A3B8; border:none; }
            QPushButton#btnStop { background:#FEF2F2; color:#DC2626; border:1px solid #FECACA; }
            QPushButton#btnStop:hover { background:#FEE2E2; }
            QPushButton#btnStop:disabled { background:#F8FAFC; color:#94A3B8; border:1px solid #E2E8F0; }
            QPushButton#btnSave { background:#0D9488; color:#FFFFFF; border:none; }
            QPushButton#btnSave:hover { background:#0F766E; }
            QPushButton#btnDestroy { background:#DC2626; color:#FFFFFF; border:none; }
            QPushButton#btnDestroy:hover { background:#B91C1C; }
            QPushButton#btnModeSplit, QPushButton#btnModeSame {
                          text-align:left; padding-left:14px; }
            QPushButton#btnModeSplit:checked, QPushButton#btnModeSame:checked {
                          background:#EFF6FF; border:2px solid #3B82F6; color:#1D4ED8; }
            QLineEdit { background:#FFFFFF; border:1px solid #CBD5E1; border-radius:8px;
                        padding:7px 8px; font-family:Consolas; font-size:13px;
                        font-weight:700; color:#0F172A; }
            QLineEdit:focus { border:2px solid #3B82F6; padding:6px 7px; }
            #toast { color:#0F766E; font-size:12px; }
            #hint { color:#94A3B8; font-size:11px; }
            #minBtn, #closeBtn { border:none; font-size:17px; min-height:28px; max-height:28px;
                                 min-width:28px; max-width:28px; padding:0; border-radius:8px; }
            #closeBtn:hover { background:#FEE2E2; color:#DC2626; }
            #minBtn:hover { background:#E2E8F0; }
            QMenu { background:#FFFFFF; border:1px solid #E2E8F0; }
            QMenu::item { padding:6px 22px; }
            QMenu::item:selected { background:#EFF6FF; }
        )"));

        auto *layout = new QVBoxLayout(m_root);
        layout->setContentsMargins(22, 8, 22, 18);
        layout->setSpacing(11);

        // title bar
        auto *bar = new DragBar(this, m_root);
        auto *barLayout = new QHBoxLayout(bar);
        barLayout->setContentsMargins(0, 0, 0, 0);
        auto *icon = new QLabel;
        icon->setPixmap(QPixmap(":/fish.png").scaled(36, 36, Qt::KeepAspectRatio,
                                                     Qt::SmoothTransformation));
        auto *titles = new QVBoxLayout;
        auto *title = new QLabel(QString::fromUtf8("Boss Key · 老板键"));
        title->setObjectName("title");
        auto *subtitle = new QLabel(QString::fromUtf8("本地窗口隐身控制台  ·  配置由上位机统一管理"));
        subtitle->setObjectName("subtitle");
        titles->addWidget(title);
        titles->addWidget(subtitle);
        barLayout->addWidget(icon);
        barLayout->addSpacing(8);
        barLayout->addLayout(titles);
        barLayout->addStretch();

        auto *minBtn = new QPushButton("−");
        minBtn->setObjectName("minBtn");
        minBtn->setFocusPolicy(Qt::NoFocus);
        auto *closeBtn = new QPushButton("×");
        closeBtn->setObjectName("closeBtn");
        closeBtn->setFocusPolicy(Qt::NoFocus);
        connect(minBtn, &QPushButton::clicked, this, [this] { showMinimized(); });
        connect(closeBtn, &QPushButton::clicked, this, [this] { close(); });
        barLayout->addWidget(minBtn);
        barLayout->addWidget(closeBtn);
        layout->addWidget(bar);

        // status card
        auto *statusCard = new QFrame;
        statusCard->setObjectName("statusCard");
        auto *statusLayout = new QHBoxLayout(statusCard);
        statusLayout->setContentsMargins(18, 12, 18, 12);
        m_statusDot = new QLabel("●");
        m_statusDot->setStyleSheet("color:#94A3B8; font-size:22px;");
        auto *statusTexts = new QVBoxLayout;
        m_statusText = new QLabel(QString::fromUtf8("已停止"));
        m_statusText->setObjectName("statusText");
        m_detail = new QLabel(QString::fromUtf8("尚未运行"));
        m_detail->setObjectName("detail");
        statusTexts->addWidget(m_statusText);
        statusTexts->addWidget(m_detail);
        statusLayout->addWidget(m_statusDot);
        statusLayout->addSpacing(10);
        statusLayout->addLayout(statusTexts);
        statusLayout->addStretch();
        layout->addWidget(statusCard);

        // two control cards side by side
        auto *controlRow = new QHBoxLayout;
        controlRow->setSpacing(11);

        auto *processCard = new QFrame;
        processCard->setObjectName("card");
        auto *processLayout = new QVBoxLayout(processCard);
        processLayout->setContentsMargins(14, 10, 14, 12);
        auto *processTitle = new QLabel(QString::fromUtf8("进程控制"));
        processTitle->setObjectName("section");
        auto *processButtons = new QHBoxLayout;
        m_btnStart = makeButton(QString::fromUtf8("▶  启动老板键"), "btnStart");
        m_btnStop = makeButton(QString::fromUtf8("■  停止老板键"), "btnStop");
        processButtons->addWidget(m_btnStart);
        processButtons->addWidget(m_btnStop);
        processLayout->addWidget(processTitle);
        processLayout->addLayout(processButtons);
        controlRow->addWidget(processCard);

        auto *autoCard = new QFrame;
        autoCard->setObjectName("card");
        auto *autoLayout = new QVBoxLayout(autoCard);
        autoLayout->setContentsMargins(14, 10, 14, 12);
        auto *autoTitle = new QLabel(QString::fromUtf8("开机自动运行老板键脚本"));
        autoTitle->setObjectName("section");
        auto *autoButtons = new QHBoxLayout;
        m_btnEnableAuto = makeButton(QString::fromUtf8("开启开机自启"), "btnEnableAuto");
        m_btnDisableAuto = makeButton(QString::fromUtf8("关闭开机自启"), "btnDisableAuto");
        autoButtons->addWidget(m_btnEnableAuto);
        autoButtons->addWidget(m_btnDisableAuto);
        m_autoState = new QLabel(QString::fromUtf8("未开启开机自启"));
        m_autoState->setObjectName("autoState");
        autoLayout->addWidget(autoTitle);
        autoLayout->addLayout(autoButtons);
        autoLayout->addWidget(m_autoState);
        controlRow->addWidget(autoCard);
        layout->addLayout(controlRow);

        // mode card
        auto *modeCard = new QFrame;
        modeCard->setObjectName("card");
        auto *modeLayout = new QVBoxLayout(modeCard);
        modeLayout->setContentsMargins(14, 10, 14, 12);
        auto *modeTitle = new QLabel(QString::fromUtf8("工作模式"));
        modeTitle->setObjectName("section");
        auto *modeButtons = new QHBoxLayout;
        m_btnModeSplit = new QPushButton(QString::fromUtf8("独立键位\n隐藏多个窗口 · 用独立键恢复全部"));
        m_btnModeSplit->setObjectName("btnModeSplit");
        m_btnModeSame = new QPushButton(QString::fromUtf8("同键切换\n隐藏单个窗口 · 再按一次恢复"));
        m_btnModeSame->setObjectName("btnModeSame");
        for (QPushButton *button : {m_btnModeSplit, m_btnModeSame}) {
            button->setCheckable(true);
            button->setAutoExclusive(true);
            button->setCursor(Qt::PointingHandCursor);
            button->setMinimumHeight(56);
            button->setFocusPolicy(Qt::NoFocus);
        }
        modeButtons->addWidget(m_btnModeSplit);
        modeButtons->addWidget(m_btnModeSame);
        modeLayout->addWidget(modeTitle);
        modeLayout->addLayout(modeButtons);
        layout->addWidget(modeCard);

        // key settings card
        auto *keyCard = new QFrame;
        keyCard->setObjectName("card");
        auto *keyLayout = new QVBoxLayout(keyCard);
        keyLayout->setContentsMargins(14, 10, 14, 12);
        auto *keyTitle = new QLabel(QString::fromUtf8("键位设置（点击输入框后直接按键，Esc 清除）"));
        keyTitle->setObjectName("section");
        auto *form = new QFormLayout;
        form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        form->setHorizontalSpacing(12);
        form->setVerticalSpacing(6);

        m_hideEdit = new KeyCapture;
        m_restoreEdit = new KeyCapture;
        m_quitEdit = new KeyCapture;

        form->addRow(QString::fromUtf8("隐藏 / 切换键"), m_hideEdit);
        form->addRow(QString::fromUtf8("恢复全部键"), m_restoreEdit);
        form->addRow(QString::fromUtf8("退出键"), m_quitEdit);
        keyLayout->addWidget(keyTitle);
        keyLayout->addLayout(form);
        layout->addWidget(keyCard);

        // bottom bar
        m_toast = new QLabel(QString::fromUtf8("提示：点击键位框后直接按下组合键，按 Esc 可清除。"));
        m_toast->setObjectName("toast");
        m_btnLog = makeButton(QString::fromUtf8("打开日志"), "btnLog");
        m_btnSave = makeButton(QString::fromUtf8("保存并应用"), "btnSave");
        m_btnDestroy = makeButton(QString::fromUtf8("💥 自我毁灭"), "btnDestroy");
        auto *bottom = new QHBoxLayout;
        bottom->addWidget(m_toast, 1);
        bottom->addWidget(m_btnLog);
        bottom->addWidget(m_btnSave);
        bottom->addWidget(m_btnDestroy);
        layout->addLayout(bottom);

        connect(m_btnStart, &QPushButton::clicked, this, [this] { startBoss(); });
        connect(m_btnStop, &QPushButton::clicked, this, [this] { stopBoss(); });
        connect(m_btnEnableAuto, &QPushButton::clicked, this, [this] { setAutoStart(true); });
        connect(m_btnDisableAuto, &QPushButton::clicked, this, [this] { setAutoStart(false); });
        connect(m_btnSave, &QPushButton::clicked, this, [this] { applySettings(); });
        connect(m_btnLog, &QPushButton::clicked, this, [this] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(logPath()));
        });
        connect(m_btnDestroy, &QPushButton::clicked, this, [this] { selfDestruct(); });
        connect(m_btnModeSplit, &QPushButton::clicked, this, [this] { updateModeUi(); });
        connect(m_btnModeSame, &QPushButton::clicked, this, [this] { updateModeUi(); });
        m_hideEdit->onChanged = [this] {
            if (m_btnModeSame->isChecked())
                m_restoreEdit->setCombo(m_hideEdit->combo());
        };
    }

    void setupTray()
    {
        m_tray = new QSystemTrayIcon(QIcon(":/fish.png"), this);
        auto *menu = new QMenu;
        menu->addAction(QString::fromUtf8("显示 / 隐藏窗口"), this, [this] {
            setVisible(!isVisible());
            if (isVisible()) { raise(); activateWindow(); }
        });
        menu->addAction(QString::fromUtf8("启动老板键"), this, [this] { startBoss(); });
        menu->addAction(QString::fromUtf8("停止老板键"), this, [this] { stopBoss(); });
        menu->addSeparator();
        menu->addAction(QString::fromUtf8("退出上位机"), this, [] { qApp->quit(); });
        m_tray->setContextMenu(menu);
        connect(m_tray, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    if (reason == QSystemTrayIcon::DoubleClick) {
                        show();
                        raise();
                        activateWindow();
                    }
                });
        m_tray->show();
    }

    void loadConfigToUi()
    {
        const QJsonObject cfg = readJson(configPath());
        const QString mode = cfg.value("mode").toString("split");
        const bool same = (mode == "same");
        m_btnModeSame->setChecked(same);
        m_btnModeSplit->setChecked(!same);

        KeyCombo defaultHide;
        defaultHide.vk = 0x57;
        defaultHide.alt = true;

        KeyCombo defaultRestore;
        defaultRestore.vk = 0x45;
        defaultRestore.alt = true;

        KeyCombo defaultQuit;
        defaultQuit.vk = 0x51;
        defaultQuit.alt = true;
        defaultQuit.ctrl = true;

        m_hideEdit->setCombo(KeyCombo::fromJson(cfg.value("hide").toObject(), defaultHide));
        m_restoreEdit->setCombo(KeyCombo::fromJson(cfg.value("restore").toObject(), defaultRestore));
        m_quitEdit->setCombo(KeyCombo::fromJson(cfg.value("quit").toObject(), defaultQuit));
        updateModeUi();
    }

    void updateModeUi()
    {
        const bool same = m_btnModeSame->isChecked();
        m_restoreEdit->setEnabled(!same);
        if (same)
            m_restoreEdit->setCombo(m_hideEdit->combo());
    }

    bool saveConfig()
    {
        const bool same = m_btnModeSame->isChecked();
        const KeyCombo hide = m_hideEdit->combo();
        const KeyCombo restore = m_restoreEdit->combo();
        const KeyCombo quit = m_quitEdit->combo();

        if (!hide.vk || !quit.vk || (!same && !restore.vk)) {
            toast(QString::fromUtf8("请先设置好所有键位"));
            return false;
        }
        if (!same && hide.sameAs(restore)) {
            toast(QString::fromUtf8("独立键位模式下，隐藏键与恢复键不能相同"));
            return false;
        }
        if (hide.sameAs(quit) || (!same && restore.sameAs(quit))) {
            toast(QString::fromUtf8("退出键不能与其他键位相同"));
            return false;
        }

        QJsonObject root;
        root["mode"] = same ? "same" : "split";
        root["hide"] = hide.toJson();
        root["restore"] = same ? hide.toJson() : restore.toJson();
        root["quit"] = quit.toJson();

        QFile file(configPath());
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        return true;
    }

    void applySettings()
    {
        if (!saveConfig()) {
            toast(QString::fromUtf8("设置未保存，请检查键位配置"));
            return;
        }
        if (currentPid() > 0) {
            stopBoss();
            QThread::msleep(250);
            startBoss();
            toast(QString::fromUtf8("设置已保存，老板键已按新配置重启"));
        } else {
            toast(QString::fromUtf8("键位设置已保存，下次启动生效"));
        }
        refreshStatus();
    }

    void startBoss()
    {
        if (currentPid() > 0) {
            toast(QString::fromUtf8("老板键已经在运行"));
            return;
        }
        if (!QFile::exists(startVbsPath())) {
            toast(QString::fromUtf8("找不到启动脚本：启动老板键.vbs"));
            return;
        }
        QProcess::startDetached("wscript.exe", QStringList() << startVbsPath(), appDir());

        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 3000 && currentPid() == 0) {
            QCoreApplication::processEvents();
            QThread::msleep(60);
        }
        toast(currentPid() > 0 ? QString::fromUtf8("老板键已启动，按设置的热键试试")
                               : QString::fromUtf8("启动失败，请查看 boss_key.log"));
        refreshStatus();
    }

    void stopBoss()
    {
        const int pid = currentPid();
        if (pid <= 0) {
            toast(QString::fromUtf8("老板键当前未运行"));
            refreshStatus();
            return;
        }

        QFile command(cmdPath());
        if (command.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            command.write("quit\n");
            command.close();
        }

        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 3000 && isPidAlive(pid)) {
            QCoreApplication::processEvents();
            QThread::msleep(60);
        }
        if (isPidAlive(pid)) {
            QProcess::execute("taskkill", QStringList() << "/PID" << QString::number(pid) << "/F");
            toast(QString::fromUtf8("已强制结束进程（已隐藏的窗口可能无法自动恢复）"));
        } else {
            toast(QString::fromUtf8("已停止老板键，窗口已恢复"));
        }
        refreshStatus();
    }

    void setAutoStart(bool enable)
    {
        if (enable) {
            toast(enableAutoStart() ? QString::fromUtf8("已开启开机自启")
                                    : QString::fromUtf8("设置失败，请确认启动脚本存在"));
        } else {
            const bool removed = QFile::exists(shortcutPath()) && QFile::remove(shortcutPath());
            toast(removed ? QString::fromUtf8("已关闭开机自启")
                          : QString::fromUtf8("当前未开启开机自启"));
        }
        refreshStatus();
    }

    void selfDestruct()
    {
        const QString target = appDir();
        if (!QFile::exists(target + "/boss_key.py") || !QFile::exists(target + "/BossKeyPanel.exe")) {
            toast(QString::fromUtf8("未找到老板键工程核心文件，已取消"));
            return;
        }

        QMessageBox warning(this);
        warning.setIcon(QMessageBox::Warning);
        warning.setWindowTitle(QString::fromUtf8("危险操作 · 自我毁灭"));
        warning.setText(QString::fromUtf8("即将永久删除整个老板键工程目录：\n%1")
                            .arg(target));
        warning.setInformativeText(QString::fromUtf8(
            "包括上位机、脚本、配置、日志和全部源码。此操作不可恢复！"));
        warning.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        warning.setDefaultButton(QMessageBox::No);
        if (warning.exec() != QMessageBox::Yes)
            return;

        bool ok = false;
        const QString typed = QInputDialog::getText(
            this, QString::fromUtf8("最终确认"),
            QString::fromUtf8("请输入「删除工程」以确认永久删除："),
            QLineEdit::Normal, QString(), &ok);
        if (!ok || typed.trimmed() != QString::fromUtf8("删除工程")) {
            toast(QString::fromUtf8("已取消自我毁灭"));
            return;
        }

        if (currentPid() > 0)
            stopBoss();                 // 先停止脚本并恢复已隐藏窗口
        QFile::remove(shortcutPath());  // 清掉开机自启快捷方式

        // 主程序退出后由临时脚本删除整个目录（Windows 不允许删除正在运行的 exe）
        const QString cleanup = QDir::tempPath() + "/bosskey_self_destruct.vbs";
        const QString folder = vbsLiteral(target);
        const QString body =
            "WScript.Sleep 2000\n"
            "Set fso = CreateObject(\"Scripting.FileSystemObject\")\n"
            "On Error Resume Next\n"
            "For i = 1 To 10\n"
            "  fso.DeleteFolder " + folder + ", True\n"
            "  If Not fso.FolderExists(" + folder + ") Then Exit For\n"
            "  WScript.Sleep 500\n"
            "Next\n"
            "fso.DeleteFile WScript.ScriptFullName, True\n";
        QFile script(cleanup);
        if (script.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            script.write(body.toUtf8());
            script.close();
            QProcess::startDetached("wscript.exe", QStringList() << cleanup);
        }
        qApp->quit();
    }

    void refreshStatus()
    {
        const int pid = currentPid();
        const QJsonObject status = readJson(statusPath());
        const int hidden = status.value("hidden").toInt(0);
        const QString mode = status.value("mode").toString();

        if (pid > 0) {
            m_statusDot->setStyleSheet("color:#22C55E; font-size:22px;");
            m_statusText->setText(QString::fromUtf8("运行中"));
            const QString modeLabel = mode == "same" ? QString::fromUtf8("同键切换")
                                                     : QString::fromUtf8("独立键位");
            m_detail->setText(QString::fromUtf8("PID %1  ·  已隐藏 %2 个窗口  ·  模式：%3")
                                  .arg(pid).arg(hidden).arg(modeLabel));
        } else {
            m_statusDot->setStyleSheet("color:#94A3B8; font-size:22px;");
            m_statusText->setText(QString::fromUtf8("已停止"));
            m_detail->setText(QString::fromUtf8("尚未运行 · 设置好键位后点击「启动老板键」"));
        }

        m_btnStart->setEnabled(pid <= 0);
        m_btnStop->setEnabled(pid > 0);

        const bool autoEnabled = QFile::exists(shortcutPath());
        m_btnEnableAuto->setEnabled(!autoEnabled);
        m_btnDisableAuto->setEnabled(autoEnabled);
        m_autoState->setText(autoEnabled ? QString::fromUtf8("已开启 · 下次登录自动运行老板键脚本")
                                         : QString::fromUtf8("未开启开机自启"));
    }

    void toast(const QString &message)
    {
        m_toast->setText(message);
        QTimer::singleShot(4000, this, [this] {
            m_toast->setText(QString::fromUtf8("提示：点击键位框后直接按下组合键，按 Esc 可清除。"));
        });
    }

    QFrame *m_root = nullptr;
    QLabel *m_statusDot = nullptr;
    QLabel *m_statusText = nullptr;
    QLabel *m_detail = nullptr;
    QLabel *m_autoState = nullptr;
    QLabel *m_toast = nullptr;
    QPushButton *m_btnStart = nullptr;
    QPushButton *m_btnStop = nullptr;
    QPushButton *m_btnEnableAuto = nullptr;
    QPushButton *m_btnDisableAuto = nullptr;
    QPushButton *m_btnModeSplit = nullptr;
    QPushButton *m_btnModeSame = nullptr;
    QPushButton *m_btnSave = nullptr;
    QPushButton *m_btnLog = nullptr;
    QPushButton *m_btnDestroy = nullptr;
    KeyCapture *m_hideEdit = nullptr;
    KeyCapture *m_restoreEdit = nullptr;
    KeyCapture *m_quitEdit = nullptr;
    QSystemTrayIcon *m_tray = nullptr;
    QTimer *m_timer = nullptr;
    bool m_trayHintShown = false;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("BossKeyPanel");
    app.setFont(QFont("Microsoft YaHei UI", 9));

    Panel panel;
    panel.show();
    return app.exec();
}
