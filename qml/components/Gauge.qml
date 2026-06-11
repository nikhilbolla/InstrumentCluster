import QtQuick
import Cluster.Ui

// Generic automotive dial gauge.
//
// Rendering is split for performance: the face (disc, arcs, ticks, numerals)
// is a Canvas that repaints only on resize or theme change, while the needle
// is a plain item rotated by a scene-graph transform. Steady-state value
// updates therefore rasterize nothing — the 60 fps path is GPU-only.
//
// The needle chases its target through a SmoothedAnimation rather than a
// NumberAnimation: with a 50 Hz data feed the target moves before any fixed
// duration animation could finish, and SmoothedAnimation tracks a moving
// target at constant velocity without restart artifacts.
Item {
    id: gauge

    property real value: 0
    // Configuration below is assumed static after creation (the face does
    // not watch it for repaints; only size and theme trigger one).
    property real minValue: 0
    property real maxValue: 100
    property real majorStep: 10    // value units between numbered ticks
    property int minorDivisions: 2 // minor intervals per major interval
    property real labelDivisor: 1  // 1000 on a tachometer -> labels "0".."8"
    property real redlineFrom: NaN // start of the warning zone, NaN = none
    property string unit: ""

    // Dial geometry: 0 degrees points up, angles grow clockwise.
    readonly property real startAngle: -130
    readonly property real endAngle: 130
    readonly property real radius: Math.min(width, height) / 2
    readonly property real clampedValue: Math.max(minValue, Math.min(maxValue, value))
    readonly property real needleAngle: startAngle + (clampedValue - minValue)
                                        / (maxValue - minValue) * (endAngle - startAngle)

    Canvas {
        id: face
        anchors.fill: parent

        Connections {
            target: Theme
            function onDarkChanged() { face.requestPaint() }
        }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = width / 2
            const cy = height / 2
            const r = gauge.radius
            if (r < 1)
                return

            function rad(angleDeg) { return (angleDeg - 90) * Math.PI / 180 }
            function pt(angleDeg, rr) {
                return { x: cx + rr * Math.cos(rad(angleDeg)),
                         y: cy + rr * Math.sin(rad(angleDeg)) }
            }
            function angleOf(v) {
                return gauge.startAngle + (v - gauge.minValue)
                        / (gauge.maxValue - gauge.minValue)
                        * (gauge.endAngle - gauge.startAngle)
            }

            // Face disc and bezel ring
            ctx.beginPath()
            ctx.arc(cx, cy, r * 0.98, 0, 2 * Math.PI)
            ctx.fillStyle = Theme.dialFace
            ctx.fill()
            ctx.lineWidth = r * 0.02
            ctx.strokeStyle = Theme.bezel
            ctx.stroke()

            // Scale track
            ctx.beginPath()
            ctx.arc(cx, cy, r * 0.86, rad(gauge.startAngle), rad(gauge.endAngle), false)
            ctx.lineWidth = r * 0.015
            ctx.strokeStyle = Theme.track
            ctx.stroke()

            // Warning (redline) zone on top of the track
            if (!isNaN(gauge.redlineFrom)) {
                ctx.beginPath()
                ctx.arc(cx, cy, r * 0.86, rad(angleOf(gauge.redlineFrom)),
                        rad(gauge.endAngle), false)
                ctx.lineWidth = r * 0.045
                ctx.strokeStyle = Theme.danger
                ctx.stroke()
            }

            // Ticks — integer loop so float accumulation can't drift the scale
            const majors = Math.round((gauge.maxValue - gauge.minValue) / gauge.majorStep)
            const steps = majors * gauge.minorDivisions
            const minorStep = gauge.majorStep / gauge.minorDivisions
            for (let i = 0; i <= steps; ++i) {
                const v = gauge.minValue + i * minorStep
                const isMajor = i % gauge.minorDivisions === 0
                const inRed = !isNaN(gauge.redlineFrom) && v >= gauge.redlineFrom
                const a = angleOf(v)
                const p1 = pt(a, r * (isMajor ? 0.78 : 0.82))
                const p2 = pt(a, r * 0.86)
                ctx.beginPath()
                ctx.moveTo(p1.x, p1.y)
                ctx.lineTo(p2.x, p2.y)
                ctx.lineWidth = isMajor ? r * 0.014 : r * 0.007
                ctx.strokeStyle = inRed ? Theme.danger : Theme.tick
                ctx.stroke()
            }

            // Numerals
            ctx.fillStyle = Theme.textPrimary
            ctx.font = `${Math.round(r * 0.13)}px sans-serif`
            ctx.textAlign = "center"
            ctx.textBaseline = "middle"
            for (let m = 0; m <= majors; ++m) {
                const v = gauge.minValue + m * gauge.majorStep
                const p = pt(angleOf(v), r * 0.64)
                ctx.fillText(Math.round(v / gauge.labelDivisor).toString(), p.x, p.y)
            }
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height / 2 + gauge.radius * 0.48
        text: gauge.unit
        color: Theme.textSecondary
        font.pixelSize: Math.max(10, gauge.radius * 0.09)
    }

    Rectangle {
        id: needle
        readonly property real tipLength: gauge.radius * 0.72
        readonly property real tailLength: gauge.radius * 0.12

        width: Math.max(2, gauge.radius * 0.022)
        height: tipLength + tailLength
        radius: width / 2
        color: Theme.needle
        antialiasing: true
        x: gauge.width / 2 - width / 2
        y: gauge.height / 2 - tipLength

        transform: Rotation {
            origin.x: needle.width / 2
            origin.y: needle.tipLength // pivot on the dial center, tail past it
            angle: gauge.needleAngle
            Behavior on angle {
                SmoothedAnimation { velocity: 360 } // deg/s — full sweep in ~0.7 s
            }
        }
    }

    Rectangle { // hub covering the needle pivot
        anchors.centerIn: parent
        width: gauge.radius * 0.16
        height: width
        radius: width / 2
        color: Theme.hub
        border.color: Theme.bezel
        border.width: Math.max(1, gauge.radius * 0.008)
    }
}
