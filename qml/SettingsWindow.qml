import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Window {
    id: settings
    width: 560
    height: 680
    title: "qt_widjet"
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
            text: "Источник погоды"
            color: "#467f77"
        }
        RowLayout {
            Layout.fillWidth: true
            RadioButton {
                text: "Open-Meteo"
                checked: desk.weatherSource === "open-meteo"
                palette.windowText: "#EAEAEA"
                palette.text: "#EAEAEA"
                onClicked: desk.setWeatherSource("open-meteo")
            }
            RadioButton {
                text: "OpenWeather"
                checked: desk.weatherSource === "openweather"
                palette.windowText: "#EAEAEA"
                palette.text: "#EAEAEA"
                onClicked: desk.setWeatherSource("openweather")
            }
        }
        Label {
            text: desk.weatherSource === "open-meteo"
                  ? "Open-Meteo, как у часов Gotham. Ключ не нужен, место задаётся координатами."
                  : (desk.hasApiKey
                     ? (desk.apiKeyFromEnv ? "OpenWeather. Ключ берётся из OPENWEATHER_API_KEY." : "OpenWeather. Ключ записан в локальный конфиг.")
                     : "OpenWeather. Нет ключа.")
            color: "#a1ccea"
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "Сейчас: " + desk.cityLabel
                  + (desk.cityLat || desk.cityLon
                     ? "   " + desk.cityLat.toFixed(6) + ", " + desk.cityLon.toFixed(6)
                     : "")
            color: "#EAEAEA"
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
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

        Label {
            text: "Или точка по координатам"
            color: "#467f77"
        }
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: latField
                Layout.fillWidth: true
                placeholderText: "широта, например 43.25"
                color: "#EAEAEA"
                placeholderTextColor: "#666"
                background: Rectangle { color: "#22262c"; radius: 3 }
            }
            TextField {
                id: lonField
                Layout.fillWidth: true
                placeholderText: "долгота, например 76.95"
                color: "#EAEAEA"
                placeholderTextColor: "#666"
                background: Rectangle { color: "#22262c"; radius: 3 }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: placeField
                Layout.fillWidth: true
                placeholderText: "название места"
                color: "#EAEAEA"
                placeholderTextColor: "#666"
                background: Rectangle { color: "#22262c"; radius: 3 }
            }
            Button {
                text: "По координатам"
                onClicked: {
                    const lat = Number(String(latField.text).replace(",", "."))
                    const lon = Number(String(lonField.text).replace(",", "."))
                    desk.chooseCoordinates(lat, lon, placeField.text)
                }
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
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: mailEditors.implicitHeight
            clip: true
            Column {
                id: mailEditors
                width: parent.width
                spacing: 8
                Repeater {
                    id: mailRepeater
                    model: mailModel
                    delegate: Column {
                        required property int index
                        required property string name
                        required property string host
                        required property string port
                        required property string user
                        width: mailEditors.width
                        spacing: 4
                        property alias nameText: nameField.text
                        property alias hostText: hostField.text
                        property alias portText: portField.text
                        property alias userText: userField.text
                        property alias passwordText: passwordField.text
                        Row {
                            spacing: 6
                            width: parent.width
                            TextField {
                                id: nameField
                                width: 90
                                placeholderText: "имя"
                                color: "#EAEAEA"
                                placeholderTextColor: "#666"
                                background: Rectangle { color: "#22262c" }
                                Component.onCompleted: text = name
                            }
                            TextField {
                                id: hostField
                                width: parent.width - 170
                                placeholderText: "imap.gmail.com"
                                color: "#EAEAEA"
                                placeholderTextColor: "#666"
                                background: Rectangle { color: "#22262c" }
                                Component.onCompleted: text = host
                            }
                            TextField {
                                id: portField
                                width: 60
                                placeholderText: "993"
                                color: "#EAEAEA"
                                placeholderTextColor: "#666"
                                background: Rectangle { color: "#22262c" }
                                Component.onCompleted: text = port
                            }
                        }
                        Row {
                            spacing: 6
                            width: parent.width
                            TextField {
                                id: userField
                                width: (parent.width - 6) / 2
                                placeholderText: "логин"
                                color: "#EAEAEA"
                                placeholderTextColor: "#666"
                                background: Rectangle { color: "#22262c" }
                                Component.onCompleted: text = user
                            }
                            TextField {
                                id: passwordField
                                width: (parent.width - 6) / 2
                                placeholderText: "новый пароль, пусто = не менять"
                                echoMode: TextInput.Password
                                color: "#EAEAEA"
                                placeholderTextColor: "#666"
                                background: Rectangle { color: "#22262c" }
                            }
                        }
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
                    let typed = 0
                    for (let i = 0; i < mailRepeater.count; ++i) {
                        const item = mailRepeater.itemAt(i)
                        if (!item)
                            continue
                        if (item.passwordText.length > 0)
                            typed += 1
                        rows.push({
                            name: item.nameText,
                            host: item.hostText,
                            port: Number(item.portText),
                            user: item.userText,
                            password: item.passwordText
                        })
                    }
                    desk.saveMailEditor(rows)
                    mailStatus.text = typed > 0
                            ? ("Почта сохранена, новых паролей: " + typed)
                            : "Пароль пустой, оставлен прежний"
                }
            }
            Label {
                id: mailStatus
                text: ""
                color: "#FFA300"
                font.pixelSize: 14
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: desk.widgetEnabled ? "Выключить виджет" : "Включить виджет"
                    onClicked: desk.setWidgetEnabled(!desk.widgetEnabled)
                }
                Item { Layout.fillWidth: true }
                Button { text: "Закрыть"; onClicked: settings.close() }
            }
        }
    }

    function reloadPlace() {
        latField.text = desk.cityLat ? desk.cityLat.toFixed(6) : ""
        lonField.text = desk.cityLon ? desk.cityLon.toFixed(6) : ""
        placeField.text = desk.cityLabel || ""
    }

    onVisibleChanged: if (visible) {
        reloadMail()
        reloadPlace()
    }
}
