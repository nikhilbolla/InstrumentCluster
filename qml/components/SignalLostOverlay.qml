import QtQuick
import Cluster.Ui

// Degraded-state overlay, driven entirely by the backend's signalLost flag.
// The scrim dims live-looking content; the card states the condition. The
// rationale (protocol §5): admitting degradation beats showing stale data.
Item {
    id: overlay

    property bool active: false

    visible: opacity > 0.001
    opacity: active ? 1 : 0
    Behavior on opacity {
        NumberAnimation { duration: 250 }
    }

    Rectangle { // scrim
        anchors.fill: parent
        color: Theme.dark ? "black" : "white"
        opacity: 0.5
    }

    Rectangle { // banner card
        anchors.centerIn: parent
        width: column.width + 64
        height: column.height + 36
        radius: 10
        color: Theme.dialFace
        border.color: Theme.danger
        border.width: 2

        Column {
            id: column
            anchors.centerIn: parent
            spacing: 6

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("NO SIGNAL")
                color: Theme.danger
                font.pixelSize: 34
                font.weight: Font.Bold
                font.letterSpacing: 4
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Vehicle data feed lost — check the simulator")
                color: Theme.textSecondary
                font.pixelSize: 14
            }
        }
    }
}
