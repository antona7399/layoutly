#include "backend.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSettings>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QWidget>

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(PortableBackend *backend) : backend_(backend) {
        setWindowTitle(tr("AutoEdit"));
        resize(560, 460);

        auto *central = new QWidget(this);
        auto *layout = new QVBoxLayout(central);
        auto *description = new QLabel(
            tr("Выделите текст в другом приложении и нажмите комбинацию, "
               "чтобы исправить ошибки русской/английской раскладки. Текст "
               "временно копируется; прежнее содержимое буфера восстанавливается."),
            central);
        description->setWordWrap(true);
        layout->addWidget(description);

        auto *hotkeyLabel = new QLabel(tr("Глобальная комбинация клавиш"), central);
        layout->addWidget(hotkeyLabel);
        hotkey_ = new QComboBox(central);
        hotkey_->addItems(backend_->hotkeyOptions());
        hotkey_->setCurrentText(backend_->hotkey());
        layout->addWidget(hotkey_);
        connect(hotkey_, &QComboBox::currentIndexChanged, this, [this](int index) {
            backend_->setHotkey(index);
            syncHotkey();
        });

        auto *editorLabel = new QLabel(
            tr("Попробуйте здесь: выделите слово или оставьте весь текст:"), central);
        layout->addWidget(editorLabel);
        editor_ = new QPlainTextEdit(central);
        editor_->setPlainText(QStringLiteral("ghbdtn, мир!"));
        layout->addWidget(editor_, 1);

        auto *correctButton = new QPushButton(tr("Исправить выделенный текст"), central);
        layout->addWidget(correctButton);
        connect(correctButton, &QPushButton::clicked, this, [this] {
            auto cursor = editor_->textCursor();
            if (!cursor.hasSelection()) {
                cursor.select(QTextCursor::Document);
            }
            const auto original = cursor.selectedText();
            const auto corrected = backend_->correctText(original);
            if (corrected != original) {
                cursor.insertText(corrected);
                backendStatus(tr("Текст исправлен."));
            } else {
                backendStatus(tr("Не найдено распознаваемой ошибки раскладки."));
            }
        });

        status_ = new QLabel(backend_->status(), central);
        status_->setWordWrap(true);
        layout->addWidget(status_);
        setCentralWidget(central);

        connect(backend_, &PortableBackend::statusChanged, this, [this] {
            status_->setText(backend_->status());
        });
        connect(backend_, &PortableBackend::hotkeyChanged, this,
                [this] { syncHotkey(); });
        if (!backend_->globalHotkeyAvailable())
            status_->setText(backend_->status());
    }

    void setTrayIcon(QSystemTrayIcon *trayIcon) {
        trayIcon_ = trayIcon;
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        if (trayIcon_ && trayIcon_->isVisible()) {
            hide();
            event->ignore();
            backendStatus(tr("AutoEdit продолжает работать в системном трее."));
            return;
        }
        QMainWindow::closeEvent(event);
    }

private:
    void syncHotkey() {
        const QSignalBlocker blocker(hotkey_);
        hotkey_->setCurrentText(backend_->hotkey());
        status_->setText(backend_->status());
    }

    void backendStatus(const QString &message) {
        status_->setText(message);
    }

    PortableBackend *backend_;
    QComboBox *hotkey_ = nullptr;
    QPlainTextEdit *editor_ = nullptr;
    QLabel *status_ = nullptr;
    QSystemTrayIcon *trayIcon_ = nullptr;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("AutoEdit"));
    app.setOrganizationName(QStringLiteral("AutoEdit"));
    app.setQuitOnLastWindowClosed(!QSystemTrayIcon::isSystemTrayAvailable());

    PortableBackend backend;
    MainWindow window(&backend);
    QSystemTrayIcon tray(app.style()->standardIcon(QStyle::SP_ComputerIcon), &app);
    tray.setToolTip(QStringLiteral("AutoEdit"));
    auto *menu = new QMenu;
    QAction *openAction = menu->addAction(QObject::tr("Открыть AutoEdit"));
    QAction *quitAction = menu->addAction(QObject::tr("Выход"));
    QObject::connect(openAction, &QAction::triggered, &window, [&window] {
        window.show();
        window.raise();
        window.activateWindow();
    });
    QObject::connect(&tray, &QSystemTrayIcon::activated, &window,
                     [&window](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger ||
            reason == QSystemTrayIcon::DoubleClick) {
            window.show();
            window.raise();
            window.activateWindow();
        }
    });
    QObject::connect(quitAction, &QAction::triggered, &app, &QApplication::quit);
    tray.setContextMenu(menu);
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        tray.show();
        window.setTrayIcon(&tray);
    }
    window.show();
    return app.exec();
}
