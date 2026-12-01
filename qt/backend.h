#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(QStringList layoutIds READ layoutIds NOTIFY settingsChanged)
    Q_PROPERTY(QStringList layoutLabels READ layoutLabels NOTIFY settingsChanged)
    Q_PROPERTY(QString firstLayout READ firstLayout NOTIFY settingsChanged)
    Q_PROPERTY(QString secondLayout READ secondLayout NOTIFY settingsChanged)
    Q_PROPERTY(int direction READ direction NOTIFY settingsChanged)
    Q_PROPERTY(QString words READ words NOTIFY settingsChanged)
    Q_PROPERTY(QString exceptions READ exceptions NOTIFY settingsChanged)
    Q_PROPERTY(bool undoEnabled READ undoEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool autostartEnabled READ autostartEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QStringList dictionaryLocales READ dictionaryLocales NOTIFY settingsChanged)
    Q_PROPERTY(QString firstDictionary READ firstDictionary NOTIFY settingsChanged)
    Q_PROPERTY(QString secondDictionary READ secondDictionary NOTIFY settingsChanged)
    Q_PROPERTY(bool spellAutocorrectEnabled READ spellAutocorrectEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString hotkey READ hotkey NOTIFY settingsChanged)
    Q_PROPERTY(int hotkeyAction READ hotkeyAction NOTIFY settingsChanged)
    Q_PROPERTY(QString spellHighlightColor READ spellHighlightColor NOTIFY settingsChanged)
    Q_PROPERTY(int spellHighlightStyle READ spellHighlightStyle NOTIFY settingsChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    bool enabled() const;
    QStringList layoutIds() const { return m_layoutIds; }
    QStringList layoutLabels() const { return m_layoutLabels; }
    QString firstLayout() const { return m_firstLayout; }
    QString secondLayout() const { return m_secondLayout; }
    int direction() const { return m_direction; }
    QString words() const { return m_words; }
    QString exceptions() const { return m_exceptions; }
    bool undoEnabled() const { return m_undoEnabled; }
    bool autostartEnabled() const { return m_autostartEnabled; }
    QStringList dictionaryLocales() const { return m_dictionaryLocales; }
    QString firstDictionary() const { return m_firstDictionary; }
    QString secondDictionary() const { return m_secondDictionary; }
    bool spellAutocorrectEnabled() const { return m_spellAutocorrectEnabled; }
    QString hotkey() const { return m_hotkey; }
    int hotkeyAction() const { return m_hotkeyAction; }
    QString spellHighlightColor() const { return m_spellHighlightColor; }
    int spellHighlightStyle() const { return m_spellHighlightStyle; }
    Q_INVOKABLE int layoutIndex(const QString &layout) const;
    Q_INVOKABLE bool setEnabled(bool enabled);
    Q_INVOKABLE bool setLayoutPair(int first, int second);
    Q_INVOKABLE bool setDirection(int direction);
    Q_INVOKABLE bool saveDictionaries(const QString &words, const QString &exceptions);
    Q_INVOKABLE bool setUndoEnabled(bool enabled);
    Q_INVOKABLE bool setAutostartEnabled(bool enabled);
    Q_INVOKABLE int dictionaryIndex(const QString &locale) const;
    Q_INVOKABLE bool dictionaryInstalled(const QString &locale) const;
    Q_INVOKABLE bool setDictionaryPair(int first, int second);
    Q_INVOKABLE bool setSpellAutocorrectEnabled(bool enabled);
    Q_INVOKABLE bool setHotkey(int shortcut, int action);
    Q_INVOKABLE QString checkSpelling(const QString &text);
    Q_INVOKABLE QString applySpelling(const QString &text);
    Q_INVOKABLE bool addUserWord(const QString &word);
    Q_INVOKABLE bool importDictionary(const QString &locale, const QString &path);
    Q_INVOKABLE bool installDictionaries();
    Q_INVOKABLE bool setSpellHighlight(const QString &color, int style);

signals:
    void enabledChanged();
    void settingsChanged();
    void errorOccurred(const QString &message);
    void statusOccurred(const QString &message);

private:
    void loadSettings();
    void reportError();

    QStringList m_layoutIds;
    QStringList m_layoutLabels;
    QString m_firstLayout;
    QString m_secondLayout;
    QString m_words;
    QString m_exceptions;
    int m_direction = 0;
    bool m_undoEnabled = true;
    bool m_autostartEnabled = false;
    QStringList m_dictionaryLocales;
    QString m_firstDictionary;
    QString m_secondDictionary;
    bool m_spellAutocorrectEnabled = false;
    QString m_hotkey = "Ctrl+Shift+Space";
    int m_hotkeyAction = 0;
    QString m_spellHighlightColor = "#d55e00";
    int m_spellHighlightStyle = 0;
    QProcess m_dictionaryInstaller;
};
