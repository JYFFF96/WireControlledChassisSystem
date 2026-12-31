import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1280
    height: 720
    visible: true
    title: (typeof AppConfig !== "undefined" && AppConfig.appTitle.length > 0)
           ? "线控底盘故障确认软件" : "ChassisFaultConfirmation"

    readonly property bool serialOn: (typeof Serial !== "undefined") &&
                                     ((Serial.opened !== undefined && Serial.opened)
                                      || (Serial.isOpened !== undefined && Serial.isOpened))
    readonly property bool wifiOn: (typeof Wifi !== "undefined") && Wifi.listening
    readonly property bool connected: serialOn || wifiOn
    readonly property var navModel: (typeof AppConfig !== "undefined") ? AppConfig.navModel : []

    function loadPage(i) {
        if (i < 0 || i >= navModel.length) return
        navList.currentIndex = i
        const item = navModel[i]
        if (item.pageType === "fault") {
            pageLoader.setSource("FaultPage.qml", { systemId: item.id })
        } else if (item.pageType === "log") {
            pageLoader.setSource("LogPage.qml")
        } else {
            pageLoader.source = ""
        }
    }


    ToolBar {
        id: toolBar
        visible: (typeof Backend === "undefined") ? true : (Backend.pageIndex === 0)
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top

        RowLayout {
            anchors.fill: parent
            spacing: 8

            ToolButton {
                text: "连接"
                icon.source: "qrc:/images/con.png"
                enabled: !win.connected
                ToolTip.visible: hovered
                ToolTip.text: "连接串口/Wi-Fi设备"
                onClicked: connectDialog.open()
            }

            ToolButton {
                text: "断开"
                enabled: win.connected
                ToolTip.visible: hovered
                ToolTip.text: "断开当前连接"
                onClicked: {
                    if (typeof Serial !== "undefined" && win.serialOn) Serial.close()
                    if (typeof Wifi !== "undefined" && win.wifiOn) Wifi.stopListening()
                }
            }


            ToolButton {
                text: "复位"
                enabled: win.connected
                ToolTip.visible: hovered
                ToolTip.text: "取消所有已勾选的故障项"
                onClicked: Backend.resetAllStates()
            }

            ToolButton {
                text: "提交"
                enabled: win.connected
                ToolTip.visible: hovered
                ToolTip.text: "提交当前勾选，等待设备返回判断结果"
                onClicked: submitConfirmDlg.open()
            }

            Item {
                Layout.fillWidth: true
            }
        }
    }

    RowLayout {
        visible: (typeof Backend === "undefined") ? true : (Backend.pageIndex === 0)
        anchors.top: toolBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 0

        Pane {
            Layout.preferredWidth: 240
            Layout.fillHeight: true
            padding: 0
            ListView {
                id: navList
                anchors.fill: parent
                currentIndex: -1
                model: navModel
                delegate: ItemDelegate {
                    width: ListView.view.width
                    text: modelData.name
                    highlighted: index === navList.currentIndex
                    onClicked: loadPage(index)
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Loader {
                id: pageLoader
                anchors.fill: parent
            }
        }
    }

    ResultPage {
        id: resultPage
        anchors.fill: parent
        visible: (typeof Backend !== "undefined") && (Backend.pageIndex === 1)
    }

    Dialog {
        id: connectDialog
        parent: Overlay.overlay
        modal: true
        focus: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.NoButton
        width: Math.min(560, win.width * 0.75)
        height: 300
        property string _err: ""
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        header: null

        contentItem: ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            Label { text: "连接设备"; font.pixelSize: 26; font.bold: true; Layout.fillWidth: true }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 14
                rowSpacing: 12

                Label { text: "串口号：" }
                ComboBox {
                    id: portCombo
                    Layout.fillWidth: true
                    model: (typeof Serial !== "undefined") ? Serial.portNames : []
                    Component.onCompleted: { if (typeof Serial !== "undefined") Serial.refresh() }
                    onPressedChanged: if (pressed && typeof Serial !== "undefined") Serial.refresh()
                }

                Label { text: "波特率：" }
                ComboBox {
                    id: baudCombo
                    Layout.fillWidth: true
                    model: [ "9600","19200","38400","57600","115200","230400" ]
                    currentIndex: 4
                }
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "取消"; onClicked: connectDialog.close() }
                Button {
                    text: "连接串口"
                    onClicked: {
                        if (typeof Serial === "undefined") {
                            connectDialog._err = "串口模块未初始化，无法连接设备。"
                            connectDialog.close()
                            connectFailDlg.open()
                            return
                        }

                        var ok = Serial.open(portCombo.currentText, parseInt(baudCombo.currentText))
                        connectDialog.close()

                        if (!ok) {
                            connectDialog._err = "串口连接失败，请检查串口号和波特率。"
                            connectFailDlg.open()
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: connectFailDlg
        parent: Overlay.overlay
        modal: true
        focus: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.Ok
        title: "连接失败"
        width: Math.min(460, win.width * 0.70)
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2

        contentItem: Label {
            text: connectDialog._err.length ? connectDialog._err : "连接未建立。"
            wrapMode: Text.WordWrap
            padding: 16
            width: 420
        }
    }

    Dialog {
        id: submitConfirmDlg
        parent: Overlay.overlay
        modal: true
        focus: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.NoButton
        width: Math.min(760, win.width * 0.80)
        height: 260
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        header: null

        contentItem: ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 14
            Label { text: "提示"; font.pixelSize: 26; font.bold: true; Layout.fillWidth: true }
            Label {
                text: "请核实所报故障点位详情，提交后将锁定当前勾选并等待设备返回诊断结果。"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                font.pixelSize: 16
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Item { Layout.fillWidth: true }
                Button { text: "返回"; onClicked: submitConfirmDlg.close() }
                Button {
                    text: "确认提交"
                    onClicked: {
                        submitConfirmDlg.close()
                        if (typeof Backend !== "undefined") Backend.commitSelection()
                    }
                }
            }
        }
    }

    Component.onCompleted: loadPage(0)
}
