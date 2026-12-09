// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes
import Makara

// Rotating three-quarter ring (proto.css .spinner): 16 px / 2 px stroke, `large` 32 px / 3 px; one turn per
// Theme.motionSpinner. Decorative: the surrounding text says what is loading.
Item {
    id: spinner

    property bool large: false
    property color color: Theme.colorAccent
    readonly property alias running: spin.running
    readonly property int stroke: spinner.large ? Theme.spinnerStrokeLg : Theme.spinnerStroke

    implicitWidth: spinner.large ? Theme.spinnerSizeLg : Theme.spinnerSize
    implicitHeight: spinner.implicitWidth
    Accessible.ignored: true

    Shape {
        id: shape

        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: spinner.color
            strokeWidth: spinner.stroke
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap

            PathAngleArc {
                centerX: shape.width / 2
                centerY: shape.height / 2
                radiusX: (shape.width - spinner.stroke) / 2
                radiusY: (shape.height - spinner.stroke) / 2
                startAngle: 0
                sweepAngle: 270
            }
        }

        RotationAnimator on rotation {
            id: spin

            from: 0
            to: 360
            duration: Theme.motionSpinner
            loops: Animation.Infinite
            running: spinner.visible
        }
    }
}
