import QtQuick
import Cluster.Backend
import Cluster.Ui

// P R N D strip plus drive-mode tag. Pure presentation: which gear is
// engaged and which mode is selected are backend facts; this file only
// highlights them.
Column {
    id: indicator
    spacing: 2

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 16

        Repeater {
            model: [
                { letter: "P", gear: VehicleData.Park },
                { letter: "R", gear: VehicleData.Reverse },
                { letter: "N", gear: VehicleData.Neutral },
                { letter: "D", gear: VehicleData.Drive },
            ]

            Text {
                readonly property bool current: VehicleData.gear === modelData.gear
                text: modelData.letter
                color: current ? Theme.accent : Theme.textSecondary
                opacity: current ? 1 : 0.5
                font.pixelSize: 28
                font.weight: current ? Font.Bold : Font.Medium
                Behavior on color {
                    ColorAnimation { duration: 150 }
                }
            }
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        visible: VehicleData.driveMode !== VehicleData.Normal
        text: VehicleData.driveMode === VehicleData.Sport ? qsTr("SPORT") : qsTr("ECO")
        color: VehicleData.driveMode === VehicleData.Sport ? Theme.danger : Theme.ok
        font.pixelSize: 14
        font.weight: Font.DemiBold
        font.letterSpacing: 2
    }
}
