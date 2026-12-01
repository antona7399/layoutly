#pragma once

#include <QObject>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    bool enabled() const;
    Q_INVOKABLE bool setEnabled(bool enabled);

signals:
    void enabledChanged();
    void errorOccurred(const QString &message);
};
