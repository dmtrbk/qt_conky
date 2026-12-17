import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Window {
    id: settings
    width: 560
    height: 680
    title: "Gotham Desk"
    color: "#16181c"
    flags: Qt.Dialog | Qt.WindowStaysOnTopHint

    function reloadMail() {
        mailModel.clear()
        const rows = desk.mailEditor
        for (let i = 0; i < rows.length; ++i) {
            mailModel.append({
                name: rows[i].name || "",
                host: rows[i].host || "",
                port: String(rows[i].port || 993),
                user: rows[i].user || "",
                password: ""
            })
        }
    }

    ListModel { id: mailModel }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8

        Label {
            text: "Город и почта"
            color: "#EAEAEA"
            font.pixelSize: 18
            font.bold: true
        }
        Label {
            text: desk.platformNote
            color: "#979797"
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            font.pixelSize: 11
        }
        Label {
            text: desk.hasApiKey
                  ? (desk.apiKeyFromEnv ? "Ключ берётся из OPENWEATHER_API_KEY." : "Ключ записан в локальный конфиг.")
                  : "Нет ключа OpenWeather."
            color: "#a1ccea"
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "Сейчас: " + desk.cityLabel
            color: "#EAEAEA"
        }

        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: cityField
                Layout.fillWidth: true
                placeholderText: "Название города или city id"
                color: "#EAEAEA"
                placeholderTextColor: "#666"
                background: Rectangle { color: "#22262c"; radius: 3 }
                onAccepted: desk.searchCity(text)
            }
            Button {
                text: "Найти"
                onClicked: desk.searchCity(cityField.text)
            }
        }
        Label {
            visible: desk.searchNote !== ""
            text: desk.searchNote
            color: "#979797"
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 120
            clip: true
            model: desk.cityResults
            delegate: ItemDelegate {
                required property var modelData
                width: ListView.view.width
                text: (modelData.local_name || modelData.name || "")
                       + (modelData.country ? ", " + modelData.country : "")
                       + (modelData.state ? " (" + modelData.state + ")" : "")
                onClicked: desk.chooseCity(modelData)
            }
        }

        TextField {
            id: keyField
            Layout.fillWidth: true
            placeholderText: "Новый ключ OpenWeather, если нужно заменить"
            echoMode: TextInput.Password
            color: "#EAEAEA"
            placeholderTextColor: "#666"
            background: Rectangle { color: "#22262c"; radius: 3 }
        }
        Button {
            text: "Сохранить ключ"
            onClicked: desk.saveApiKey(keyField.text)
        }

        Label { text: "Почта IMAP"; color: "#467f77"; font.bold: true }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: mailModel
            delegate: ColumnLayout {
                required property int index
                required property string name
                required property string host
                required property string port
                required property string user
                width: ListView.view.width
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        Layout.preferredWidth: 90
                        placeholderText: "имя"
                        color: "#EAEAEA"
                        background: Rectangle { color: "#22262c" }
                        Component.onCompleted: text = name
                        onEditingFinished: mailModel.setProperty(index, "name", text)
                    }
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: "imap.gmail.com"
                        color: "#EAEAEA"
                        background: Rectangle { color: "#22262c" }
                        Component.onCompleted: text = host
                        onEditingFinished: mailModel.setProperty(index, "host", text)
                    }
                    TextField {
                        Layout.preferredWidth: 60
                        placeholderText: "993"
                        color: "#EAEAEA"
                        background: Rectangle { color: "#22262c" }
                        Component.onCompleted: text = port
                        onEditingFinished: mailModel.setProperty(index, "port", text)
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: "логин"
                        color: "#EAEAEA"
                        background: Rectangle { color: "#22262c" }
                        Component.onCompleted: text = user
                        onEditingFinished: mailModel.setProperty(index, "user", text)
                    }
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: "пароль, пусто = не менять"
                        echoMode: TextInput.Password
                        color: "#EAEAEA"
                        background: Rectangle { color: "#22262c" }
                        onTextEdited: mailModel.setProperty(index, "password", text)
                        onEditingFinished: if (text.length > 0) mailModel.setProperty(index, "password", text)
                    }
                }
            }
        }
        RowLayout {
            Button {
                text: "Добавить ящик"
                onClicked: mailModel.append({ name: "", host: "", port: "993", user: "", password: "" })
            }
            Button {
                text: "Сохранить почту"
                onClicked: {
                    mailStatus.text = "Сохраняю…"
                    const rows = []
                    for (let i = 0; i < mailModel.count; ++i) {
                        const row = mailModel.get(i)
                        rows.push({
                            name: row.name,
                            host: row.host,
                            port: Number(row.port),
                            user: row.user,
                            password: row.password || ""
                        })
                    }
                    desk.saveMailEditor(rows)
                    mailStatus.text = "Почта сохранена"
                }
            }
            Label {
                id: mailStatus
                text: ""
                color: "#FFA300"
                font.pixelSize: 14
            }
            Item { Layout.fillWidth: true }
            Button { text: "Закрыть"; onClicked: settings.close() }
        }
    }

    onVisibleChanged: if (visible) reloadMail()
}
