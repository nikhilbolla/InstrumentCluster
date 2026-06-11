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

    // Telltale strip — every lamp binds to post-state-machine facts.
    // Qt.resolvedUrl is required: Qt 6 resolves relative URLs where they
    // are *used* (Telltale's Image, in components/), not where assigned.
    Row {
        id: telltales
        readonly property real cell: root.height * 0.09
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.height * 0.07
        spacing: root.width * 0.014

        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/turn.svg"); active: VehicleData.warnings.leftIndicatorLit }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/high_beam.svg"); active: VehicleData.warnings.highBeamOn }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/seatbelt.svg"); active: VehicleData.warnings.seatbelt }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/check_engine.svg"); active: VehicleData.warnings.checkEngine }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/battery.svg"); active: VehicleData.warnings.battery }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/low_fuel.svg"); active: VehicleData.warnings.lowFuel }
        Telltale { width: telltales.cell; height: width; icon: Qt.resolvedUrl("assets/icons/turn.svg"); mirrored: true; active: VehicleData.warnings.rightIndicatorLit }
    }

    Column { // center stack
        anchors.centerIn: parent
        spacing: root.height * 0.06

        GearIndicator { anchors.horizontalCenter: parent.horizontalCenter }

        LevelBar {
            anchors.horizontalCenter: parent.horizontalCenter
            label: qsTr("FUEL")
            unitSuffix: "%"
            value: VehicleData.fuelPercent
            barWidth: root.width * 0.17
            warnActive: VehicleData.warnings.lowFuel
        }

        LevelBar {
            anchors.horizontalCenter: parent.horizontalCenter
            label: qsTr("TEMP")
            unitSuffix: "°C"
            value: VehicleData.coolantTempC
            minValue: 50
            maxValue: 130
            warnAtLow: false // zone marks the hot end; no overheat flag in the catalog
            barWidth: root.width * 0.17
        }
    }

    Rectangle { // primary warning banner — text slot for the arbitration winner
        id: warningBanner
        readonly property bool critical: VehicleData.warnings.primary === WarningManager.Seatbelt
                                         || VehicleData.warnings.primary === WarningManager.Battery
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.height * 0.06
        visible: VehicleData.warnings.primary !== WarningManager.None
        width: bannerText.width + 36
        height: bannerText.height + 14
        radius: height / 2
        color: "transparent"
        border.width: 2
        border.color: bannerText.color

        Text {
            id: bannerText
            anchors.centerIn: parent
            color: warningBanner.critical ? Theme.danger : Theme.warning
            font.pixelSize: root.height * 0.042
            font.weight: Font.DemiBold
            font.letterSpacing: 1
            text: {
                switch (VehicleData.warnings.primary) {
                case WarningManager.Seatbelt: return qsTr("FASTEN SEATBELT")
                case WarningManager.Battery: return qsTr("CHARGING FAULT")
                case WarningManager.CheckEngine: return qsTr("CHECK ENGINE")
                case WarningManager.LowFuel: return qsTr("LOW FUEL")
                default: return ""
                }
            }
        }
    }

    SignalLostOverlay { // last child: stacks above everything it invalidates
        anchors.fill: parent
        active: VehicleData.signalLost
    }
}
