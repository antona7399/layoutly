#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

Theme::Theme(QObject *parent) : QObject(parent) {
    const auto desktop = qEnvironmentVariable(
        "LAYOUTLY_DESKTOP", qEnvironmentVariable("XDG_CURRENT_DESKTOP")).toLower();
    m_kde = desktop.contains("kde");
    m_path = QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml";
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &Theme::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Theme::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Theme::reload);
    m_timer.start();
    reload();
}

void Theme::reload() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly)) {
        const auto text = QString::fromUtf8(file.readAll());
        const QRegularExpression expression(
            R"re(^\s*accent\s*=\s*["'](#[0-9a-fA-F]{6})["'])re",
            QRegularExpression::MultilineOption);
        const auto match = expression.match(text);
        if (match.hasMatch() && match.captured(1) != m_accent) {
            m_accent = match.captured(1);
            emit changed();
        }
    }

    QString directory = QFileInfo(m_path).absolutePath();
    while (!QFileInfo::exists(directory) && directory != "/")
        directory = QFileInfo(directory).absolutePath();
    if (QFileInfo::exists(directory))
        m_watcher.addPath(directory);
    if (QFileInfo::exists(m_path))
        m_watcher.addPath(m_path);
}
