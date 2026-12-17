import QtQuick

Text {
    property string tone: "value"
    color: tone === "label" ? "#3a6a64"
         : tone === "accent" ? "#8aafbf"
         : tone === "orange" ? "#c4892a"
         : tone === "clock" ? "#c4c4c4"
         : "#7d7d7d"
    font.family: tone === "clock" ? "Impact" : "Liberation Mono"
    font.bold: true
    font.pixelSize: 12
    style: Text.Raised
    styleColor: "#99000000"
}
