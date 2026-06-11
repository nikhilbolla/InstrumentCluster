import QtQuick

// One state-driven lamp. There is deliberately no logic here: `active`
// comes from the warning state machine, already debounced, prioritized
// and cadenced. Colors live in the assets because telltale colors are
// regulated (green/blue/red/amber) and do not follow the day/night theme.
Item {
    id: telltale

    property url icon
    property bool active: false
    property bool mirrored: false // one turn arrow asset serves both sides

    implicitWidth: 36
    implicitHeight: 36

    Image {
        anchors.fill: parent
        source: telltale.icon
        sourceSize.width: width // rasterize the SVG at display size, stays crisp
        sourceSize.height: height
        fillMode: Image.PreserveAspectFit
        mirror: telltale.mirrored
        opacity: telltale.active ? 1 : 0
        // Short fade softens the 1.4 Hz blink without blurring its rhythm.
        Behavior on opacity {
            NumberAnimation { duration: 60 }
        }
    }
}
