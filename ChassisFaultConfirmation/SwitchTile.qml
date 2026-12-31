import QtQuick
import QtQuick.Controls

Item {
    id: root

    // 外部参数
    property string text: ""
    property string key:  ""
    property bool   value: false

    signal toggleRequested(string key, bool newValue)

    implicitHeight: cb.implicitHeight
    implicitWidth: cb.implicitWidth

    CheckBox {
        id: cb
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter

        text: root.text        // ★ 让 CheckBox 自己渲染文本
        checked: root.value    // 仅跟随外部值
        focusPolicy: Qt.NoFocus
    }

    // 拦截点击，不让 CheckBox 自动改变 checked
    MouseArea {
        anchors.fill: cb
        cursorShape: Qt.PointingHandCursor
        onPressed: mouse.accepted = true
        onClicked: root.toggleRequested(root.key, !root.value)
    }
}
