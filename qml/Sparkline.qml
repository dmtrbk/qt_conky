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
        ctx.strokeStyle = stroke
        ctx.lineWidth = 1
        ctx.beginPath()
        for (let j = 0; j < samples.length; ++j) {
            const x = j * (width / (samples.length - 1))
            const y = height - ((Number(samples[j]) || 0) / maxValue) * (height - 2) - 1
            if (j === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.stroke()
    }
}
