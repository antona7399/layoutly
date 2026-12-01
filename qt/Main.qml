import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 460
    height: 330
    minimumWidth: 400
    minimumHeight: 300
    visible: true
    title: "Layoutly"
    color: theme.kde ? palette.window : Material.background
    Material.theme: theme.kde ? Material.System : Material.Dark
    Material.accent: theme.accent

    SystemPalette { id: palette }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 18

        Label {
            text: "Layoutly"
            font.pixelSize: 28
            font.bold: true
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Исправляет слова, набранные в неправильной раскладке. "
                  + "Работает только в текстовых полях, когда выбран метод ввода Layoutly."
            opacity: 0.8
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 78
            radius: 8
            color: theme.kde ? palette.base : Material.dialogColor

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                Label {
                    Layout.fillWidth: true
                    text: "Автоисправление"
                    font.pixelSize: 16
                }
                Switch {
                    checked: backend.enabled
                    onToggled: backend.setEnabled(checked)
                    Accessible.name: "Автоисправление"
                }
            }
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Пример: ghbdtn → привет. Текущий словарь содержит базовые слова."
            opacity: 0.7
        }

        Item { Layout.fillHeight: true }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Добавьте Layoutly как метод ввода в настройках IBus или Fcitx5."
            font.pixelSize: 12
            opacity: 0.65
        }
    }

    Connections {
        target: backend
        function onErrorOccurred(message) {
            errorText.text = message
            errorText.visible = true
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
