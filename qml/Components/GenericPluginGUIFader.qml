import QtQuick
import QtQuick.Controls.impl
import QtQuick.Templates as T


T.Slider
{
    id: control

    height: 22

    background: Rectangle
    {
        x: 4
        y: 8
        width: control.availableWidth - 8
        height: 6
        radius: 3

        color: "#bababa"

        Rectangle
        {
            y: control.horizontal ? 0 : control.visualPosition * parent.height
            width: control.horizontal ? control.position * parent.width : 6
            height: control.horizontal ? 6 : control.position * parent.height

            radius: 3
            color: "#30373f"
        }
    }

    handle: Rectangle
    {
        x: control.visualPosition * (control.availableWidth - width)
        y: (control.height - height) / 2
        width: 14
        height: 18
        radius: 3

        color: control.pressed ? control.palette.light : control.palette.window
        border.width: control.visualFocus ? 2 : 1
        border.color: "#30373f"
    }
}
