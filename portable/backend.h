#pragma once

#include <QAbstractNativeEventFilter>
#include <QMetaObject>
#include <QObject>
#include <QStringList>

#include <memory>

class QMimeData;

#ifdef Q_OS_MACOS
#include <Carbon/Carbon.h>
#endif

class PortableBackend : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QString hotkey READ hotkey NOTIFY hotkeyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool globalHotkeyAvailable READ globalHotkeyAvailable
               NOTIFY hotkeyChanged)

public:
    explicit PortableBackend(QObject *parent = nullptr);
    ~PortableBackend() override;

    QString hotkey() const { return m_hotkey; }
    QString status() const { return m_status; }
    bool globalHotkeyAvailable() const { return m_globalHotkeyAvailable; }
    QStringList hotkeyOptions() const;

    Q_INVOKABLE QString correctText(const QString &text) const;
    Q_INVOKABLE bool setHotkey(int index);
    Q_INVOKABLE void correctSelectionFromActiveApp();

    bool nativeEventFilter(const QByteArray &eventType, void *message,
                           qintptr *result) override;

signals:
    void hotkeyChanged();
    void statusChanged();

private:
    bool registerAvailableHotkey(const QString &preferred);
    bool registerNativeHotkey(const QString &shortcut);
    void unregisterNativeHotkey();
    void setStatus(const QString &status);
    void sendCopyShortcut();
    void sendPasteShortcut();
    void handleNativeHotkey();
    void restoreSavedClipboard();

    QString m_hotkey;
    QString m_status;
    bool m_globalHotkeyAvailable = false;
    bool m_waitingForSelection = false;
    bool m_copyObserved = false;
    QMetaObject::Connection m_clipboardWatch;
    QString m_expectedClipboardText;
    std::unique_ptr<QMimeData> m_savedClipboard;
#ifdef Q_OS_WIN
    void *m_foregroundWindow = nullptr;
#endif
#ifdef Q_OS_MACOS
    ProcessSerialNumber m_frontProcess{};
    bool m_frontProcessValid = false;
    EventHotKeyRef m_nativeHotkey = nullptr;
    EventHandlerRef m_nativeEventHandler = nullptr;
    EventHandlerUPP m_nativeEventHandlerUpp = nullptr;
#else
    void *m_nativeHotkey = nullptr;
    void *m_nativeEventHandler = nullptr;
    void *m_nativeEventHandlerUpp = nullptr;
#endif
    bool sameForegroundApp() const;
};
