import QtQuick

Item {
    function calendarCells() {
        const headers = ["Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"]
        const year = desk.calYear
        const month = desk.calMonth
        const today = desk.calDay
        if (!year || !month)
            return []
        const first = new Date(year, month - 1, 1)
        const offset = (first.getDay() + 6) % 7
        const count = new Date(year, month, 0).getDate()
        const cells = []
        for (let i = 0; i < 7; ++i)
            cells.push({ label: headers[i], header: true, today: false })
        for (let i = 0; i < offset; ++i)
            cells.push({ label: "", header: false, today: false })
        for (let day = 1; day <= count; ++day)
            cells.push({ label: String(day), header: false, today: day === today })
        return cells
    }

    Column {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 8
        anchors.topMargin: 23
        spacing: 8

        Section {
            width: parent.width
            title: "Сеть"
            T { text: "Публичный IP:  " + desk.publicIp; tone: "accent" }
            T { text: "Шлюз:  " + (desk.network.gateway || "") }
            T { text: "DNS:  " + (desk.network.dns || ""); wrapMode: Text.WordWrap; width: parent.width }
            T { text: "Wi-Fi:  " + (desk.network.ssid || "—") }
            T { text: "IP:  " + (desk.network.ip || "") }
            T { text: "Сигнал:  " + ((desk.network.signal >= 0) ? (desk.network.signal + "%") : "—") }
            Rectangle {
                visible: desk.network.signal >= 0
                width: parent.width
                height: 8
                color: "#303030"
                Rectangle {
                    width: parent.width * Math.max(0, Math.min(100, desk.network.signal || 0)) / 100
                    height: parent.height
                    color: "#3a6a64"
                }
            }
            Row {
                width: parent.width
                spacing: 8
                Column {
                    width: (parent.width - 8) / 2
                    spacing: 2
                    T { text: "Down:  " + (desk.network.down || ""); font.pixelSize: 12 }
                    Sparkline { width: parent.width; height: 28; samples: desk.network.downHist; stroke: "#3d8f4a" }
                }
                Column {
                    width: (parent.width - 8) / 2
                    spacing: 2
                    T { text: "Up:  " + (desk.network.up || ""); font.pixelSize: 12 }
                    Sparkline { width: parent.width; height: 28; samples: desk.network.upHist; stroke: "#b85a5a" }
                }
            }
            T { text: "Total down:  " + (desk.network.totalDown || "") + "   Total up:  " + (desk.network.totalUp || ""); font.pixelSize: 11 }
            T { text: "Входящие:  " + desk.inbound + "    Исходящие:  " + desk.outbound }
            Repeater {
                model: desk.connections
                delegate: T {
                    required property var modelData
                    text: modelData.proto + "  " + modelData.peer + "  " + modelData.name
                    font.pixelSize: 10
                    width: 320
                    elide: Text.ElideMiddle
                }
            }
        }

        Section {
            width: parent.width
            title: "Календарь"
            Grid {
                columns: 7
                columnSpacing: 2
                rowSpacing: 1
                Repeater {
                    model: calendarCells()
                    delegate: Item {
                        required property var modelData
                        width: 30
                        height: 16
                        Rectangle {
                            anchors.fill: parent
                            radius: 2
                            color: modelData.today ? "#33c4892a" : "transparent"
                        }
                        T {
                            anchors.centerIn: parent
                            text: modelData.label
                            tone: modelData.today ? "orange" : (modelData.header ? "label" : "value")
                            font.pixelSize: modelData.header ? 10 : 12
                        }
                    }
                }
            }
        }

        Section {
            width: parent.width
            title: "Почта"
            T {
                visible: !desk.mailConfigured
                text: "нет настройки"
            }
            Repeater {
                model: desk.mail
                delegate: Column {
                    required property var modelData
                    width: 320
                    spacing: 0
                    Row {
                        spacing: 0
                        visible: modelData.name === "Gmail"
                        T { text: "G"; color: "#5aa8c4"; font.pixelSize: 16 }
                        T { text: "o"; color: "#b85a62"; font.pixelSize: 16 }
                        T { text: "o"; color: "#a88858"; font.pixelSize: 16 }
                        T { text: "g"; color: "#5aa8c4"; font.pixelSize: 16 }
                        T { text: "l"; color: "#5a9474"; font.pixelSize: 16 }
                        T { text: "e"; color: "#a86a66"; font.pixelSize: 16 }
                    }
                    Row {
                        spacing: 0
                        visible: modelData.name === "Yandex"
                        T { text: "Y"; color: "#c45454"; font.pixelSize: 16 }
                        T { text: "andex"; color: "#c4c4c4"; font.pixelSize: 16 }
                    }
                    T {
                        visible: modelData.name !== "Gmail" && modelData.name !== "Yandex"
                        text: modelData.name
                        tone: "label"
                    }
                    T { text: "Новых писем  " + modelData.countText; tone: "accent" }
                }
            }
        }

        Section {
            width: parent.width
            title: "Погода"
            Row {
                spacing: 8
                WeatherIcon {
                    width: 56
                    height: 56
                    code: desk.weather.icon || ""
                }
                Column {
                    spacing: 0
                    T { text: desk.cityLabel; font.pixelSize: 14 }
                    T {
                        text: desk.weatherNote ? desk.weatherNote
                              : ((desk.weather.description || "") + "  " + (desk.weather.tempText || ""))
                        tone: desk.weatherNote ? "value" : "accent"
                        font.pixelSize: 15
                    }
                }
            }
            T {
                visible: !desk.weatherNote && !!desk.weather.tempText
                text: "ощущается " + desk.weather.feelsText
                      + "   влажность " + desk.weather.humidity + "%"
                      + "   ветер " + desk.weather.windText
                font.pixelSize: 11
                width: parent.width
                wrapMode: Text.WordWrap
            }
            Row {
                spacing: 8
                Repeater {
                    model: desk.forecast
                    delegate: Column {
                        required property var modelData
                        spacing: 1
                        width: 80
                        T { text: modelData.label; tone: "label"; anchors.horizontalCenter: parent.horizontalCenter }
                        WeatherIcon {
                            width: 42
                            height: 42
                            code: modelData.icon || ""
                            anchors.horizontalCenter: parent.horizontalCenter
                        }
                        T { text: modelData.minText; font.pixelSize: 11; anchors.horizontalCenter: parent.horizontalCenter }
                        T { text: modelData.maxText; font.pixelSize: 11; anchors.horizontalCenter: parent.horizontalCenter }
                        T { text: modelData.windText; font.pixelSize: 10; anchors.horizontalCenter: parent.horizontalCenter }
                    }
                }
            }
        }
    }
}
