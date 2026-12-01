#include <QAction>
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QMenu>
#include <QProcess>
#include <QStandardPaths>
#include <QSystemTrayIcon>

namespace {

QString modeFromArguments(const QStringList &arguments) {
    for (const auto &argument : arguments) {
        if (argument == "--gnome" || argument == "--hyprland" ||
            argument == "--kde-plasma")
            return argument;
    }
    return "--auto";
}

QString launcherPath() {
    const auto overridePath = qEnvironmentVariable("LAYOUTLY_LAUNCHER");
    if (!overridePath.isEmpty())
        return overridePath;
    return QDir(QCoreApplication::applicationDirPath()).filePath("layoutly");
}

}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("layoutly-tray");
    app.setQuitOnLastWindowClosed(false);

    auto runtimeDirectory =
        QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDirectory.isEmpty())
        runtimeDirectory = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QLockFile lock(QDir(runtimeDirectory).filePath("layoutly-tray.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0))
        return 0;

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qCritical("No system tray is available. GNOME requires an AppIndicator extension.");
        return 1;
    }

    const auto mode = modeFromArguments(app.arguments());
    const auto launcher = launcherPath();
    auto *menu = new QMenu;
    auto *openAction = menu->addAction(QObject::tr("Открыть настройки"));
    menu->addSeparator();
    auto *quitAction = menu->addAction(QObject::tr("Завершить AutoEdit"));
    QSystemTrayIcon tray(QIcon::fromTheme(
        "layoutly", QIcon("/usr/share/icons/hicolor/scalable/apps/layoutly.svg")));
    tray.setToolTip(QObject::tr("AutoEdit — исправление раскладки"));
    tray.setContextMenu(menu);

    QProcess settings;
    const auto openSettings = [&] {
        if (settings.state() != QProcess::NotRunning)
            return;
        settings.start(launcher, {"--no-tray", mode});
    };
    QObject::connect(openAction, &QAction::triggered, &app, openSettings);
    QObject::connect(&tray, &QSystemTrayIcon::activated, &app,
                     [&](QSystemTrayIcon::ActivationReason reason) {
                         if (reason == QSystemTrayIcon::Trigger)
                             openSettings();
                     });
    QObject::connect(quitAction, &QAction::triggered, &app, &QApplication::quit);
    tray.show();
    return app.exec();
}
