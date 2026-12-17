import QtQuick

Canvas {
    id: canvas
    property var samples: []
    property color stroke: "#3a6a64"
    property real ceiling: 0
    implicitHeight: 12
    onSamplesChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.fillStyle = "#303030"
        ctx.fillRect(0, 0, width, height)
        if (!samples || samples.length < 2)
            return
        let maxValue = ceiling > 0 ? ceiling : 1
        if (ceiling <= 0) {
            for (let i = 0; i < samples.length; ++i)
                maxValue = Math.max(maxValue, Number(samples[i]) || 0)
        }
        const xs = []
        const ys = []
        for (let j = 0; j < samples.length; ++j) {
            xs.push(j * (width / (samples.length - 1)))
            ys.push(height - ((Number(samples[j]) || 0) / maxValue) * (height - 2) - 1)
        }
        ctx.beginPath()
        ctx.moveTo(xs[0], height)
        ctx.lineTo(xs[0], ys[0])
        for (let j = 1; j < samples.length; ++j)
            ctx.lineTo(xs[j], ys[j])
        ctx.lineTo(xs[samples.length - 1], height)
        ctx.closePath()
        ctx.fillStyle = stroke
        ctx.globalAlpha = 0.4
        ctx.fill()
        ctx.globalAlpha = 1
        ctx.beginPath()
        ctx.moveTo(xs[0], ys[0])
        for (let j = 1; j < samples.length; ++j)
            ctx.lineTo(xs[j], ys[j])
        ctx.strokeStyle = stroke
        ctx.lineWidth = 1
        ctx.stroke()
    }
}
