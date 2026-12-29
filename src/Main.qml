import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 550
    minimumWidth: 640
    minimumHeight: 460
    visible: true
    title: "Discport"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    readonly property var s: backend.state
    readonly property var t: s.transfer || ({})
    readonly property color surface: Qt.tint(theme.background,Qt.alpha(theme.foreground,.064))
    readonly property color line: Qt.alpha(theme.foreground,.16)
    readonly property color muted: Qt.alpha(theme.foreground,.76)
    readonly property color good: theme.colors.green || theme.accent
    function gb(n) { return (Number(n||0)/1e9).toLocaleString(Qt.locale(),'f',1)+" GB" }
    function toggleMode() { backend.run("mode",[s.mode==="movies"?"episodes":"movies"]) }
    function repeatMode() { backend.run("rerip",[s.rerip==="enabled"?"disabled":"enabled"]) }
    Shortcut { sequence: "M"; onActivated: win.toggleMode() }
    Shortcut { sequence: "R"; onActivated: win.repeatMode() }
    Shortcut { sequence: "D"; onActivated: destination.open() }
    Shortcut { sequence: "Space"; onActivated: backend.run(win.s.running?"transfer":"start") }

    component ActionButton: Button {
        id: ctl
        property bool primary: false
        implicitHeight: 38
        leftPadding: 15
        rightPadding: 15
        topInset: 0
        bottomInset: 0
        font.capitalization: Font.MixedCase
        font.weight: Font.DemiBold
        background: Rectangle {
            radius: theme.radius
            color: ctl.primary?theme.accent:Qt.alpha(theme.foreground,ctl.hovered?.17:.065)
            border.color: ctl.visualFocus?theme.foreground:ctl.primary?"transparent":win.line
            opacity: ctl.down?.6:1
        }
        contentItem: Label {
            text: ctl.text
            font: ctl.font
            color: ctl.primary?theme.accentForeground:theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
    component Caption: Label {
        color: win.muted
        font.pointSize: 10
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component Heading: Label {
        font.pointSize: 15
        font.weight: Font.DemiBold
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component Meter: Rectangle {
        property real fraction: 0
        Layout.fillWidth: true
        implicitHeight: 6
        color: win.line
        radius: Math.min(3,theme.radius)
        Rectangle {
            height: parent.height
            width: parent.width*Math.min(1,parent.fraction)
            color: theme.accent
            radius: parent.radius
        }
    }

    ScrollView {
        id: viewport
        anchors.fill: parent
        contentWidth: availableWidth
        contentHeight: page.implicitHeight+28
        clip: true
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            id: page
            width: viewport.availableWidth-56
            x: 28
            y: 22
            spacing: 16
            RowLayout {
                spacing: 12
                Image { source: "qrc:/discport.svg"; sourceSize: Qt.size(48,48) }
                Heading { text: "Discport"; font.pointSize: 21; objectName: "brand" }
                Item { Layout.fillWidth: true }
                Caption { text: qsTr("%1 free locally").arg(win.gb(win.s.free)) }
                ActionButton { text: qsTr("Shortcuts"); onClicked: help.open() }
            }
            Label {
                Layout.fillWidth: true
                visible: text.length>0
                text: backend.error
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: theme.colors.red || theme.accent
            }
            RowLayout {
                spacing: 8
                Heading { text: qsTr("Disc drives"); Layout.fillWidth: true }
                ActionButton {
                    text: qsTr("Movies"); primary: win.s.mode==="movies"
                    onClicked: backend.run("mode",["movies"])
                }
                ActionButton {
                    text: qsTr("Episodes"); primary: win.s.mode==="episodes"
                    onClicked: backend.run("mode",["episodes"])
                }
                ActionButton {
                    text: win.s.rerip==="enabled"?qsTr("Re-rip on"):qsTr("Re-rip off")
                    onClicked: win.repeatMode()
                }
            }
            RowLayout {
                visible: win.s.canStop===true
                Caption { text: qsTr("Watching for new discs in the background"); Layout.fillWidth: true }
                ActionButton { text: qsTr("Stop watching"); onClicked: backend.run("stop") }
            }
            RowLayout {
                visible: win.s.running===false
                Caption { text: qsTr("Automatic ripping is stopped."); Layout.fillWidth: true }
                ActionButton { text: qsTr("Start ripping"); primary: true; onClicked: backend.run("start") }
            }
            Caption { visible: !win.s.drives?.length; text: win.s.drives?qsTr("No optical drives detected"):qsTr("Reading drive status…") }
            GridLayout {
                Layout.fillWidth: true
                columns: viewport.width>760?2:1
                uniformCellWidths: true
                columnSpacing: 14
                rowSpacing: 12
                Repeater {
                    model: win.s.drives || []
                    delegate: Rectangle {
                        id: card
                        required property var modelData
                        readonly property var d: modelData
                        readonly property bool rescue: d.stage==="Rescue?"
                        readonly property bool idle: d.stage.startsWith("Waiting for") && d.stage!=="Waiting for drive status"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        implicitHeight: details.implicitHeight+38
                        color: win.surface
                        border.color: rescue?theme.accent:win.line
                        radius: theme.radius
                        ColumnLayout {
                            id: details
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 19 }
                            spacing: 12
                            RowLayout {
                                spacing: 15
                                Rectangle {
                                    implicitWidth: 58; implicitHeight: 58; radius: 29
                                    gradient: Gradient {
                                        GradientStop { position: 0; color: theme.accent }
                                        GradientStop { position: .55; color: Qt.alpha(theme.accent,.25) }
                                        GradientStop { position: 1; color: theme.accent }
                                    }
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 23; height: 23; radius: 12
                                        color: theme.background
                                        border.width: 4; border.color: theme.foreground
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Caption { text: card.d.drive; color: theme.accent }
                                    Heading {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: card.idle?qsTr("Waiting for disc"):card.d.name || card.d.stage
                                    }
                                }
                            }
                            Meter { visible: !card.idle && !card.rescue; fraction: card.d.fraction || 0 }
                            Caption {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                wrapMode: Text.Wrap
                                text: card.d.message || (card.idle?qsTr("Insert a disc to start automatically"):card.d.stage)
                            }
                            Caption {
                                visible: card.d.stage==="Ripping"
                                text: qsTr("%1%   ·   %2 of %3   ·   %4 MB/s").arg(Math.round((card.d.fraction||0)*100)).arg(win.gb(card.d.written)).arg(win.gb(card.d.size)).arg(((card.d.written||0)/Math.max(1,card.d.elapsed||1)/1e6).toFixed(1))
                            }
                            RowLayout {
                                visible: card.rescue
                                ActionButton { text: qsTr("Recover disc"); primary: true; onClicked: backend.run("rescue",[card.d.request,"yes"]) }
                                ActionButton { text: qsTr("Eject"); onClicked: backend.run("rescue",[card.d.request,"no"]) }
                            }
                        }
                    }
                }
            }
            RowLayout {
                Layout.topMargin: 6
                Heading { text: qsTr("Transfers"); Layout.fillWidth: true }
                ActionButton { text: qsTr("Destination"); onClicked: destination.open() }
                ActionButton { text: qsTr("Transfer now"); primary: true; onClicked: backend.run("transfer") }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: summary.implicitHeight+40
                color: win.surface
                border.color: win.line
                radius: theme.radius
                ColumnLayout {
                    id: summary
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 20 }
                    spacing: 13
                    RowLayout {
                        spacing: 10
                        Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: win.t.online?win.good:win.muted }
                        Label {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: win.t.title || qsTr("Checking storage…")
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Caption { text: win.t.space || "" }
                    }
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: win.line }
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: win.t.active?win.t.stage+"  ·  "+win.t.active:win.t.online===false?qsTr("Storage unavailable"):win.t.queue?.length?qsTr("Ready to transfer"):qsTr("Waiting for completed rips")
                    }
                    Meter { visible: !!win.t.active; fraction: win.t.fraction || 0 }
                    Caption {
                        text: qsTr("%1 queued   ·   %2 verified this boot   ·   %3 uploaded").arg(win.t.queue?.length||0).arg(win.t.verified||0).arg(win.gb(win.t.uploaded))
                    }
                    Caption {
                        visible: !!win.t.active
                        text: qsTr("%1%   ·   About %2 remaining").arg(Math.round((win.t.fraction||0)*100)).arg(win.t.remaining||"")
                    }
                    Repeater {
                        model: win.t.queue || []
                        delegate: RowLayout {
                            required property var modelData
                            Caption { Layout.fillWidth: true; Layout.minimumWidth: 0; text: parent.modelData.name }
                            Caption { text: win.gb(parent.modelData.size) }
                        }
                    }
                }
            }
            Heading { text: qsTr("Recent rips"); visible: !!win.s.history?.length }
            Repeater {
                model: win.s.history || []
                delegate: RowLayout {
                    required property var modelData
                    Caption { Layout.fillWidth: true; Layout.minimumWidth: 0; text: parent.modelData.title }
                    Caption { text: parent.modelData.result; color: text==="Done"?win.good:theme.accent }
                }
            }
            Item { implicitHeight: 40 }
        }
    }
    Popup {
        id: destination
        objectName: "destination"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: win.line }
        ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: 12
            Heading { text: qsTr("Transfer destination") }
            Label {
                Layout.preferredWidth: 380
                wrapMode: Text.Wrap
                text: qsTr("Applies to queued and future rips. Active transfers finish as started. Mac copies pause below 5 GB free.")
            }
            ActionButton { text: "JellyPlex 1TB + Mac Rips"; primary: win.t.destination==="mac"; onClicked: { backend.run("destination",["1"]); destination.close() } }
            ActionButton { text: qsTr("JellyPlex 1TB only"); primary: win.t.destination==="movies"; onClicked: { backend.run("destination",["2"]); destination.close() } }
        }
    }
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Start ripping or transfer now") },
                    { keys: "M", action: qsTr("Switch rip mode") },
                    { keys: "R", action: qsTr("Toggle re-rip") },
                    { keys: "D", action: qsTr("Destination") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
