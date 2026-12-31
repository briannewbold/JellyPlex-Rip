import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import JellyPlex.Stream 1.0

ApplicationWindow {
    id: window
    width: 1080
    height: 760
    minimumWidth: 670
    minimumHeight: 550
    visible: true
    title: "JellyPlex Stream"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool canRecord: backend.hasFrame && !backend.stopping
    readonly property bool canConfigure: !backend.recording && !backend.stopping

    function toggleRecording() {
        if (backend.recording)
            backend.stop()
        else if (canRecord)
            backend.start(filename.text, audio.currentIndex)
    }

    onClosing: function(event) {
        event.accepted = !backend.recording && !backend.copying
        if (!event.accepted)
            closeDialog.open()
    }

    Shortcut { sequence: "Ctrl+R"; onActivated: window.toggleRecording() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: window.close() }
    Shortcut { sequence: "F1"; onActivated: shortcuts.open() }

    Dialog {
        id: closeDialog
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok
        title: qsTr("Capture in progress")
        Label { text: qsTr("Finish recording or let the archive copy complete before closing.") }
    }

    Dialog {
        id: shortcuts
        objectName: "shortcuts"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok
        title: qsTr("Keyboard shortcuts")
        Label { text: qsTr("Ctrl+R  Start or stop recording\nCtrl+Q  Close\nF1  Show shortcuts") }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: window.title
                    font.pixelSize: 26
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Refresh devices")
                    Material.roundedScale: theme.radius
                    enabled: window.canConfigure
                    onClicked: {
                        backend.refresh()
                        video.currentIndex = video.count ? 0 : -1
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#101114"
                radius: theme.radius
                clip: true
                CapturePreview {
                    anchors.fill: parent
                    source: backend
                }
                Label {
                    anchors.centerIn: parent
                    width: parent.width - 48
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    visible: !backend.hasFrame
                    color: "#e5e5e5"
                    text: backend.status
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 12
                rowSpacing: 0
                Label { text: qsTr("Video device") }
                Label { text: qsTr("Capture mode") }
                Label { text: qsTr("Audio input") }
                ComboBox {
                    id: video
                    Layout.fillWidth: true
                    Layout.preferredWidth: 240
                    Material.roundedScale: theme.radius
                    enabled: window.canConfigure
                    model: backend.devices
                    onActivated: backend.selectDevice(currentIndex)
                }
                ComboBox {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 230
                    Material.roundedScale: theme.radius
                    enabled: window.canConfigure
                    model: backend.modes
                    onActivated: backend.selectMode(currentIndex)
                }
                ComboBox {
                    id: audio
                    Layout.fillWidth: true
                    Layout.preferredWidth: 210
                    Material.roundedScale: theme.radius
                    enabled: window.canConfigure
                    model: backend.audio
                    Connections {
                        target: backend
                        function onAudioChanged() { audio.currentIndex = backend.defaultAudio }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: filename
                    Layout.fillWidth: true
                    Material.roundedScale: theme.radius
                    placeholderText: qsTr("Filename (leave blank for date and time)")
                    enabled: !backend.recording
                    selectByMouse: true
                }
                Button {
                    id: recordButton
                    objectName: "recordButton"
                    Material.roundedScale: theme.radius
                    text: backend.recording ? qsTr("Stop and save") : qsTr("Start recording")
                    enabled: !backend.stopping && (backend.recording || window.canRecord)
                    highlighted: true
                    contentItem: Label {
                        text: recordButton.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: recordButton.enabled ? theme.accentForeground : theme.foreground
                    }
                    onClicked: window.toggleRecording()
                }
            }

            Label {
                Layout.fillWidth: true
                text: backend.status
                visible: backend.hasFrame
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Local folder  %1").arg(backend.localFolder)
                        elide: Text.ElideMiddle
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        visible: text.length > 0
                        text: backend.saved
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: backend.archiveStatus
                    }
                }
                Button {
                    text: qsTr("Retry archive")
                    Material.roundedScale: theme.radius
                    enabled: !backend.copying
                    onClicked: backend.retryArchive()
                }
            }
        }
    }
}
