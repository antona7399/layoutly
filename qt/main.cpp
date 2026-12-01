#include <QGuiApplication>
#include <QQuickWindow>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>
#include <QDebug>
#include <QFileInfo>

#include "backend.h"
#include "theme.h"

int main(int argc, char *argv[]) {
    QString screenshotPath;
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == "--screenshot")
            screenshotPath = QString::fromLocal8Bit(argv[i + 1]);
    }
    if (!screenshotPath.isEmpty())
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    const QString appId = qEnvironmentVariable(
        "LAYOUTLY_DESKTOP_FILE",
        QFileInfo(app.applicationFilePath()).completeBaseName());
    app.setApplicationName(appId);
    app.setApplicationVersion("0.2.0");
    app.setDesktopFileName(appId);

    const QString desktop =
        qEnvironmentVariable("LAYOUTLY_DESKTOP",
                             qEnvironmentVariable("XDG_CURRENT_DESKTOP")).toLower();
    if (desktop.contains("kde")) {
        QQuickStyle::setStyle("org.kde.desktop");
    } else {
        QQuickStyle::setStyle("Material");
    }

    Backend backend;
    Theme theme;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(500, &app, [&app, &engine, screenshotPath] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            const QImage image = window ? window->grabWindow() : QImage();
            if (image.isNull() || !image.save(screenshotPath)) {
                qWarning() << "Could not save screenshot to" << screenshotPath;
                app.exit(1);
                return;
            }
            app.exit(0);
        });
    }
    return app.exec();
}
