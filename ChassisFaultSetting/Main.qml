import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Qt.labs.settings 1.1
import "."

ApplicationWindow {
    id: win

    width: 1280
    height: 720
    visible: true
    title: AppConfig.appTitle

    readonly property bool serialOn: (typeof Serial !== "undefined")
                                     && ((Serial.opened !== undefined && Serial.opened)
                                         || (Serial.isOpened !== undefined && Serial.isOpened))

    readonly property bool wifiOn: typeof Wifi !== "undefined" && Wifi.listening
    readonly property bool connected: serialOn || wifiOn

    property bool _didSerialReset: false

    property var navModel: AppConfig.navModel
    property int currentView: 0   // 0: 故障设置，1: 诊断结果

    Settings {
        id: nameDB
        category: "wifi.names"
        property var map: ({})
    }

    function peerToIp(peer) {
        var s = peer || ""
        if (s.startsWith("::ffff:"))
            s = s.substring(7)

        var i = s.indexOf(":")
        return i >= 0 ? s.substring(0, i) : s
    }

    function ipToName(ip) {
        if (!ip)
            return ""

        var m = nameDB.map || {}
        return m[ip] && m[ip].length ? m[ip] : ip
    }

    function setName(ip, newName) {
        if (!ip)
            return

        var m = nameDB.map || {}
        m[ip] = newName
        nameDB.map = m
        if (typeof Backend !== "undefined" && Backend.setDeviceNameMap)
            Backend.setDeviceNameMap(m)
    }

    Component.onCompleted: {
        if (typeof Backend !== "undefined" && Backend.setDeviceNameMap)
            Backend.setDeviceNameMap(nameDB.map || {})
        loadPage(0)
    }

    Connections {
        target: nameDB
        function onMapChanged() {
            if (typeof Backend !== "undefined" && Backend.setDeviceNameMap)
                Backend.setDeviceNameMap(nameDB.map || {})
        }
    }

    function loadPage(i) {
        if (i < 0 || i >= navModel.length)
            return

        navList.currentIndex = i

        const item = navModel[i]

        if (item.pageType === "fault") {
            pageLoader.setSource("FaultPage.qml", {
                                     systemId: item.id
                                 })
        } else if (item.pageType === "log") {
            pageLoader.setSource("LogPage.qml")
        } else {
            pageLoader.source = ""
        }
    }

    function sendIRead() {
        const frame = "#READ;%"

        if (win.wifiOn && typeof Wifi !== "undefined") {
            const idx = Wifi.activeClient !== undefined ? Wifi.activeClient : -1
            const sent = Wifi.sendTextTo(idx, frame)

            Backend.appLog("[读取] Wi-Fi 发送 "
                           + (sent > 0 ? "OK" : "FAIL")
                           + "，目标="
                           + (idx < 0 ? "全部" : ("index " + idx))
                           + "，帧=" + frame)

        } else if (win.serialOn && typeof Serial !== "undefined") {
            Serial.sendText(frame)
            Backend.appLog("[读取] 串口发送 OK，帧=" + frame)

        } else if (typeof Backend !== "undefined" && Backend.requestIRead) {
            Backend.requestIRead()
            Backend.appLog("[读取] Backend.requestIRead()")
        }
    }

    Action {
        id: resetAction

        text: "故障复位"
        enabled: win.connected

        onTriggered: {
            const frame = (typeof AppConfig !== "undefined" && AppConfig.resetFrame !== undefined && AppConfig.resetFrame.length > 0)
                          ? AppConfig.resetFrame
                          : "#R:1,2,3,4,5,6,7,8;RS:0,0,0,0,0,0,0,0;C:1,2,3,4,5;CS:0,0,0,0,0;%"

            if (win.wifiOn && typeof Wifi !== "undefined") {
                const idx = Wifi.activeClient !== undefined ? Wifi.activeClient : -1
                const sent = Wifi.sendTextTo(idx, frame)

                Backend.appLog("[复位] Wi-Fi 发送 "
                               + (sent > 0 ? "OK" : "FAIL")
                               + "，目标="
                               + (idx < 0 ? "全部" : ("index " + idx))
                               + "，帧=" + frame)

            } else if (win.serialOn && typeof Serial !== "undefined") {
                Serial.sendText(frame)
                Backend.appLog("[复位] 串口发送 OK，帧=" + frame)

            } else {
                Backend.appLog("[复位] 未连接，未发送")
            }

            Backend.resetAllStates()
        }
    }

    Timer {
        id: serialKickTimer
        interval: 150
        repeat: false

        onTriggered: {
            Backend.appLog("[连接] 串口已打开 -> 自动发送一次【读取状态】(#READ;%)")
            sendIRead()
        }
    }

    // 主界面：默认显示故障设置，通过按钮进入诊断结果
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        StackLayout {
            id: mainStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: win.currentView

            // 页面 0：故障设置，保持原有界面和逻辑不变
            Item {
                id: faultSettingPage
                Layout.fillWidth: true
                Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                ToolBar {
                    id: toolBar

                    Layout.fillWidth: true

                    RowLayout {
                        anchors.fill: parent
                        spacing: 8

                        ToolButton {
                            text: "连接"
                            enabled: !win.connected

                            ToolTip.visible: hovered
                            ToolTip.text: "连接设备（串口/Wi-Fi）"

                            onClicked: {
                                _didSerialReset = false
                                connectDialog.open()
                            }
                        }

                        ToolButton {
                            text: "断开"
                            enabled: win.connected

                            ToolTip.visible: hovered
                            ToolTip.text: "断开当前连接"

                            onClicked: {
                                if (typeof Serial !== "undefined"
                                        && ((Serial.opened !== undefined && Serial.opened)
                                            || (Serial.isOpened !== undefined && Serial.isOpened))) {
                                    var portName = Serial.currentPort !== undefined ? Serial.currentPort : "串口设备"
                                    Backend.appLog("[连接] " + portName + " 设备断开")
                                    Serial.close()
                                }

                                if (typeof Wifi !== "undefined" && Wifi.listening) {
                                    Backend.appLog("[连接] Wi-Fi 设备断开，停止监听 "
                                                   + Wifi.bindAddress)
                                    Wifi.stopListening()
                                }

                                _didSerialReset = false
                            }
                        }

                        ToolButton {
                            text: "获取状态"
                            enabled: win.connected

                            ToolTip.visible: hovered
                            ToolTip.text: "获取故障板当前状态"

                            onClicked: sendIRead()
                        }

                        ToolButton {
                            action: resetAction

                            ToolTip.visible: hovered
                            ToolTip.text: "故障板复位"
                        }

                        ToolButton {
                            text: "诊断结果"

                            visible: Qt.platform.os === "android"

                            ToolTip.visible: hovered
                            ToolTip.text: "进入诊断结果界面"

                            onClicked: {
                                win.currentView = 1
                                resultPage.openSummary()
                            }
                        }

                        RowLayout {
                            id: boardPickerRow

                            spacing: 6

                            visible: typeof Wifi !== "undefined"
                                     && Wifi.listening
                                     && Wifi.clientList
                                     && Wifi.clientList.length > 0

                            onVisibleChanged: {
                                if (!visible && typeof Wifi !== "undefined") {
                                    Wifi.activeClient = -1
                                }
                            }

                            Label {
                                text: "选择故障板："
                            }

                            ComboBox {
                                id: boardCombo

                                Layout.preferredWidth: 240

                                function _names() {
                                    if (typeof Wifi === "undefined" || !Wifi.clientList)
                                        return []

                                    var arr = []

                                    for (var i = 0; i < Wifi.clientList.length; ++i) {
                                        var s = Wifi.clientList[i]
                                        var ip = s

                                        if (ip.startsWith("::ffff:"))
                                            ip = ip.substring(7)

                                        var p = ip.indexOf(":")
                                        ip = p >= 0 ? ip.substring(0, p) : ip

                                        arr.push(ipToName(ip))
                                    }

                                    return arr
                                }

                                model: ["全部"].concat(_names())

                                currentIndex: typeof Wifi !== "undefined" && Wifi.activeClient >= 0
                                              ? Wifi.activeClient + 1
                                              : 0

                                onActivated: function(i) {
                                    if (typeof Wifi === "undefined")
                                        return

                                    Wifi.activeClient = i === 0 ? -1 : i - 1
                                    Backend.appLog("[选择故障板] activeClient = " + Wifi.activeClient)

                                    if (Wifi.activeClient >= 0) {
                                        var ok = Wifi.sendTextTo(Wifi.activeClient, "#READ;%")
                                        Backend.appLog("[WiFi] 切换板卡 -> 发送 READ (" + (ok > 0 ? "OK" : "FAIL") + ")")
                                    }
                                }

                                Connections {
                                    target: Wifi

                                    function onClientsChanged() {
                                        boardCombo.model = ["全部"].concat(boardCombo._names())
                                        boardCombo.currentIndex = Wifi.activeClient >= 0 ? Wifi.activeClient + 1 : 0
                                    }

                                    function onActiveClientChanged() {
                                        boardCombo.currentIndex = Wifi.activeClient >= 0 ? Wifi.activeClient + 1 : 0
                                    }
                                }

                                Connections {
                                    target: nameDB

                                    function onMapChanged() {
                                        boardCombo.model = ["全部"].concat(boardCombo._names())
                                        boardCombo.currentIndex =
                                                typeof Wifi !== "undefined" && Wifi.activeClient >= 0
                                                ? Wifi.activeClient + 1
                                                : 0
                                    }
                                }
                            }

                            Button {
                                text: "重命名…"

                                enabled: typeof Wifi !== "undefined" && Wifi.activeClient >= 0

                                onClicked: renameDlg.open()
                            }

                            Dialog {
                                id: renameDlg

                                title: "重命名故障板"
                                modal: true
                                standardButtons: Dialog.Ok | Dialog.Cancel

                                property string editingIp: ""

                                contentItem: ColumnLayout {
                                    anchors.margins: 16

                                    TextField {
                                        id: nameEdit

                                        Layout.preferredWidth: 260
                                        placeholderText: "请输入名称"
                                        selectByMouse: true
                                    }
                                }

                                onOpened: {
                                    if (typeof Wifi === "undefined" || Wifi.activeClient < 0) {
                                        nameEdit.text = ""
                                        editingIp = ""
                                        return
                                    }

                                    var s = Wifi.clientList[Wifi.activeClient]
                                    var ip = s

                                    if (ip.startsWith("::ffff:"))
                                        ip = ip.substring(7)

                                    var p = ip.indexOf(":")
                                    ip = p >= 0 ? ip.substring(0, p) : ip

                                    editingIp = ip
                                    nameEdit.text = ipToName(ip)
                                }

                                onAccepted: {
                                    var newName = (nameEdit.text || "").trim()

                                    if (!editingIp || !newName.length)
                                        return

                                    setName(editingIp, newName)
                                    Backend.appLog("[命名] " + editingIp + " -> " + newName)

                                    if (typeof Wifi !== "undefined" && Wifi.activeClient >= 0) {
                                        var frame = "#SET NAME:" + newName + "%"
                                        var n = Wifi.sendTextTo(Wifi.activeClient, frame)
                                        Backend.appLog("[WiFi] 发送重命名命令: \"" + frame + "\" -> " + (n > 0 ? "OK" : "FAIL"))
                                    }
                                }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 0

                    Pane {
                        Layout.preferredWidth: 220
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

                Rectangle {
                    id: statusBar

                    Layout.fillWidth: true
                    Layout.preferredHeight: win.connected ? 28 : 0
                    Layout.minimumHeight: win.connected ? 28 : 0
                    Layout.maximumHeight: win.connected ? 28 : 0

                    color: "transparent"
                    border.color: win.connected ? "#d0d0d0" : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8

                        Item {
                            Layout.fillWidth: true
                        }

                        Label {
                            visible: win.connected

                            text: typeof Backend !== "undefined" && Backend.statusText
                                  ? Backend.statusText
                                  : "设备已连接"

                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideLeft
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                        }
                    }
                }
            }
            }

            // 页面 1：诊断结果
            ResultPage {
                id: resultPage
                Layout.fillWidth: true
                Layout.fillHeight: true

                onBackToFaultRequested: win.currentView = 0
            }
        }
    }

    Dialog {
        id: connectDialog

        modal: true
        title: "连接设备"
        standardButtons: Dialog.NoButton

        width: 560
        height: 460

        x: (win.width - width) / 2
        y: (win.height - height) / 2

        property int mode: 0
        property string _err: ""

        Timer {
            id: checkTimer

            interval: 400
            repeat: false

            onTriggered: {
                if (connectDialog.mode === 0) {
                    if (!win.serialOn) {
                        connectDialog._err = "串口连接失败，请检查串口号和波特率。"
                        errDlg.open()
                    }
                } else {
                    if (!win.wifiOn) {
                        connectDialog._err = "Wi-Fi 监听失败，请检查端口或绑定地址。"
                        errDlg.open()
                    }
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 14

            RowLayout {
                spacing: 8

                Label {
                    text: "连接方式："
                }

                ComboBox {
                    id: cbMode

                    model: Qt.platform.os === "android" ? ["Wi-Fi"] : ["串口", "Wi-Fi"]
                    Layout.preferredWidth: 180

                    currentIndex: Qt.platform.os === "android" ? 0 : connectDialog.mode

                    onActivated: function(i) {
                        if (Qt.platform.os === "android") {
                            connectDialog.mode = 1
                            currentIndex = 0
                        } else {
                            connectDialog.mode = i
                        }
                    }

                    Component.onCompleted: {
                        if (Qt.platform.os === "android") {
                            connectDialog.mode = 1
                            currentIndex = 0
                        }
                    }

                    onModelChanged: {
                        if (Qt.platform.os === "android") {
                            currentIndex = 0
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            StackLayout {
                Layout.fillWidth: true
                currentIndex: connectDialog.mode

                Item {
                    Layout.fillWidth: true

                    GridLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right

                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 10

                        Label {
                            text: "串口号："
                        }

                        ComboBox {
                            id: portCombo

                            Layout.fillWidth: true
                            model: typeof Serial !== "undefined" ? Serial.portNames : []

                            Component.onCompleted: {
                                if (typeof Serial !== "undefined")
                                    Serial.refresh()
                            }

                            onPressedChanged: {
                                if (pressed && typeof Serial !== "undefined")
                                    Serial.refresh()
                            }
                        }

                        Label {
                            text: "波特率："
                        }

                        ComboBox {
                            id: baudCombo

                            Layout.fillWidth: true
                            model: ["9600", "19200", "38400", "57600", "115200", "230400"]
                            currentIndex: 4
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true

                    GridLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right

                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 10

                        Label {
                            text: "监听端口："
                        }

                        TextField {
                            id: portEdit

                            Layout.fillWidth: true
                            text: "8088"

                            validator: IntValidator {
                                bottom: 1
                                top: 65535
                            }
                        }

                        Label {
                            text: "绑定地址："
                        }

                        ComboBox {
                            id: bindCombo

                            Layout.fillWidth: true

                            function refreshModel() {
                                if (typeof Wifi === "undefined")
                                    return ["所有地址 (0.0.0.0)"]

                                if (Wifi.refreshHostIPs)
                                    Wifi.refreshHostIPs()

                                return ["所有地址 (0.0.0.0)"].concat(Wifi.hostIPv4List || [])
                            }

                            model: refreshModel()

                            Component.onCompleted: currentIndex = 0

                            onPressedChanged: {
                                if (pressed) {
                                    model = refreshModel()

                                    if (currentIndex < 0)
                                        currentIndex = 0
                                }
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    text: "取消"
                    onClicked: connectDialog.close()
                }

                Button {
                    text: "连接"

                    onClicked: {
                        if (connectDialog.mode === 0) {
                            if (typeof Serial === "undefined")
                                return

                            var serialOk = Serial.open(portCombo.currentText, parseInt(baudCombo.currentText))
                            Backend.appLog("[连接] "
                                           + portCombo.currentText
                                           + " 设备"
                                           + (serialOk ? "连接成功" : "连接失败")
                                           + "，波特率="
                                           + baudCombo.currentText)
                            connectDialog.close()

                        } else {
                            if (typeof Wifi === "undefined")
                                return

                            if (Wifi.refreshHostIPs) {
                                Wifi.refreshHostIPs()
                                bindCombo.model = bindCombo.refreshModel()

                                if (bindCombo.currentIndex < 0)
                                    bindCombo.currentIndex = 0
                            }

                            Wifi.bindAddress = bindCombo.currentIndex === 0
                                               ? "0.0.0.0"
                                               : bindCombo.currentText

                            var wifiOk = Wifi.startListening(parseInt(portEdit.text))
                            Backend.appLog("[连接] Wi-Fi设备"
                                           + (wifiOk ? "连接成功" : "连接失败")
                                           + "，监听="
                                           + Wifi.bindAddress
                                           + ":"
                                           + portEdit.text)
                            connectDialog.close()
                        }

                        checkTimer.start()
                    }
                }
            }
        }

        Connections {
            target: Serial

            function onOpenedChanged(b) {
                if (b && !_didSerialReset) {
                    _didSerialReset = true
                    serialKickTimer.restart()
                }
            }

            function onIsOpenedChanged(b) {
                if (b && !_didSerialReset) {
                    _didSerialReset = true
                    serialKickTimer.restart()
                }
            }
        }
    }

    Dialog {
        id: errDlg

        modal: true
        title: "连接失败"
        standardButtons: Dialog.Ok
        x: (Overlay.overlay.width - width) / 2
        y: (Overlay.overlay.height - height) / 2
        contentItem: Label {
            text: connectDialog._err.length ? connectDialog._err : "连接未建立。"
            wrapMode: Text.WordWrap
            padding: 16
            width: 420
        }
    }

    Connections {
        target: Serial

        function onLog(s) {
            Backend.appLog(s)
        }
    }

    Connections {
        target: Wifi

        function onLog(s) {
            Backend.appLog(s)
        }

        function onNewClientConnected(peer) {
            var ip = peerToIp(peer)

            Backend.appLog("[WiFi] 新客户端接入: "
                           + peer
                           + " (ip="
                           + ip
                           + ") -> 自动发送一次【读取状态】(#READ;%)")

            sendIRead()
        }
    }

    Connections {
        target: Hub

        function onLog(s) {
            Backend.appLog(s)
        }
    }

    Connections {
        target: Backend

        function onLastBoardNameChanged() {
            if (typeof Wifi === "undefined")
                return

            if (Wifi.activeClient === undefined || Wifi.activeClient < 0)
                return

            if (!Wifi.clientList || Wifi.activeClient >= Wifi.clientList.length)
                return

            var peer = Wifi.clientList[Wifi.activeClient]
            var ip = peerToIp(peer)

            var rawName = Backend.lastBoardName || ""
            rawName = rawName.trim()

            var m = nameDB.map || {}

            if (!rawName.length || rawName.toUpperCase() === "NULL") {
                if (m.hasOwnProperty(ip)) {
                    delete m[ip]
                    nameDB.map = m
                }

                Backend.appLog("[命名] 板卡上报 NULL/空名称，使用 IP 显示: " + ip)
            } else {
                m[ip] = rawName
                nameDB.map = m

                Backend.appLog("[命名] 从板卡自报获取名称 "
                               + ip
                               + " -> "
                               + rawName)
            }

            if (boardCombo) {
                boardCombo.model = ["全部"].concat(boardCombo._names())
                boardCombo.currentIndex = Wifi.activeClient >= 0
                                          ? Wifi.activeClient + 1
                                          : 0
            }
        }
    }

}
