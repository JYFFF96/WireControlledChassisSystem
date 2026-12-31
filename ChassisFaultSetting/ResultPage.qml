import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    signal backToFaultRequested()
    anchors.fill: parent

    property int level: 0               // 0: 总表，1: 一级表，2: 二级表
    property int selectedDiagIndex: -1
    property string selectedSystemName: ""
    property var systemRows: []
    property var detailRows: []

    function resultColor(v) {
        return v === "正确" ? "#1b8f3a" : "#c62828"
    }

    function openSummary() {
        level = 0
        selectedDiagIndex = -1
        selectedSystemName = ""
        systemRows = []
        detailRows = []
    }

    function openSystem(index) {
        selectedDiagIndex = index
        systemRows = Backend.diagSystemResults(index)
        selectedSystemName = ""
        detailRows = []
        level = 1
    }

    function openDetail(sysName) {
        selectedSystemName = sysName
        detailRows = Backend.diagDetailResults(selectedDiagIndex, sysName)
        level = 2
    }

    Rectangle {
        anchors.fill: parent
        color: "#fbfbfb"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 30
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                Layout.fillWidth: true
                text: root.level === 0 ? "诊断结果"
                     : root.level === 1 ? "诊断结果 - 系统列表"
                     : "诊断结果 - " + root.selectedSystemName
                font.pixelSize: 28
                font.bold: true
                color: "#111111"
            }

            Button {
                visible: root.level > 0
                text: "上一级"
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                onClicked: {
                    if (root.level === 2) {
                        root.level = 1
                    } else {
                        root.openSummary()
                    }
                }
            }

            Button {
                text: "返回"
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                onClicked: root.backToFaultRequested()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#dddddd"
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "white"
            border.color: "#d0d0d0"
            border.width: 1

            StackLayout {
                anchors.fill: parent
                anchors.margins: 18
                currentIndex: root.level

                // 总表：设备名称 / 诊断时间 / 诊断结果
                TableViewBlock {
                    headers: ["序号", "设备名称", "诊断时间", "诊断结果"]
                    weights: [1, 3, 2, 2]
                    rows: Backend.diagResults || []
                    cellText: function(row, col) {
                        if (col === 0) return row.sequence || ""
                        if (col === 1) return row.deviceName || row.ip || ""
                        if (col === 2) return row.diagnosisTime || ""
                        return row.diagnosisResult || ""
                    }
                    cellColor: function(row, col) {
                        return col === 3 ? root.resultColor(row.diagnosisResult) : "#111111"
                    }
                    clickableColumn: 3
                    onCellClicked: function(rowIndex, col, row) {
                        if (col === 3)
                            root.openSystem(rowIndex)
                    }
                }

                // 一级表：序号 / 系统类型 / 结果
                TableViewBlock {
                    headers: ["序号", "系统类型", "结果"]
                    weights: [1, 5, 2]
                    rows: root.systemRows || []
                    cellText: function(row, col) {
                        if (col === 0) return row.index || ""
                        if (col === 1) return row.systemName || ""
                        return row.diagnosisResult || ""
                    }
                    cellColor: function(row, col) {
                        return col === 2 ? root.resultColor(row.diagnosisResult) : "#111111"
                    }
                    clickableColumn: 2
                    onCellClicked: function(rowIndex, col, row) {
                        if (col === 2)
                            root.openDetail(row.systemName)
                    }
                }

                // 二级表：序号 / 故障点位 / 故障类型 / 故障诊断 / 诊断结果
                TableViewBlock {
                    headers: ["序号", "故障点位", "故障类型", "故障诊断", "诊断结果"]
                    weights: [1, 5, 2, 2, 2]
                    rows: root.detailRows || []
                    cellText: function(row, col) {
                        if (col === 0) return row.index || ""
                        if (col === 1) return row.pointName || ""
                        if (col === 2) return row.faultType || ""
                        if (col === 3) return row.faultDiagnosis || ""
                        return row.diagnosisResult || ""
                    }
                    cellColor: function(row, col) {
                        return col === 4 ? root.resultColor(row.diagnosisResult) : "#111111"
                    }
                    clickableColumn: -1
                }
            }
        }
    }

    component TableViewBlock: Item {
        id: tableRoot
        property var headers: []
        property var weights: []
        property var rows: []
        property int clickableColumn: -1
        property var cellText: function(row, col) { return "" }
        property var cellColor: function(row, col) { return "#111111" }
        signal cellClicked(int rowIndex, int col, var row)

        readonly property int headerH: 48
        readonly property int rowH: 54
        readonly property int gap: 1
        readonly property int totalWeight: {
            var s = 0
            for (var i = 0; i < weights.length; ++i) s += weights[i]
            return s <= 0 ? headers.length : s
        }

        function colWidth(col) {
            var usable = width - gap * (headers.length - 1)
            return Math.floor(usable * (weights[col] || 1) / totalWeight)
        }

        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: "#3a3a3a"
            border.width: 1
            radius: 6

            Column {
                anchors.fill: parent
                spacing: 0

                Row {
                    height: tableRoot.headerH
                    spacing: tableRoot.gap

                    Repeater {
                        model: tableRoot.headers.length
                        delegate: HeaderCell {
                            w: index === tableRoot.headers.length - 1
                               ? tableRoot.width - tableRoot.gap * (tableRoot.headers.length - 1) - x
                               : tableRoot.colWidth(index)
                            text: tableRoot.headers[index]
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: "#3a3a3a" }

                Item {
                    width: parent.width
                    height: parent.height - tableRoot.headerH - 1

                    ListView {
                        id: list
                        anchors.fill: parent
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: tableRoot.rows || []

                        delegate: Row {
                            width: list.width
                            height: tableRoot.rowH
                            spacing: tableRoot.gap

                            required property int index
                            required property var modelData
                            property var rowData: modelData

                            Repeater {
                                model: tableRoot.headers.length
                                delegate: BodyCell {
                                    w: index === tableRoot.headers.length - 1
                                       ? tableRoot.width - tableRoot.gap * (tableRoot.headers.length - 1) - x
                                       : tableRoot.colWidth(index)
                                    text: tableRoot.cellText(parent.rowData, index)
                                    textColor: tableRoot.cellColor(parent.rowData, index)
                                    clickable: index === tableRoot.clickableColumn
                                    onClicked: tableRoot.cellClicked(parent.index, index, parent.rowData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    component HeaderCell: Rectangle {
        property int w: 100
        property string text: ""

        width: w
        height: 48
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
        signal clicked()
        property int w: 100
        property string text: ""
        property string textColor: "#111111"
        property bool clickable: false

        width: w
        height: 54
        color: mouseArea.containsMouse && clickable ? "#eef5ff" : "#ffffff"
        border.color: "#3a3a3a"
        border.width: 1

        Text {
            anchors.centerIn: parent
            width: parent.width - 16
            horizontalAlignment: Text.AlignHCenter
            text: parent.text
            color: parent.textColor
            font.pixelSize: 16
            font.underline: parent.clickable
            elide: Text.ElideRight
        }

        MouseArea {
            id: mouseArea
            anchors.fill: parent
            hoverEnabled: parent.clickable
            cursorShape: parent.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (parent.clickable) parent.clicked()
        }
    }
}
