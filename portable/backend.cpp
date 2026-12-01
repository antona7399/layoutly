#include "backend.h"

#include "corrector.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QSettings>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef Q_OS_MACOS
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#endif

namespace {

constexpr int windowsHotkeyId = 0xAE01;

QStringList supportedHotkeys() {
    return {
        QStringLiteral("Ctrl+Shift+Space"),
        QStringLiteral("Ctrl+Alt+Space"),
        QStringLiteral("Alt+Shift+Space"),
    };
}

#ifdef Q_OS_MACOS
OSStatus handleCarbonHotkey(EventHandlerCallRef, EventRef event, void *userData) {
    EventHotKeyID identifier{};
    if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID,
                          nullptr, sizeof(identifier), nullptr, &identifier) ==
            noErr &&
        identifier.id == windowsHotkeyId) {
        static_cast<PortableBackend *>(userData)->correctSelectionFromActiveApp();
    }
    return noErr;
}

void postMacKey(CGKeyCode key, CGEventFlags modifiers) {
    CGEventRef down = CGEventCreateKeyboardEvent(nullptr, key, true);
    CGEventRef up = CGEventCreateKeyboardEvent(nullptr, key, false);
    if (!down || !up) {
        if (down)
            CFRelease(down);
        if (up)
            CFRelease(up);
        return;
    }
    CGEventSetFlags(down, modifiers);
    CGEventSetFlags(up, modifiers);
    CGEventPost(kCGHIDEventTap, down);
    CGEventPost(kCGHIDEventTap, up);
    CFRelease(down);
    CFRelease(up);
}
#endif

}

PortableBackend::PortableBackend(QObject *parent) : QObject(parent) {
    QSettings settings;
    const auto preferred = settings.value(
        QStringLiteral("globalHotkey"),
        QStringLiteral("Ctrl+Shift+Space")).toString();

#ifdef Q_OS_WIN
    qApp->installNativeEventFilter(this);
#endif

#ifdef Q_OS_MACOS
    const EventTypeSpec eventType{ kEventClassKeyboard, kEventHotKeyPressed };
    auto handlerUpp = NewEventHandlerUPP(handleCarbonHotkey);
    EventHandlerRef handler = nullptr;
    if (InstallEventHandler(GetApplicationEventTarget(), handlerUpp, 1, &eventType,
                            this, &handler) == noErr) {
        m_nativeEventHandler = handler;
        m_nativeEventHandlerUpp = handlerUpp;
    } else {
        DisposeEventHandlerUPP(handlerUpp);
    }
#endif

    registerAvailableHotkey(preferred);
}

PortableBackend::~PortableBackend() {
    unregisterNativeHotkey();
#ifdef Q_OS_WIN
    qApp->removeNativeEventFilter(this);
#endif
#ifdef Q_OS_MACOS
    if (m_nativeEventHandler)
        RemoveEventHandler(m_nativeEventHandler);
    if (m_nativeEventHandlerUpp)
        DisposeEventHandlerUPP(m_nativeEventHandlerUpp);
#endif
}

QStringList PortableBackend::hotkeyOptions() const {
    return supportedHotkeys();
}

QString PortableBackend::correctText(const QString &text) const {
    return autoedit::correctText(text);
}

bool PortableBackend::registerAvailableHotkey(const QString &preferred) {
    unregisterNativeHotkey();
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    m_hotkey = preferred;
    m_globalHotkeyAvailable = false;
    emit hotkeyChanged();
    setStatus(tr("Глобальная комбинация этой сборки поддерживается в Windows и "
                 "macOS. В Linux используйте интеграцию Fcitx5/IBus."));
    return false;
#else
    QStringList options = supportedHotkeys();
    const int preferredIndex = options.indexOf(preferred);
    if (preferredIndex >= 0)
        options.prepend(options.takeAt(preferredIndex));

    for (const auto &option : options) {
        if (!registerNativeHotkey(option))
            continue;
        const bool changed = m_hotkey != option ||
                             !m_globalHotkeyAvailable;
        m_hotkey = option;
        m_globalHotkeyAvailable = true;
        QSettings().setValue(QStringLiteral("globalHotkey"), m_hotkey);
        QString message = preferred != option
            ? tr("Комбинация занята. AutoEdit переключился на %1.")
                  .arg(option)
            : tr("Глобальная комбинация активна: %1").arg(option);
#ifdef Q_OS_MACOS
        if (!AXIsProcessTrusted())
            message += tr(" Разрешите AutoEdit управлять компьютером в "
                          "Системных настройках → Конфиденциальность и безопасность.");
#endif
        setStatus(message);
        if (changed)
            emit hotkeyChanged();
        return true;
    }

    m_globalHotkeyAvailable = false;
    m_hotkey = preferred;
    emit hotkeyChanged();
#ifdef Q_OS_MACOS
    setStatus(tr("Свободных комбинаций нет или отсутствует разрешение "
                 "Accessibility для AutoEdit."));
#else
    setStatus(tr("Все комбинации заняты. Закройте конфликтующее приложение "
                 "или выберите другой вариант."));
#endif
    return false;
#endif
}

bool PortableBackend::registerNativeHotkey(const QString &shortcut) {
#ifdef Q_OS_WIN
    UINT modifiers = MOD_NOREPEAT;
    if (shortcut.startsWith(QStringLiteral("Ctrl+")))
        modifiers |= MOD_CONTROL;
    if (shortcut.contains(QStringLiteral("Alt+")))
        modifiers |= MOD_ALT;
    if (shortcut.contains(QStringLiteral("Shift+")))
        modifiers |= MOD_SHIFT;
    if (RegisterHotKey(nullptr, windowsHotkeyId, modifiers, VK_SPACE)) {
        m_nativeHotkey = reinterpret_cast<void *>(1);
        return true;
    }
    return false;
#elif defined(Q_OS_MACOS)
    if (!m_nativeEventHandler)
        return false;
    EventHotKeyRef hotkey = nullptr;
    EventHotKeyID identifier{ 0x4155544F, windowsHotkeyId };
    EventModifiers modifiers = 0;
    if (shortcut.startsWith(QStringLiteral("Ctrl+")))
        modifiers |= controlKey;
    if (shortcut.contains(QStringLiteral("Alt+")))
        modifiers |= optionKey;
    if (shortcut.contains(QStringLiteral("Shift+")))
        modifiers |= shiftKey;
    if (RegisterEventHotKey(kVK_Space, modifiers, identifier,
                            GetApplicationEventTarget(), 0, &hotkey) == noErr) {
        m_nativeHotkey = hotkey;
        return true;
    }
    return false;
#else
    Q_UNUSED(shortcut);
    return false;
#endif
}

void PortableBackend::unregisterNativeHotkey() {
#ifdef Q_OS_WIN
    if (m_nativeHotkey)
        UnregisterHotKey(nullptr, windowsHotkeyId);
#elif defined(Q_OS_MACOS)
    if (m_nativeHotkey)
        UnregisterEventHotKey(m_nativeHotkey);
#endif
    m_nativeHotkey = nullptr;
    m_globalHotkeyAvailable = false;
}

void PortableBackend::setStatus(const QString &status) {
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

bool PortableBackend::setHotkey(int index) {
    const auto options = supportedHotkeys();
    if (index < 0 || index >= options.size()) {
        setStatus(tr("Выбрана неизвестная комбинация клавиш."));
        return false;
    }
    return registerAvailableHotkey(options[index]);
}

void PortableBackend::correctSelectionFromActiveApp() {
    if (m_waitingForSelection) {
        setStatus(tr("AutoEdit уже обрабатывает выделенный текст."));
        return;
    }

#ifdef Q_OS_WIN
    m_foregroundWindow = GetForegroundWindow();
    if (!m_foregroundWindow) {
        setStatus(tr("Не удалось определить активное окно."));
        return;
    }
#elif defined(Q_OS_MACOS)
    if (!AXIsProcessTrusted()) {
        setStatus(tr("Разрешите AutoEdit управлять компьютером в Системных "
                     "настройках → Конфиденциальность и безопасность."));
        return;
    }
    m_frontProcessValid = GetFrontProcess(&m_frontProcess) == noErr;
    if (!m_frontProcessValid) {
        setStatus(tr("Не удалось определить активное приложение."));
        return;
    }
#endif

    auto *clipboard = QApplication::clipboard();
    m_savedClipboard = std::make_unique<QMimeData>();
    if (const auto *current = clipboard->mimeData()) {
        for (const auto &format : current->formats())
            m_savedClipboard->setData(format, current->data(format));
        if (current->hasText())
            m_savedClipboard->setText(current->text());
    }

    m_waitingForSelection = true;
    m_copyObserved = false;
    m_clipboardWatch = connect(
        clipboard, &QClipboard::dataChanged, this,
        [this] { m_copyObserved = true; });
    setStatus(tr("Копирую выделенный текст…"));
    sendCopyShortcut();
    QTimer::singleShot(250, this, [this, clipboard] {
        disconnect(m_clipboardWatch);
        m_clipboardWatch = {};
        if (!sameForegroundApp()) {
            restoreSavedClipboard();
            m_waitingForSelection = false;
            setStatus(tr("Активное приложение сменилось; вставка отменена."));
            return;
        }
        const QString selected = clipboard->text();
        if (!m_copyObserved || selected.isEmpty()) {
            restoreSavedClipboard();
            m_waitingForSelection = false;
            setStatus(tr("Перед нажатием комбинации выделите текст в другом приложении."));
            return;
        }

        const QString corrected = autoedit::correctText(selected);
        if (corrected == selected) {
            restoreSavedClipboard();
            m_waitingForSelection = false;
            setStatus(tr("Не найдено распознаваемой ошибки русской/английской раскладки."));
            return;
        }

        m_expectedClipboardText = corrected;
        clipboard->setText(corrected);
        sendPasteShortcut();
        setStatus(tr("Текст исправлен. Буфер обмена скоро будет восстановлен."));
        QTimer::singleShot(700, this, [this, clipboard] {
            if (clipboard->text() == m_expectedClipboardText)
                restoreSavedClipboard();
            else
                m_savedClipboard.reset();
            m_expectedClipboardText.clear();
            m_waitingForSelection = false;
        });
    });
}

bool PortableBackend::sameForegroundApp() const {
#ifdef Q_OS_WIN
    return GetForegroundWindow() == static_cast<HWND>(m_foregroundWindow);
#elif defined(Q_OS_MACOS)
    if (!m_frontProcessValid)
        return false;
    ProcessSerialNumber current{};
    Boolean same = false;
    return GetFrontProcess(&current) == noErr &&
           SameProcess(&m_frontProcess, &current, &same) == noErr && same;
#else
    return true;
#endif
}

void PortableBackend::restoreSavedClipboard() {
    disconnect(m_clipboardWatch);
    m_clipboardWatch = {};
    if (!m_savedClipboard)
        return;
    QApplication::clipboard()->setMimeData(m_savedClipboard.release());
}

bool PortableBackend::nativeEventFilter(const QByteArray &eventType, void *message,
                                        qintptr *result) {
#ifdef Q_OS_WIN
    Q_UNUSED(eventType);
    Q_UNUSED(result);
    const auto *nativeMessage = static_cast<MSG *>(message);
    if (nativeMessage && nativeMessage->message == WM_HOTKEY &&
        nativeMessage->wParam == windowsHotkeyId) {
        handleNativeHotkey();
        return true;
    }
#else
    Q_UNUSED(eventType);
    Q_UNUSED(message);
    Q_UNUSED(result);
#endif
    return false;
}

void PortableBackend::sendCopyShortcut() {
#ifdef Q_OS_WIN
    INPUT events[4]{};
    events[0].type = INPUT_KEYBOARD;
    events[0].ki.wVk = VK_CONTROL;
    events[1].type = INPUT_KEYBOARD;
    events[1].ki.wVk = 'C';
    events[2] = events[1];
    events[2].ki.dwFlags = KEYEVENTF_KEYUP;
    events[3] = events[0];
    events[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, events, sizeof(INPUT));
#elif defined(Q_OS_MACOS)
    postMacKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
#endif
}

void PortableBackend::sendPasteShortcut() {
#ifdef Q_OS_WIN
    INPUT events[4]{};
    events[0].type = INPUT_KEYBOARD;
    events[0].ki.wVk = VK_CONTROL;
    events[1].type = INPUT_KEYBOARD;
    events[1].ki.wVk = 'V';
    events[2] = events[1];
    events[2].ki.dwFlags = KEYEVENTF_KEYUP;
    events[3] = events[0];
    events[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, events, sizeof(INPUT));
#elif defined(Q_OS_MACOS)
    postMacKey(kVK_ANSI_V, kCGEventFlagMaskCommand);
#endif
}

void PortableBackend::handleNativeHotkey() {
    correctSelectionFromActiveApp();
}
