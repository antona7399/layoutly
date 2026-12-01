#include "backend.h"

#include "c_api.h"

Backend::Backend(QObject *parent) : QObject(parent) {}

bool Backend::enabled() const {
    return layoutly_is_enabled() != 0;
}

bool Backend::setEnabled(bool enabled) {
    if (!layoutly_set_enabled(enabled ? 1 : 0)) {
        emit errorOccurred(tr("Не удалось сохранить настройки."));
        return false;
    }
    emit enabledChanged();
    return true;
}
