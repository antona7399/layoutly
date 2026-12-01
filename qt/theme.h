#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(bool kde READ kde CONSTANT)

public:
    explicit Theme(QObject *parent = nullptr);
    QString accent() const { return m_accent; }
    bool kde() const { return m_kde; }

signals:
    void changed();

private:
    void reload();
    QString m_path;
    QString m_accent = "#FFD60A";
    bool m_kde = false;
    QFileSystemWatcher m_watcher;
    QTimer m_timer;
};
