import QtQuick
import Cluster.Backend
import Cluster.Ui

// Composition only: this file arranges components and binds them to the
// backend singleton. Anything that smells like logic belongs in C++.
Window {
    id: root
    width: 1280
    height: 480
    minimumWidth: 960
    minimumHeight: 360
    visible: true
    color: Theme.background
    title: qsTr("Instrument Cluster")

    Shortcut {
        sequence: "T"
        onActivated: Theme.dark = !Theme.dark
    }

    readonly property real dialSize: Math.min(height * 0.86, width * 0.36)

    Gauge { // tachometer
        id: tacho
        anchors.left: parent.left
        anchors.leftMargin: root.width * 0.05
        anchors.verticalCenter: parent.verticalCenter
        width: root.dialSize
        height: root.dialSize
        minValue: 0
        maxValue: 8000
        majorStep: 1000
        minorDivisions: 2
        labelDivisor: 1000
        redlineFrom: 6500
        unit: qsTr("rpm ×1000")
        value: VehicleData.rpm
    }

    Gauge { // speedometer
        id: speedo
        anchors.right: parent.right
        anchors.rightMargin: root.width * 0.05
        anchors.verticalCenter: parent.verticalCenter
        width: root.dialSize
        height: root.dialSize
        minValue: 0
        maxValue: 260
        majorStep: 20
        minorDivisions: 2
        unit: qsTr("km/h")
        value: VehicleData.speedKph

        Text { // digital readout, composed over the generic dial
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height / 2 + speedo.radius * 0.16
            text: VehicleData.signalLost ? "—" : Math.round(VehicleData.speedKph).toString()
            color: Theme.textPrimary
            font.pixelSize: speedo.radius * 0.2
            font.weight: Font.DemiBold
        }
    }
}
