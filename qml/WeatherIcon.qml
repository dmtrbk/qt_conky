import QtQuick

Canvas {
    id: icon
    property string code: ""
    onCodeChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        if (!code)
            return
        const kind = code.substring(0, 2)
        const night = code.endsWith("n")
        const w = width
        const h = height
        function cloud(y) {
            ctx.fillStyle = "#c5ced6"
            ctx.beginPath()
            ctx.ellipse(w * 0.42, y, w * 0.22, h * 0.16, 0, 0, Math.PI * 2)
            ctx.ellipse(w * 0.62, y + 1, w * 0.18, h * 0.14, 0, 0, Math.PI * 2)
            ctx.fill()
        }
        if (kind === "01" || kind === "02") {
            if (night) {
                ctx.fillStyle = "#e8eef5"
                ctx.beginPath()
                ctx.arc(w * 0.48, h * 0.42, w * 0.18, 0.4, Math.PI * 1.7)
                ctx.fill()
            } else {
                ctx.fillStyle = "#FFA300"
                ctx.beginPath()
                ctx.arc(w * 0.4, h * 0.4, w * 0.16, 0, Math.PI * 2)
                ctx.fill()
            }
        }
        if (kind !== "01")
            cloud(kind === "02" ? h * 0.62 : h * 0.48)
        if (kind === "09" || kind === "10" || kind === "11") {
            ctx.strokeStyle = "#7eb6d8"
            ctx.lineWidth = 1.4
            for (let i = 0; i < 3; ++i) {
                ctx.beginPath()
                ctx.moveTo(w * (0.32 + i * 0.16), h * 0.68)
                ctx.lineTo(w * (0.26 + i * 0.16), h * 0.9)
                ctx.stroke()
            }
        }
        if (kind === "11") {
            ctx.strokeStyle = "#FFA300"
            ctx.beginPath()
            ctx.moveTo(w * 0.55, h * 0.62)
            ctx.lineTo(w * 0.46, h * 0.78)
            ctx.lineTo(w * 0.58, h * 0.78)
            ctx.lineTo(w * 0.48, h * 0.96)
            ctx.stroke()
        }
        if (kind === "13") {
            ctx.fillStyle = "#e8eef5"
            for (let i = 0; i < 3; ++i) {
                ctx.beginPath()
                ctx.arc(w * (0.32 + i * 0.16), h * 0.8, 1.6, 0, Math.PI * 2)
                ctx.fill()
            }
        }
        if (kind === "50") {
            ctx.strokeStyle = "#9aa7b2"
            ctx.lineWidth = 1.5
            for (let i = 0; i < 3; ++i) {
                ctx.beginPath()
                ctx.moveTo(w * 0.18, h * (0.35 + i * 0.18))
                ctx.lineTo(w * 0.82, h * (0.35 + i * 0.18))
                ctx.stroke()
            }
        }
    }
}
