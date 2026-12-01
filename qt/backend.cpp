#include "backend.h"

#include "c_api.h"

#include <QByteArray>
#include <QStandardPaths>
#include <QStringList>

bool Backend::enabled() const {
    return layoutly_is_enabled() != 0;
}

void Backend::loadSettings() {
    char layouts[8192] = {};
    char first[128] = {};
    char second[128] = {};
    char words[8192] = {};
    char exceptions[8192] = {};
    if (layoutly_get_layouts(layouts, sizeof(layouts))) {
        const auto entries = QString::fromUtf8(layouts).split('\n', Qt::SkipEmptyParts);
        for (const auto &entry : entries) {
            const auto pair = entry.split('\t');
            if (pair.size() != 2)
                continue;
            m_layoutIds.append(pair[0]);
            m_layoutLabels.append(pair[1]);
        }
    }
    if (layoutly_get_layout_pair(first, sizeof(first), second, sizeof(second))) {
        m_firstLayout = QString::fromUtf8(first);
        m_secondLayout = QString::fromUtf8(second);
    }
    if (!layoutly_get_word_lists(words, sizeof(words), exceptions, sizeof(exceptions))) {
        emit errorOccurred(tr("Не удалось прочитать пользовательские словари."));
    } else {
        m_words = QString::fromUtf8(words);
        m_exceptions = QString::fromUtf8(exceptions);
    }
    m_direction = layoutly_get_direction();
    m_undoEnabled = layoutly_is_undo_enabled();
    m_autostartEnabled = layoutly_is_autostart_enabled();

    char dictionaries[1024] = {};
    char firstDictionary[128] = {};
    char secondDictionary[128] = {};
    char hotkey[128] = {};
    char highlightColor[32] = {};
    int hotkeyAction = 0;
    int highlightStyle = 0;
    if (layoutly_get_supported_dictionaries(dictionaries, sizeof(dictionaries)))
        m_dictionaryLocales =
            QString::fromUtf8(dictionaries).split('\n', Qt::SkipEmptyParts);
    if (layoutly_get_dictionary_pair(firstDictionary, sizeof(firstDictionary),
                                     secondDictionary, sizeof(secondDictionary))) {
        m_firstDictionary = QString::fromUtf8(firstDictionary);
        m_secondDictionary = QString::fromUtf8(secondDictionary);
    }
    if (layoutly_get_hotkey(hotkey, sizeof(hotkey), &hotkeyAction)) {
        m_hotkey = QString::fromUtf8(hotkey);
        m_hotkeyAction = hotkeyAction;
    }
    if (layoutly_get_spell_highlight(highlightColor, sizeof(highlightColor),
                                     &highlightStyle)) {
        m_spellHighlightColor = QString::fromUtf8(highlightColor);
        m_spellHighlightStyle = highlightStyle;
    }
    m_spellAutocorrectEnabled = layoutly_is_spell_autocorrect_enabled();

    connect(&m_dictionaryInstaller, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                if (exitStatus == QProcess::NormalExit && exitCode == 0) {
                    emit statusOccurred(tr("Словари установлены."));
                    emit settingsChanged();
                } else {
                    emit errorOccurred(tr("Не удалось установить словари."));
                }
            });
    connect(&m_dictionaryInstaller, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError) {
                emit errorOccurred(tr("Не удалось запустить установщик словарей."));
            });
}

void Backend::reportError() {
    emit errorOccurred(tr("Не удалось сохранить настройки."));
}

int Backend::layoutIndex(const QString &layout) const {
    return m_layoutIds.indexOf(layout);
}

bool Backend::setEnabled(bool enabled) {
    if (!layoutly_set_enabled(enabled ? 1 : 0)) {
        reportError();
        return false;
    }
    emit enabledChanged();
    return true;
}

bool Backend::setLayoutPair(int first, int second) {
    if (first < 0 || second < 0 || first >= m_layoutIds.size() ||
        second >= m_layoutIds.size() || first == second ||
        !layoutly_set_layout_pair(m_layoutIds[first].toUtf8().constData(),
                                  m_layoutIds[second].toUtf8().constData())) {
        reportError();
        return false;
    }
    m_firstLayout = m_layoutIds[first];
    m_secondLayout = m_layoutIds[second];
    emit settingsChanged();
    return true;
}

bool Backend::setDirection(int direction) {
    if (!layoutly_set_direction(direction)) {
        reportError();
        return false;
    }
    m_direction = direction;
    emit settingsChanged();
    return true;
}

bool Backend::saveDictionaries(const QString &words, const QString &exceptions) {
    const auto wordsUtf8 = words.toUtf8();
    const auto exceptionsUtf8 = exceptions.toUtf8();
    if (!layoutly_set_word_lists(wordsUtf8.constData(), exceptionsUtf8.constData())) {
        reportError();
        return false;
    }
    m_words = words;
    m_exceptions = exceptions;
    emit settingsChanged();
    return true;
}

bool Backend::setUndoEnabled(bool enabled) {
    if (!layoutly_set_undo_enabled(enabled ? 1 : 0)) {
        reportError();
        return false;
    }
    m_undoEnabled = enabled;
    emit settingsChanged();
    return true;
}

bool Backend::setAutostartEnabled(bool enabled) {
    if (!layoutly_set_autostart(enabled ? 1 : 0)) {
        emit errorOccurred(
            tr("Не удалось настроить автозапуск для этого рабочего окружения."));
        return false;
    }
    m_autostartEnabled = enabled;
    emit settingsChanged();
    return true;
}

int Backend::dictionaryIndex(const QString &locale) const {
    return m_dictionaryLocales.indexOf(locale);
}

bool Backend::dictionaryInstalled(const QString &locale) const {
    const auto value = locale.toUtf8();
    return layoutly_is_dictionary_installed(value.constData()) != 0;
}

bool Backend::setDictionaryPair(int first, int second) {
    if (first < 0 || second < 0 || first >= m_dictionaryLocales.size() ||
        second >= m_dictionaryLocales.size()) {
        reportError();
        return false;
    }
    const auto firstLocale = m_dictionaryLocales[first].toUtf8();
    const auto secondLocale = m_dictionaryLocales[second].toUtf8();
    if (!layoutly_set_dictionary_pair(firstLocale.constData(),
                                      secondLocale.constData())) {
        reportError();
        return false;
    }
    m_firstDictionary = m_dictionaryLocales[first];
    m_secondDictionary = m_dictionaryLocales[second];
    emit settingsChanged();
    return true;
}

bool Backend::setSpellAutocorrectEnabled(bool enabled) {
    if (!layoutly_set_spell_autocorrect(enabled ? 1 : 0)) {
        reportError();
        return false;
    }
    m_spellAutocorrectEnabled = enabled;
    emit settingsChanged();
    return true;
}

bool Backend::setHotkey(int shortcut, int action) {
    static const QStringList shortcuts{
        "Ctrl+Shift+Space", "Ctrl+Alt+Space", "Alt+Shift+Space"
    };
    if (shortcut < 0 || shortcut >= shortcuts.size() || action < 0 || action > 1) {
        reportError();
        return false;
    }
    const auto value = shortcuts[shortcut].toUtf8();
    if (!layoutly_set_hotkey(value.constData(), action)) {
        reportError();
        return false;
    }
    m_hotkey = shortcuts[shortcut];
    m_hotkeyAction = action;
    emit settingsChanged();
    return true;
}

QString Backend::checkSpelling(const QString &text) {
    char output[32768] = {};
    const auto textUtf8 = text.toUtf8();
    const auto first = m_firstDictionary.toUtf8();
    const auto second = m_secondDictionary.toUtf8();
    if (!layoutly_spellcheck_text(textUtf8.constData(), first.constData(),
                                  second.constData(), 0, output, sizeof(output))) {
        emit errorOccurred(tr("Словари не найдены или проверка завершилась ошибкой."));
        return {};
    }
    return QString::fromUtf8(output);
}

QString Backend::applySpelling(const QString &text) {
    char output[32768] = {};
    const auto textUtf8 = text.toUtf8();
    const auto first = m_firstDictionary.toUtf8();
    const auto second = m_secondDictionary.toUtf8();
    if (!layoutly_spellcheck_text(textUtf8.constData(), first.constData(),
                                  second.constData(), 1, output, sizeof(output))) {
        emit errorOccurred(tr("Словари не найдены или проверка завершилась ошибкой."));
        return text;
    }
    return QString::fromUtf8(output);
}

bool Backend::addUserWord(const QString &word) {
    if (word.isEmpty() || word.size() > 256 || word.contains('\n') ||
        word.contains('\r')) {
        emit errorOccurred(tr("Выберите одно слово длиной не более 256 символов."));
        return false;
    }

    char words[16384] = {};
    char exceptions[16384] = {};
    if (!layoutly_get_word_lists(words, sizeof(words), exceptions, sizeof(exceptions))) {
        reportError();
        return false;
    }
    QStringList userWords = QString::fromUtf8(words).split('\n', Qt::SkipEmptyParts);
    if (userWords.contains(word, Qt::CaseInsensitive))
        return true;
    userWords.append(word);
    return saveDictionaries(userWords.join('\n'), QString::fromUtf8(exceptions));
}

bool Backend::importDictionary(const QString &locale, const QString &path) {
    const auto localeUtf8 = locale.toUtf8();
    const auto pathUtf8 = path.toUtf8();
    if (!layoutly_import_dictionary(localeUtf8.constData(), pathUtf8.constData())) {
        emit errorOccurred(
            tr("Не удалось импортировать .dic/.aff. Проверьте путь и файлы."));
        return false;
    }
    emit statusOccurred(tr("Словарь импортирован."));
    emit settingsChanged();
    return true;
}

bool Backend::installDictionaries() {
    if (m_dictionaryInstaller.state() != QProcess::NotRunning) {
        emit errorOccurred(tr("Установка словарей уже выполняется."));
        return false;
    }
    char packages[512] = {};
    if (m_firstDictionary.isEmpty() || m_secondDictionary.isEmpty()) {
        emit errorOccurred(tr("Для выбранных раскладок не задан поддерживаемый словарь."));
        return false;
    }
    const auto first = m_firstDictionary.toUtf8();
    const auto second = m_secondDictionary.toUtf8();
    if (!layoutly_get_dictionary_packages(first.constData(), second.constData(),
                                          packages, sizeof(packages))) {
        emit errorOccurred(tr("Не удалось определить пакеты словарей."));
        return false;
    }
    QStringList packageNames =
        QString::fromUtf8(packages).split('\n', Qt::SkipEmptyParts);
    if (packageNames.isEmpty()) {
        emit statusOccurred(tr("Выбранные словари уже установлены."));
        return true;
    }
    const auto pkexec = QStandardPaths::findExecutable("pkexec");
    if (pkexec.isEmpty()) {
        emit errorOccurred(tr("Для установки системных словарей требуется polkit."));
        return false;
    }
    QStringList arguments{
        "/usr/bin/pacman", "-S", "--needed", "--noconfirm"
    };
    arguments.append(packageNames);
    m_dictionaryInstaller.setProgram(pkexec);
    m_dictionaryInstaller.setArguments(arguments);
    m_dictionaryInstaller.start();
    return true;
}

bool Backend::setSpellHighlight(const QString &color, int style) {
    const auto value = color.toUtf8();
    if (!layoutly_set_spell_highlight(value.constData(), style)) {
        emit errorOccurred(tr("Укажите цвет в формате #RRGGBB."));
        return false;
    }
    m_spellHighlightColor = color;
    m_spellHighlightStyle = style;
    emit settingsChanged();
    return true;
}

Backend::Backend(QObject *parent) : QObject(parent) {
    loadSettings();
}
