import QtQuick

Image {
    property string code: ""
    source: code.length > 0 ? "https://openweathermap.org/img/wn/" + code + "@2x.png" : ""
    fillMode: Image.PreserveAspectFit
    asynchronous: true
    smooth: true
    mipmap: true
    sourceSize.width: 128
    sourceSize.height: 128
}
