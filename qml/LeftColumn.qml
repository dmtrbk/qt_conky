import QtQuick

Item {
    Column {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 6
        anchors.topMargin: 28
        spacing: 8

        Section {
            width: parent.width
            title: "Система"
            T { text: "Ядро:  " + desk.kernel }
            T { text: "В работе:  " + desk.uptime }
            T { text: "Нагрузка:  " + desk.loadavg }
        }

        Section {
            width: parent.width
            title: "Процессор и память"
            Row {
                width: parent.width
                spacing: 0
                T { text: "Всего"; width: parent.width * 0.2 }
                T { text: "Своб."; width: parent.width * 0.2 }
                T { text: "Буф."; width: parent.width * 0.2 }
                T { text: "Кэш"; width: parent.width * 0.2 }
                T { text: "Занято"; width: parent.width * 0.2 }
            }
            Row {
                width: parent.width
                T { text: desk.memory.total || ""; width: parent.width * 0.2 }
                T { text: desk.memory.free || ""; width: parent.width * 0.2 }
                T { text: desk.memory.buffers || ""; width: parent.width * 0.2 }
                T { text: desk.memory.cached || ""; width: parent.width * 0.2 }
                T { text: desk.memory.used || ""; width: parent.width * 0.2; tone: "accent" }
            }
            Repeater {
                model: desk.cores
                delegate: Column {
                    width: parent ? parent.width : 330
                    required property var modelData
                    spacing: 1
                    T {
                        text: modelData.label + "  " + modelData.mhz + " МГц   "
                              + modelData.load + "%   " + modelData.temp
                    }
                    Sparkline {
                        width: parent.width
                        height: 10
                        samples: modelData.history
                        ceiling: 100
                    }
                }
            }
            T {
                visible: desk.fan !== ""
                text: "Вентилятор:  " + desk.fan
            }
        }

        Section {
            width: parent.width
            title: "Процессы"
            Row {
                width: parent.width
                T { text: "Имя"; width: parent.width * 0.46; tone: "label" }
                T { text: "PID"; width: parent.width * 0.18; tone: "label" }
                T { text: "CPU"; width: parent.width * 0.16; tone: "label" }
                T { text: "Память"; width: parent.width * 0.2; tone: "label" }
            }
            T { text: "Топ CPU"; tone: "label" }
            Repeater {
                model: desk.topCpu
                delegate: Row {
                    required property var modelData
                    width: 330
                    T { text: modelData.name; width: 150; font.pixelSize: 11 }
                    T { text: modelData.pid; width: 58; font.pixelSize: 11 }
                    T { text: modelData.cpu; width: 48; font.pixelSize: 11 }
                    T { text: modelData.mem; width: 70; font.pixelSize: 11; tone: "accent" }
                }
            }
            T { text: "Топ память"; tone: "label" }
            Repeater {
                model: desk.topMem
                delegate: Row {
                    required property var modelData
                    width: 330
                    T { text: modelData.name; width: 150; font.pixelSize: 11 }
                    T { text: modelData.pid; width: 58; font.pixelSize: 11 }
                    T { text: modelData.cpu; width: 48; font.pixelSize: 11 }
                    T { text: modelData.mem; width: 70; font.pixelSize: 11; tone: "accent" }
                }
            }
        }

        Section {
            width: parent.width
            title: "Диски и разделы"
            T { text: (desk.diskio.device || "") + "   запись " + (desk.diskio.write || "") + "   чтение " + (desk.diskio.read || "") }
            Row {
                width: parent.width
                spacing: 4
                Sparkline { width: (parent.width - 4) / 2; height: 12; samples: desk.diskio.writeHist; stroke: "#467f77" }
                Sparkline { width: (parent.width - 4) / 2; height: 12; samples: desk.diskio.readHist; stroke: "#a1ccea" }
            }
            Row {
                width: parent.width
                T { text: ""; width: parent.width * 0.22 }
                T { text: "Своб."; width: parent.width * 0.2; tone: "label"; font.pixelSize: 11 }
                T { text: "Занято"; width: parent.width * 0.2; tone: "label"; font.pixelSize: 11 }
                T { text: "Размер"; width: parent.width * 0.2; tone: "label"; font.pixelSize: 11 }
                T { text: "%"; width: parent.width * 0.18; tone: "label"; font.pixelSize: 11 }
            }
            Repeater {
                model: desk.partitions
                delegate: Row {
                    required property var modelData
                    width: 330
                    spacing: 2
                    T { text: modelData.name; width: 70; font.pixelSize: 11; elide: Text.ElideMiddle }
                    T { text: modelData.free; width: 58; font.pixelSize: 11 }
                    T { text: modelData.used; width: 58; font.pixelSize: 11 }
                    T { text: modelData.size; width: 58; font.pixelSize: 11 }
                    Rectangle {
                        width: 46
                        height: 8
                        color: "#303030"
                        anchors.verticalCenter: parent.verticalCenter
                        Rectangle {
                            width: parent.width * Math.max(0, Math.min(100, modelData.percent)) / 100
                            height: parent.height
                            color: "#467f77"
                        }
                    }
                    T { text: modelData.percent + "%"; width: 36; font.pixelSize: 11; tone: "accent" }
                }
            }
        }

        Section {
            width: parent.width
            title: "Подкачка"
            T { text: "Выделено:  " + (desk.swapMem.total || "") }
            T { text: "Используется:  " + (desk.swapMem.percent || 0) + "%  /  " + (desk.swapMem.used || "") }
        }

        Section {
            width: parent.width
            title: "Батарея"
            T {
                visible: !desk.battery.present
                text: "нет батареи"
            }
            T {
                visible: !!desk.battery.present
                text: "Состояние:  " + (desk.battery.status || "")
            }
            T {
                visible: !!desk.battery.present
                text: "Заряд:  " + (desk.battery.percent || 0) + "%"
                tone: (desk.battery.percent || 0) < 50 ? "accent" : "value"
            }
            Rectangle {
                visible: !!desk.battery.present
                width: parent.width
                height: 8
                color: "#303030"
                Rectangle {
                    width: parent.width * Math.max(0, Math.min(100, desk.battery.percent || 0)) / 100
                    height: parent.height
                    color: (desk.battery.percent || 0) < 50 ? "#a1ccea" : "#467f77"
                }
            }
            T {
                visible: !!desk.battery.present
                text: "Адаптер:  " + (desk.battery.adapter || "")
            }
            T {
                visible: !!desk.battery.present
                text: "Время:  " + (desk.battery.time || "—")
            }
        }
    }
}
