import QtQuick
import QtQuick.Controls.impl
import QtQuick.Templates as T


MouseArea
{
    id: control

    width: 86
    height: 26

    onWheel: function(event)
    {
        audioEngine.bpm += event.angleDelta.y * 0.01
    }

    Rectangle
    {
        anchors.fill: parent

        color: "#aA262A2E"
    }

    TextInput
    {
        id: input

        anchors.fill: parent

        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter

        text: audioEngine.bpm.toFixed(2)

        color: "#dddddd"

        onEditingFinished:
        {
            audioEngine.bpm = text
            input.focus = false
        }
    }
}
