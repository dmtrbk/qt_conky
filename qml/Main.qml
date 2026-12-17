import QtQuick
import QtQuick.Window

Window {
    id: shell
    visible: desk.widgetEnabled
    color: "transparent"
    title: "qt_widjet"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnBottomHint | Qt.WindowDoesNotAcceptFocus
           | Qt.WindowTransparentForInput | Qt.NoDropShadowWindowHint

    LeftColumn {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 352
    }
    RightColumn {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 360
    }
    T {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        visible: desk.music !== ""
        text: desk.music
        tone: "clock"
        font.family: "GE Inspira"
        font.pixelSize: 18
        font.bold: false
    }

    SettingsWindow { id: settings }

    Connections {
        target: desk
        function onSettingsRequested() {
            settings.reloadMail()
            settings.show()
            settings.raise()
            settings.requestActivate()
        }
    }
}
