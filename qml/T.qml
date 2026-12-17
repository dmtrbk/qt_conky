import QtQuick

Text {
    property string tone: "value"
    color: tone === "label" ? "#467f77"
         : tone === "accent" ? "#a1ccea"
         : tone === "orange" ? "#FFA300"
         : tone === "clock" ? "#EAEAEA"
         : "#979797"
    font.family: tone === "clock" ? "Impact" : "Liberation Mono"
    font.bold: true
    font.pixelSize: 12
    style: Text.Raised
    styleColor: "#99000000"
}
