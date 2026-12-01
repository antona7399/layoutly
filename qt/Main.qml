import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window
    property string contextWord: ""
    property int contextWordStart: -1
    property var contextSuggestions: []
    width: 540
    height: 760
    minimumWidth: 460
    minimumHeight: 560
    visible: true
    title: "AutoEdit"
    color: theme.kde ? palette.window : Material.background
    Material.theme: theme.kde ? Material.System : Material.Dark
    Material.accent: theme.accent

    function escapeHtml(value) {
        return value.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                    .replace(/>/g, "&gt;").replace(/"/g, "&quot;")
    }

    function refreshSpellPreview() {
        var result = backend.checkSpelling(spellText.text)
        if (!result)
            return
        try {
            var issues = JSON.parse(result)
            var source = spellText.text
            var cursor = 0
            var html = ""
            var rows = []
            var underline = backend.spellHighlightStyle === 0 ? "wavy" : "solid"
            for (var i = 0; i < issues.length; ++i) {
                var issue = issues[i]
                var position = source.indexOf(issue.word, cursor)
                if (position < 0)
                    continue
                html += escapeHtml(source.substring(cursor, position))
                html += "<span style=\"color:" + backend.spellHighlightColor
                        + "; text-decoration: underline; text-decoration-style:"
                        + underline + "\">" + escapeHtml(issue.word) + "</span>"
                cursor = position + issue.word.length
                rows.push(issue.word + " → "
                          + (issue.suggestions.length
                             ? issue.suggestions.join(", ") : "нет вариантов"))
            }
            html += escapeHtml(source.substring(cursor))
            spellPreview.text = html || escapeHtml(source)
            spellResults.text = rows.length ? rows.join("\n") : "Ошибок не найдено."
        } catch (error) {
            spellResults.text = "Не удалось показать результаты проверки."
        }
    }

    function showSpellContextMenu(point) {
        var source = spellText.text
        var position = spellText.positionAt(point.x, point.y)
        var start = position
        var end = position
        var isWordCharacter = function(character) {
            return /[A-Za-zА-Яа-яЁё]/.test(character)
        }
        while (start > 0 && isWordCharacter(source.charAt(start - 1)))
            --start
        while (end < source.length && isWordCharacter(source.charAt(end)))
            ++end
        if (start === end)
            return

        contextWordStart = start
        contextWord = source.substring(start, end)
        contextSuggestions = []
        try {
            var issues = JSON.parse(backend.checkSpelling(contextWord))
            if (issues.length)
                contextSuggestions = issues[0].suggestions
        } catch (error) {
            contextSuggestions = []
        }
        var popupPoint = spellText.mapToItem(window, point.x, point.y)
        spellContextMenu.popup(popupPoint.x, popupPoint.y)
    }

    SystemPalette { id: palette }

    Menu {
        id: spellContextMenu
        Repeater {
            model: window.contextSuggestions
            MenuItem {
                text: modelData
                onTriggered: {
                    spellText.remove(window.contextWordStart,
                                     window.contextWordStart + window.contextWord.length)
                    spellText.insert(window.contextWordStart, text)
                    refreshSpellPreview()
                }
            }
        }
        MenuItem {
            text: "Добавить в личный словарь"
            onTriggered: {
                if (backend.addUserWord(window.contextWord))
                    refreshSpellPreview()
            }
        }
    }

    Flickable {
        id: scrollArea
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentColumn
            x: 24
            y: 24
            width: scrollArea.width - 48
            spacing: 16

            Label {
                text: "AutoEdit"
                font.pixelSize: 28
                font.bold: true
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "Исправляет слова, набранные в неверной раскладке.\n"
                      + "Ввод обрабатывается локально."
                opacity: 0.8
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: "Автоисправление"
                    font.pixelSize: 16
                }
                Switch {
                    checked: backend.enabled
                    onToggled: {
                        if (!backend.setEnabled(checked))
                            checked = backend.enabled
                    }
                    Accessible.name: "Автоисправление"
                }
            }

            Label {
                text: "Системные раскладки"
                font.pixelSize: 18
                font.bold: true
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: backend.layoutIds.length < 2
                text: "Не удалось найти две XKB-раскладки в настройках окружения."
                color: "#ff8080"
            }

            ColumnLayout {
                width: contentColumn.width
                Layout.fillWidth: true
                ComboBox {
                    id: firstLayout
                    width: parent.width
                    Layout.fillWidth: true
                    model: backend.layoutLabels
                    currentIndex: backend.layoutIndex(backend.firstLayout)
                    enabled: backend.layoutIds.length > 1
                    onActivated: backend.setLayoutPair(index, secondLayout.currentIndex)
                }
                Label { text: "↕" }
                ComboBox {
                    id: secondLayout
                    width: parent.width
                    Layout.fillWidth: true
                    model: backend.layoutLabels
                    currentIndex: backend.layoutIndex(backend.secondLayout)
                    enabled: backend.layoutIds.length > 1
                    onActivated: backend.setLayoutPair(firstLayout.currentIndex, index)
                }
            }

            ComboBox {
                id: direction
                width: contentColumn.width
                Layout.fillWidth: true
                model: [
                    "Исправлять в обоих направлениях",
                    "Только первая → вторая",
                    "Только вторая → первая"
                ]
                currentIndex: backend.direction
                onActivated: backend.setDirection(index)
            }

            Label {
                text: "Пользовательские слова"
                font.pixelSize: 18
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "Слова по одному на строку. Они считаются допустимыми в словаре."
                opacity: 0.75
            }
            TextArea {
                id: words
                width: contentColumn.width
                Layout.fillWidth: true
                Layout.preferredHeight: 100
                text: backend.words
                placeholderText: ""
                wrapMode: TextEdit.Wrap
                background: Rectangle {
                    color: theme.kde ? palette.base : Material.background
                    radius: theme.kde ? 0 : 6
                    border.color: palette.mid
                }
            }

            Label {
                text: "Исключения"
                font.pixelSize: 18
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "Эти слова AutoEdit никогда не будет менять."
                opacity: 0.75
            }
            TextArea {
                id: exceptions
                width: contentColumn.width
                Layout.fillWidth: true
                Layout.preferredHeight: 90
                text: backend.exceptions
                placeholderText: ""
                wrapMode: TextEdit.Wrap
                background: Rectangle {
                    color: theme.kde ? palette.base : Material.background
                    radius: theme.kde ? 0 : 6
                    border.color: palette.mid
                }
            }
            Button {
                text: "Сохранить словари"
                onClicked: {
                    if (backend.saveDictionaries(words.text, exceptions.text))
                        statusText.text = "Словари сохранены"
                }
            }

            Label {
                text: "Орфографические словари"
                font.pixelSize: 18
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "Словари Hunspell для выбранных раскладок. Можно установить "
                      + "пакеты Arch или импортировать пару .dic/.aff."
                opacity: 0.75
            }
            RowLayout {
                Layout.fillWidth: true
                ComboBox {
                    id: firstDictionary
                    Layout.fillWidth: true
                    model: backend.dictionaryLocales
                    currentIndex: backend.dictionaryIndex(backend.firstDictionary)
                    onActivated: backend.setDictionaryPair(index, secondDictionary.currentIndex)
                }
                ComboBox {
                    id: secondDictionary
                    Layout.fillWidth: true
                    model: backend.dictionaryLocales
                    currentIndex: backend.dictionaryIndex(backend.secondDictionary)
                    onActivated: backend.setDictionaryPair(firstDictionary.currentIndex, index)
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "Первая: " + (backend.dictionaryInstalled(backend.firstDictionary)
                      ? "установлен" : "не установлен") + "; вторая: "
                      + (backend.dictionaryInstalled(backend.secondDictionary)
                         ? "установлен" : "не установлен")
            }
            Button {
                text: "Установить словари из Arch"
                onClicked: backend.installDictionaries()
            }
            RowLayout {
                Layout.fillWidth: true
                ComboBox {
                    id: importLocale
                    Layout.preferredWidth: 120
                    model: backend.dictionaryLocales
                    currentIndex: Math.max(0, backend.dictionaryIndex(backend.firstDictionary))
                }
                TextField {
                    id: dictionaryFile
                    Layout.fillWidth: true
                    placeholderText: "Путь к .dic (рядом должен быть .aff)"
                }
                Button {
                    text: "Импорт"
                    onClicked: {
                        if (backend.importDictionary(importLocale.currentText,
                                                     dictionaryFile.text))
                            dictionaryFile.text = ""
                    }
                }
            }

            Label {
                text: "Проверка орфографии"
                font.pixelSize: 18
                font.bold: true
            }
            TextArea {
                id: spellText
                Layout.fillWidth: true
                Layout.preferredHeight: 120
                placeholderText: "Введите текст для проверки"
                wrapMode: TextEdit.Wrap
                background: Rectangle {
                    color: theme.kde ? palette.base : Material.background
                    radius: theme.kde ? 0 : 6
                    border.color: palette.mid
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: function(eventPoint, button) {
                        window.showSpellContextMenu(eventPoint.position)
                    }
                }
            }
            RowLayout {
                Button {
                    text: "Проверить"
                    onClicked: refreshSpellPreview()
                }
                Button {
                    text: "Применить первые варианты"
                    onClicked: {
                        spellText.text = backend.applySpelling(spellText.text)
                        refreshSpellPreview()
                    }
                }
            }
            Text {
                id: spellPreview
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.RichText
            }
            Label {
                id: spellResults
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }

            Label {
                text: "Дополнительно"
                font.pixelSize: 18
                font.bold: true
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: "Отменять исправление: Ctrl+Z"
                    wrapMode: Text.WordWrap
                }
                Switch {
                    checked: backend.undoEnabled
                    onToggled: {
                        if (!backend.setUndoEnabled(checked))
                            checked = backend.undoEnabled
                    }
                    Accessible.name: "Отмена последнего исправления"
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: "Автоисправление орфографии"
                    wrapMode: Text.WordWrap
                }
                Switch {
                    checked: backend.spellAutocorrectEnabled
                    onToggled: {
                        if (!backend.setSpellAutocorrectEnabled(checked))
                            checked = backend.spellAutocorrectEnabled
                    }
                    Accessible.name: "Автоисправление орфографии"
                }
            }
            ComboBox {
                id: hotkeyShortcut
                Layout.fillWidth: true
                model: ["Ctrl+Shift+Space", "Ctrl+Alt+Space", "Alt+Shift+Space"]
                currentIndex: model.indexOf(backend.hotkey)
                onActivated: backend.setHotkey(index, hotkeyAction.currentIndex)
            }
            ComboBox {
                id: hotkeyAction
                Layout.fillWidth: true
                model: ["Переключить автоисправление орфографии",
                        "Исправить последнее слово"]
                currentIndex: backend.hotkeyAction
                onActivated: backend.setHotkey(hotkeyShortcut.currentIndex, index)
            }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: highlightColor
                    Layout.fillWidth: true
                    text: backend.spellHighlightColor
                    placeholderText: "Цвет ошибок #RRGGBB"
                    onEditingFinished: backend.setSpellHighlight(text, highlightStyle.currentIndex)
                }
                ComboBox {
                    id: highlightStyle
                    Layout.fillWidth: true
                    model: ["Волнистое подчёркивание", "Сплошное подчёркивание"]
                    currentIndex: backend.spellHighlightStyle
                    onActivated: backend.setSpellHighlight(highlightColor.text, index)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: "Запускать AutoEdit в панели и выбирать его при входе"
                    wrapMode: Text.WordWrap
                }
                Switch {
                    checked: backend.autostartEnabled
                    onToggled: {
                        if (!backend.setAutostartEnabled(checked))
                            checked = backend.autostartEnabled
                    }
                    Accessible.name: "Автовыбор метода ввода при входе"
                }
            }
            Label {
                text: "Закройте окно, чтобы оставить AutoEdit в панели. Нажмите "
                      + "иконку левой кнопкой, чтобы открыть настройки. Ctrl+Z "
                      + "доступен в приложениях с поддержкой surrounding text."
                wrapMode: Text.WordWrap
                opacity: 0.7
                font.pixelSize: 12
            }
            Label {
                id: statusText
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#9bd49b"
            }
        }

        ScrollBar.vertical: ScrollBar {}
    }

    Connections {
        target: backend
        function onErrorOccurred(message) {
            errorText.text = message
            errorText.visible = true
        }
        function onStatusOccurred(message) {
            statusText.text = message
        }
    }

    Label {
        id: errorText
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 12
        color: "#ff8080"
        visible: false
    }
}
