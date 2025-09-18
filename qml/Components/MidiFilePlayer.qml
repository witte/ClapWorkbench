import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Nodes 1.0


MidiFilePlayerGui
{
    id: control

    width: parent.width
    height: 24

    Button
    {
        width: 24
        height: 24

        visible: control.containsMouse

        // opacity: control.node?.isByPassed? 0.4 : 1
        onPressed: openMidiFileFileDialog.open()
    }

    TextInput
    {
        id: input

        y: 4
        width: contentWidth
        height: contentHeight
        anchors.horizontalCenter: parent.horizontalCenter

        text: node.name

        color: "#dddddd"

        onEditingFinished: node.name = text
    }

    FileDialog
    {
        id: openMidiFileFileDialog

        nameFilters: ["Midi files (*.mid)"]
        fileMode: FileDialog.OpenFile

        onAccepted: control.node.filePath = selectedFile
    }
}
