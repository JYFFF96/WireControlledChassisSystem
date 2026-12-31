import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    anchors.fill: parent

    // 记录右键点击的全局坐标，用于弹出菜单
    property point popupPos: Qt.point(0, 0)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // 顶部按钮行已移除

        Frame {
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 0
            background: null

            ScrollView {
                id: scroller
                anchors.fill: parent
                clip: true
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AsNeeded

                TextArea {
                    id: area
                    readOnly: true
                    wrapMode: TextArea.NoWrap
                    font.family: "Consolas"
                    font.pointSize: 10
                    padding: 8

                    // 绑定日志缓存
                    text: Backend.logText

                    // 新日志自动滚到底（下一帧执行更稳）
                    onTextChanged: Qt.callLater(function() {
                        area.deselect()
                        area.cursorPosition = area.length
                        area.ensureVisible(area.cursorRectangle)
                    })

                    // 右键菜单
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        propagateComposedEvents: true
                        onPressed: (e) => {
                            if (e.button === Qt.RightButton) {
                                ctxMenu.popup(area, e.x, e.y)
                                e.accepted = true
                            }
                        }
                    }
                }
            }
        }

    }

    // 右键菜单
    Menu {
        id: ctxMenu
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        MenuItem { text: "清空"; onTriggered: Backend.clearLog() }
    }
}
