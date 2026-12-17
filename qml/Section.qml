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
        color: "#467f77"
    }
    Column {
        id: body
        width: root.width
        spacing: 1
    }
}
