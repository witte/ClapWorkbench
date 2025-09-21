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
        x: 1
        y: 1
        width: 23
        height: 23

        visible: control.containsMouse

        opacity: 0.1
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
