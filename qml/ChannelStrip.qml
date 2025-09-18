import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Nodes 1.0
import "Components" as O


NodeGui
{
    id: control

    property int insertHeight: 20

    width: nodeChannels.visible? nodeChannels.width + 151 : 151

    Rectangle
    {
        anchors.fill: parent

        color: "#404b56"
        border.color: "#30373f"
        border.width: 1
    }

    Row
    {
        id: nodeChannels

        spacing: 0
        layoutDirection: Qt.RightToLeft
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6

        Repeater
        {
            model: node.channels

            delegate: DelegateChooser
            {
                id: chooser
                role: "type"

                DelegateChoice
                {
                    roleValue: 1
                    delegate: channelStripDelegate
                }

                DelegateChoice
                {
                    roleValue: 3
                    delegate: O.MidiFilePlayer
                    {
                        node: modelData
                    }
                }
            }
        }
    }

    Item
    {
        id: mainChannel

        width: 151
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        TextInput
        {
            id: input

            y: 4
            width: parent.width
            height: contentHeight

            horizontalAlignment: Text.AlignHCenter

            text: control.node.name

            color: "#dddddd"

            onEditingFinished:
            {
                control.node.name = text
                input.focus = false
            }
        }

        Rectangle
        {
            width: parent.width
            height: childrenRect.height + 4

            anchors.top: parent.top
            anchors.topMargin: 24
            anchors.horizontalCenter: parent.horizontalCenter

            clip: true

            color: "#3b4750"
            border.color: "#aA262A2E"
            border.width: 1

            focusPolicy: Qt.NoFocus

            Column
            {
                id: pluginSlots
                width: 151
                height: 260

                Repeater
                {
                    model: control.node.nodes

                    // delegate: Rectangle
                    // {
                    //     anchors.margins: 2
                    //     // channelStrip: control.node
                    //     width: 151
                    //     height: 24
                    //
                    //     color: "#ff0000"
                    //
                    //     Rectangle {
                    //         anchors.fill: parent
                    //         anchors.margins: 2
                    //
                    //         color: "#00ff00"
                    //     }
                    //
                    //     Component.onCompleted: console.log(`node: `)
                    // }

                    delegate: DelegateChooser
                    {
                        id: nodeSlotChooser
                        role: "type"

                        DelegateChoice
                        {
                            roleValue: 2
                            delegate: O.PluginSlot
                            {
                                node: modelData

                                channelStrip: control.node
                                width: pluginSlots.width
                                height: 24
                            }
                        }

                        DelegateChoice
                        {
                            roleValue: 3
                            delegate: O.MidiFilePlayer
                            {
                                node: modelData
                                Component.onCompleted: console.log(`node: ${node}`)
                            }
                        }
                    }
                }
            }


            // O.ReorderableListView
            // {
            //     id: pluginSlots
            //
            //     width: parent.width
            //     height: 260
            //
            //     model: node.nodes
            //     node: control.node
            //
            //     delegate: O.PluginSlot
            //     {
            //         channelStrip: control.node
            //         width: pluginSlots.width
            //         height: 24
            //     }
            //
            //     onItemsReordered: (fromIndex, toIndex) =>
            //     {
            //         control.node.reorder(fromIndex, toIndex)
            //     }
            // }

            O.LightButton
            {
                y: pluginSlots.childrenRect.bottom + 4
                anchors.horizontalCenter: parent.horizontalCenter

                bgHoveredColor: "#2f3338"
                bgPressedColor: "#262A2E"

                textColor: "#dddddd"
                textPressedColor: "#bbbbbb"

                font.pointSize: 22
                textVerticalOffset: -2

                text: "+"

                onClicked: app.openPluginBrowserWindow(control.node, null)
            }
        }

        O.Fader
        {
            id: fader

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 4

            height: 200

            from: 0.0
            to: 2.0

            value: control.node.outputVolume
            onPositionChanged: control.node.outputVolume = value

            orientation: Qt.Vertical
        }

        O.LightButton
        {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.margins: 3

            bgHoveredColor: "#2f3338"
            bgPressedColor: "#262A2E"

            textColor: "#dddddd"
            textPressedColor: "#bbbbbb"

            font.pointSize: 14

            visible: node.channels.length > 0
            text: checked? "<" : "v"

            checked: nodeChannels.visible
            onClicked: nodeChannels.visible = !nodeChannels.visible
        }

        O.LightButton
        {
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: 3

            bgHoveredColor: "#2f3338"
            bgPressedColor: "#262A2E"

            textColor: "#dddddd"
            textPressedColor: "#bbbbbb"

            font.pointSize: 14

            text: "M"

            checked: node.isByPassed
            onClicked: node.isByPassed = !node.isByPassed
        }
    }
}
