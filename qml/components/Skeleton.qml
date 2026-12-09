// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Loading placeholder (docs/03-design.md, QML rule 4): surface-3 block whose opacity pulses 1 <-> 0.5, one way per
// Theme.motionSkeleton (no shimmer). Give it the size of what it stands for.
Rectangle {
    id: skeleton

    readonly property alias running: pulse.running
    readonly property alias pulse: pulse

    color: Theme.colorBgSurface3
    radius: Theme.radiusSm
    Accessible.ignored: true

    SequentialAnimation {
        id: pulse

        running: skeleton.visible
        loops: Animation.Infinite
        onRunningChanged: {
            if (!pulse.running)
                skeleton.opacity = 1;
        }

        OpacityAnimator {
            target: skeleton
            from: 1
            to: Theme.skeletonOpacityMin
            duration: Theme.motionSkeleton
            easing.type: Theme.easeInOut
        }

        OpacityAnimator {
            target: skeleton
            from: Theme.skeletonOpacityMin
            to: 1
            duration: Theme.motionSkeleton
            easing.type: Theme.easeInOut
        }
    }
}
