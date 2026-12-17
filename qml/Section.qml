import QtQuick

Column {
    id: root
    default property alias content: body.data
    property string title: ""
    spacing: 2
    width: parent ? parent.width : 320

    T {
        text: root.title
        tone: "label"
        font.pixelSize: 13
    }
    Rectangle {
        width: root.width
        height: 1
        color: "#3a6a64"
    }
    Column {
        id: body
        width: root.width
        spacing: 1
    }
}
