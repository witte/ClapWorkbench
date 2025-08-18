import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window 2.2
import ClapWorkbench
import "." as O


NodeGui
{
    id: control

    property QtObject channelStrip
    property QtObject modelData

    node: modelData
    placementInfo: "pluginsList"

    property int buttonHeight: height + 1

    height: 21

    Item
    {
        property double buttonWidth: width / (control.node.hasNativeGUI? 5 : 4)

        anchors.fill: parent
        // anchors.leftMargin: btnPinToMainWindow.width
        anchors.bottomMargin: -1

        O.Button
        {
            anchors.fill: parent

            text: control.node?.name

            visible: !control.containsMouse

            opacity: control.node?.isByPassed? 0.4 : 1
        }

        Row
        {
            visible: control.containsMouse

            O.Button
            {
                id: btnPinToMainWindow

                width: parent.parent.buttonWidth
                height: control.buttonHeight

                roundRight: false
                enabled: false

                visible: control.node.hasNativeGUI

                text: "\u2190"

                checked: app.mainWindowPlugin === control.node
                onPressed: app.mainWindowPlugin = control.node
            }

            O.Button
            {
                id: btnOpenBrowser

                width: parent.parent.buttonWidth
                height: control.buttonHeight

                roundLeft: !control.node.hasNativeGUI
                roundRight: false

                font.pointSize: 23
                textVerticalOffset: -0.5

                text: "\u2315"

                onClicked: app.openPluginBrowserWindow(control.channelStrip, control.node)
            }

            O.Button
            {
                id: btnPlugin

                width: parent.parent.buttonWidth
                height: control.buttonHeight

                roundLeft: false
                roundRight: false

                font.family: "icons"
                font.pointSize: 16

                text: "\ue900"

                checked: control.node? control.node.isFloatingWindowOpen : false

                onClicked:
                {
                    if (control.node === null)
                        return

                    control.node.isFloatingWindowOpen = true
                }
            }

            O.Button
            {
                id: btnUnload

                width: parent.parent.buttonWidth
                height: control.buttonHeight

                onClicked:
                {
                    // FIXME: this prevents a double deletion of the same pointer, but the check should be done
                    // on the cpp side
                    const nodeToDelete = control.node
                    control.node = null
                    audioEngine.unload(nodeToDelete)
                }

                roundLeft: false
                roundRight: false

                font.pointSize: 12
                text: "X"
            }

            O.Button
            {
                id: btnBypass

                width: parent.parent.buttonWidth
                height: control.buttonHeight

                checked: control.node? control.node.isByPassed : false

                onClicked:
                {
                    if (control.node === null)
                        return

                    control.node.isByPassed = !control.node.isByPassed
                }

                roundLeft: false

                font.pointSize: 12
                text: "\u25CB"
            }
        }
    }
}
