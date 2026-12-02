import QtQuick

Item {
    id: root
    required property var theme
    property real progress: 0.0
    property real smoothProgress: 0.0

    implicitHeight: 26
    height: 26

    Behavior on smoothProgress {
        NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
    }

    onProgressChanged: smoothProgress = Math.max(0.0, Math.min(1.0, progress))

    readonly property real padR: 11.0
    readonly property real usableW: Math.max(1.0, width - padR * 2.0)
    readonly property real fillX: padR + usableW * smoothProgress

    // Track background
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: 12
        radius: 6
        color: theme.surfaceContainerHigh
    }

    // Gradient progress fill (zero per-frame Canvas rasterization)
    Item {
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(12, Math.min(parent.width, root.fillX))
        height: 12
        clip: true

        Rectangle {
            width: root.width
            height: 12
            radius: 6
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: theme.primary }
                GradientStop { position: 1.0; color: theme.tertiary }
            }
        }
    }

    // Cute cat paw badge riding at progress head (painted once per theme change)
    Rectangle {
        id: pawKnob
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(parent.width - width, root.fillX - root.padR))
        width: 22
        height: 22
        radius: 11
        color: theme.primary

        Canvas {
            id: pawCanvas
            anchors.fill: parent
            Connections {
                target: root.theme
                function onInkOnPrimaryChanged() { pawCanvas.requestPaint() }
                function onDarkChanged() { pawCanvas.requestPaint() }
            }
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                var cx = width / 2.0
                var cy = height / 2.0
                var padR = 11.0
                ctx.fillStyle = theme.inkOnPrimary
                ctx.beginPath()
                ctx.arc(cx, cy + padR * 0.14, padR * 0.34, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(cx - padR * 0.34, cy - padR * 0.22, padR * 0.15, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(cx, cy - padR * 0.34, padR * 0.16, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(cx + padR * 0.34, cy - padR * 0.22, padR * 0.15, 0, Math.PI * 2)
                ctx.fill()
            }
        }
    }
}
