import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window 2.2
import QtQuick.Dialogs
import ClapWorkbench
import "./Components" as O


Rectangle
{
    id: mainControl

    anchors.fill: parent

    focus: true

    color: "#e7e6e1"

    Component
    {
        // we need this to be here because we can't instantiate a ChannelStrip that
        // can potentially also have ChannelStrip's in it
        id: channelStripDelegate

        ChannelStrip { node: modelData; height: parent?.height }
    }

    TopBar
    {
        id: topBar

        anchors.left: parent.left
        anchors.right: parent.right
    }

    ChannelStrip
    {
        node: audioEngine.rootNode

        anchors.top: topBar.bottom
        anchors.right: parent.right
        anchors.bottom: parent.bottom
    }

    FileDialog
    {
        id: loadSessionFileDialog

        nameFilters: ["Session files (*.js)"]
        fileMode: FileDialog.OpenFile

        onAccepted: app.loadSession(selectedFile)
    }

    FileDialog
    {
        id: saveSessionAsFileDialog

        nameFilters: ["Session files (*.js)"]
        fileMode: FileDialog.SaveFile
        defaultSuffix: "js"

        onAccepted: app.saveSession(selectedFile)
    }

    function openLoadSessionDialog()
    {
        loadSessionFileDialog.open()
    }

    function openSaveSessionAsDialog()
    {
        saveSessionAsFileDialog.open()
    }
}
