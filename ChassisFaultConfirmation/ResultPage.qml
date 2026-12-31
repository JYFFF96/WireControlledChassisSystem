import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    anchors.fill: parent

    Rectangle { anchors.fill: parent; color: "#fbfbfb" }

    readonly property int rowH: 56
    readonly property int headerH: 48
    readonly property int tableMaxW: Math.min(width - 80, 1200)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 30
        spacing: 16

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: Backend.detailMode ? ("诊断结果 - " + Backend.resultDetailTitle) : "诊断结果"
                    font.pixelSize: 28
                    font.bold: true
                    color: "#111111"
                }
                Item { Layout.fillWidth: true }
                Button {
                    visible: Backend.detailMode
                    text: "返回总览"
                    width: 110
                    height: 38
                    onClicked: Backend.closeResultDetail()
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: "#dddddd" }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "white"
            border.color: "#d0d0d0"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 14

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Rectangle {
                        id: tableFrame
                        width: tableMaxW
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        color: "transparent"
                        border.color: "#3a3a3a"
                        border.width: 1
                        radius: 6
                        clip: true

                        Loader {
                            anchors.fill: parent
                            sourceComponent: Backend.detailMode ? detailTable : summaryTable
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 70
                    radius: 10
                    color: "#f5f5f5"
                    border.color: "#e0e0e0"
                    border.width: 1

                    Row {
                        anchors.right: parent.right
                        anchors.rightMargin: 18
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 14

                        Button {
                            visible: Backend.detailMode
                            text: "返回总览"
                            height: 44
                            width: 120
                            onClicked: Backend.closeResultDetail()
                        }
                        Button {
                            text: "继续诊断"
                            height: 44
                            width: 120
                            onClicked: Backend.continueDiagnosis(true)
                        }
                        Button {
                            text: "退出诊断"
                            height: 44
                            width: 120
                            onClicked: Qt.quit()
                        }
                    }
                }
            }
        }
    }

    Component {
        id: summaryTable
        Column {
            id: summaryRoot
            anchors.fill: parent
            spacing: 0

            readonly property int colIndexW: 90
            readonly property int colResultW: 150
            readonly property int colSysW: tableFrame.width - colIndexW - colResultW - 2

            Row {
                height: headerH
                spacing: 1
                HeaderCell { w: summaryRoot.colIndexW; text: "序号" }
                HeaderCell { w: summaryRoot.colSysW; text: "系统类型" }
                HeaderCell { w: summaryRoot.colResultW; text: "结果" }
            }

            Rectangle { height: 1; width: parent.width; color: "#3a3a3a" }

            ListView {
                id: summaryList
                width: parent.width
                height: parent.height - headerH - 1
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: Backend.resultModel

                delegate: Row {
                    width: summaryList.width
                    height: rowH
                    spacing: 1

                    readonly property string _sys: (modelData && modelData["sysText"]) ? modelData["sysText"] : ""
                    readonly property string _pageId: (modelData && modelData["pageId"]) ? modelData["pageId"] : ""
                    readonly property bool _ok: (modelData && modelData["ok"] !== undefined) ? Boolean(modelData["ok"]) : false

                    BodyCell { w: summaryRoot.colIndexW; text: (index + 1).toString(); bold: true }
                    BodyCell { w: summaryRoot.colSysW; text: _sys }
                    ResultCell {
                        w: summaryRoot.colResultW
                        ok: _ok
                        clickable: true
                        onClicked: Backend.openResultDetail(_pageId)
                    }
                }
            }
        }
    }

    Component {
        id: detailTable
        Column {
            id: detailRoot
            anchors.fill: parent
            spacing: 0

            readonly property int colIndexW: 80
            readonly property int colSetW: 140
            readonly property int colJudgeW: 140
            readonly property int colResultW: 130
            readonly property int colPointW: tableFrame.width - colIndexW - colSetW - colJudgeW - colResultW - 4

            Row {
                height: headerH
                spacing: 1
                HeaderCell { w: detailRoot.colIndexW; text: "序号" }
                HeaderCell { w: detailRoot.colPointW; text: "故障点位" }
                HeaderCell { w: detailRoot.colSetW; text: "故障类型" }
                HeaderCell { w: detailRoot.colJudgeW; text: "故障诊断" }
                HeaderCell { w: detailRoot.colResultW; text: "诊断结果" }
            }

            Rectangle { height: 1; width: parent.width; color: "#3a3a3a" }

            ListView {
                id: detailList
                width: parent.width
                height: parent.height - headerH - 1
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: Backend.detailResultModel

                delegate: Row {
                    width: detailList.width
                    height: rowH
                    spacing: 1

                    readonly property string _point: (modelData && modelData["pointText"]) ? modelData["pointText"] : ""
                    readonly property string _set: (modelData && modelData["setTypeText"]) ? modelData["setTypeText"] : "未设置"
                    readonly property string _judge: (modelData && modelData["judgeTypeText"]) ? modelData["judgeTypeText"] : "未选择"
                    readonly property bool _ok: (modelData && modelData["ok"] !== undefined) ? Boolean(modelData["ok"]) : false

                    BodyCell { w: detailRoot.colIndexW; text: (index + 1).toString(); bold: true }
                    BodyCell { w: detailRoot.colPointW; text: _point; alignLeft: true }
                    BodyCell { w: detailRoot.colSetW; text: _set }
                    BodyCell { w: detailRoot.colJudgeW; text: _judge }
                    ResultCell { w: detailRoot.colResultW; ok: _ok }
                }
            }
        }
    }

    component HeaderCell: Rectangle {
        property int w: 100
        property string text: ""
        width: w
        height: headerH
        color: "#2b2b2b"
        border.color: "#3a3a3a"
        border.width: 1
        Text {
            anchors.centerIn: parent
            text: parent.text
            color: "white"
            font.bold: true
            font.pixelSize: 16
        }
    }

    component BodyCell: Rectangle {
        property int w: 100
        property string text: ""
        property bool bold: false
        property bool alignLeft: false
        width: w
        height: rowH
        color: "#ffffff"
        border.color: "#3a3a3a"
        border.width: 1
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.alignLeft ? parent.left : undefined
            anchors.leftMargin: parent.alignLeft ? 12 : 0
            anchors.horizontalCenter: parent.alignLeft ? undefined : parent.horizontalCenter
            width: parent.alignLeft ? parent.width - 24 : parent.width - 8
            text: parent.text
            color: "#111111"
            font.pixelSize: 16
            font.bold: parent.bold
            elide: Text.ElideRight
            horizontalAlignment: parent.alignLeft ? Text.AlignLeft : Text.AlignHCenter
        }
    }

    component ResultCell: Rectangle {
        signal clicked()
        property int w: 120
        property bool ok: false
        property bool clickable: false
        width: w
        height: rowH
        color: ok ? "#e8f6ec" : "#fdecea"
        border.color: "#3a3a3a"
        border.width: 1
        Text {
            anchors.centerIn: parent
            text: ok ? "正确" : "错误"
            font.pixelSize: 18
            font.bold: true
            color: ok ? "#2ecc71" : "#e74c3c"
        }
        MouseArea {
            anchors.fill: parent
            enabled: parent.clickable
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }
}
