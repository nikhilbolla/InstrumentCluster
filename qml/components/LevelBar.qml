import QtQuick
import Cluster.Ui

// Horizontal level bar with a marked warning zone. The warning *decision*
// (warnActive) belongs to the backend; the bar only draws where the zone
// sits and renders the state it is given.
Item {
    id: bar

    property string label: ""
    property string unitSuffix: ""
    property real value: 0
    property real minValue: 0
    property real maxValue: 100
    property bool warnAtLow: true // zone at the empty end (fuel) or hot end (temp)
    property real warnFraction: 0.15
    property bool warnActive: false
    property real barWidth: 200

    readonly property real fraction: Math.max(0, Math.min(1, (value - minValue) / (maxValue - minValue)))

    implicitWidth: barWidth
    implicitHeight: caption.height + 6 + 8

    Row {
        id: caption
        width: bar.barWidth
        Text {
            width: parent.width / 2
            text: bar.label
            color: Theme.textSecondary
            font.pixelSize: 13
            font.letterSpacing: 1
        }
        Text {
            width: parent.width / 2
            horizontalAlignment: Text.AlignRight
            text: Math.round(bar.value) + bar.unitSuffix
            color: bar.warnActive ? Theme.danger : Theme.textPrimary
            font.pixelSize: 13
        }
    }

    Rectangle { // track
        id: track
        anchors.top: caption.bottom
        anchors.topMargin: 6
        width: bar.barWidth
        height: 8
        radius: height / 2
        color: Theme.track

        Rectangle { // warning zone marker
            x: bar.warnAtLow ? 0 : parent.width * (1 - bar.warnFraction)
            width: parent.width * bar.warnFraction
            height: parent.height
            radius: parent.radius
            color: Theme.danger
            opacity: 0.35
        }

        Rectangle { // fill
            width: parent.width * bar.fraction
            height: parent.height
            radius: parent.radius
            color: bar.warnActive ? Theme.danger : Theme.accent
            Behavior on width {
                NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
            }
        }
    }
}
