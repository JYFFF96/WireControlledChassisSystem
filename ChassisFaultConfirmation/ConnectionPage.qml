import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Qt.labs.settings 1.1   // ← 新增：保存 UI 选择

Item {
    id: root
    anchors.fill: parent

    // 已连接/监听则视为“忙”，禁止切换模式
    readonly property bool busy: (Serial && Serial.isOpened) || (Wifi && Wifi.listening)

    // 记住“连接方式”：0=串口，1=Wi-Fi
    Settings {
        id: ui
        category: "ui.connection"
        property int mode: 0
    }

    function syncModeToReal() {
        // 以真实状态为准：Wi-Fi优先显示为1，其次串口0；都没连保持原值
        if (Wifi && Wifi.listening)        ui.mode = 1;
        else if (Serial && Serial.isOpened) ui.mode = 0;
    }

    // 首次进入页时，同步一遍（解决切页回来显示不对）
    Component.onCompleted: syncModeToReal()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 16

        // 顶部：连接方式
        RowLayout {
            spacing: 12
            Layout.fillWidth: true

            Label { text: "连接方式：" }
            ComboBox {
                id: connType
                model: [ "串口", "Wi-Fi" ]
                currentIndex: ui.mode                 // ← 和设置双向绑定
                enabled: !root.busy
                onActivated: ui.mode = currentIndex   // 用户切换时更新记忆
            }
        }

        // ================= 串口 =================
        Frame {
            id: widget_com
            visible: connType.currentIndex === 0
            Layout.fillWidth: true
            padding: 16

            ColumnLayout {
                anchors.margins: 12
                anchors.fill: parent
                spacing: 12

                RowLayout {
                    spacing: 12
                    Label { text: "串口号：" }
                    ComboBox {
                        id: portCombo
                        model: Serial ? Serial.portNames : []
                        Layout.preferredWidth: 220
                        enabled: !(Serial && Serial.isOpened)

                        // 首次进入刷新一次；下拉弹出再刷新一次（热插拔更准）
                        Component.onCompleted: if (Serial) Serial.refresh()
                        onPressedChanged: if (pressed && Serial) Serial.refresh()
                    }
                }

                RowLayout {
                    spacing: 12
                    Label { text: "波特率：" }
                    ComboBox {
                        id: baudCombo
                        model: [ "9600", "19200", "38400", "57600", "115200", "230400" ]
                        currentIndex: 4   // 115200
                        Layout.preferredWidth: 220
                        enabled: !(Serial && Serial.isOpened)
                    }
                }

                RowLayout {
                    spacing: 16
                    Button {
                        text: (Serial && Serial.isOpened) ? "关闭串口" : "打开串口"
                        onClicked: {
                            if (!Serial) return
                            if (Serial.isOpened) {
                                Serial.close()
                            } else {
                                const port = portCombo.currentText
                                const baud = parseInt(baudCombo.currentText)
                                Serial.open(port, baud)
                                ui.mode = 0          // 打开串口后记住为“串口”
                            }
                            // 防守：根据真实状态再同步一遍
                            syncModeToReal()
                        }
                    }
                    Label {
                        text: (Serial && Serial.isOpened) ? "已连接" : "未连接"
                        color: (Serial && Serial.isOpened) ? "seagreen" : "gray"
                    }
                }
            }
        }

        // ================= Wi-Fi（TCP Server） =================
        Frame {
            id: widget_wifi
            visible: connType.currentIndex === 1
            Layout.fillWidth: true
            padding: 16

            ColumnLayout {
                anchors.margins: 12
                anchors.fill: parent
                spacing: 12

                RowLayout {
                    spacing: 12
                    Label { text: "监听端口：" }
                    TextField {
                        id: portEdit
                        text: "8088"
                        validator: IntValidator { bottom: 1; top: 65535 }
                        Layout.preferredWidth: 160
                        enabled: !(Wifi && Wifi.listening)
                    }
                }

                RowLayout {
                    spacing: 12
                    Label { text: "绑定地址：" }
                    ComboBox {
                        id: bindCombo
                        Layout.preferredWidth: 260
                        // 第0项固定“所有地址(0.0.0.0)”，其后拼接本机 IPv4
                        model: Wifi ? [ "所有地址 (0.0.0.0)" ].concat(Wifi.hostIPv4List || [])
                                    : [ "所有地址 (0.0.0.0)" ]
                        enabled: !(Wifi && Wifi.listening)

                        Component.onCompleted: {
                            if (!Wifi) { currentIndex = 0; return }
                            const want = Wifi.bindAddress && Wifi.bindAddress.length ? Wifi.bindAddress : "0.0.0.0"
                            let idx = 0
                            for (let i = 1; i < model.length; ++i) {
                                if (model[i] === want) { idx = i; break }
                            }
                            currentIndex = idx
                        }

                        onActivated: (i) => {
                            if (!Wifi) return
                            Wifi.bindAddress = (i === 0 ? "0.0.0.0" : bindCombo.currentText)
                        }
                    }
                }

                RowLayout {
                    spacing: 16
                    Button {
                        text: (Wifi && Wifi.listening) ? "停止监听" : "开始监听"
                        onClicked: {
                            if (!Wifi) return
                            Wifi.bindAddress = (bindCombo.currentIndex === 0 ? "0.0.0.0" : bindCombo.currentText)
                            if (Wifi.listening) {
                                Wifi.stopListening()
                            } else {
                                Wifi.startListening(parseInt(portEdit.text))
                                ui.mode = 1          // 开始监听后记住为“Wi-Fi”
                            }
                            // 防守：根据真实状态再同步一遍
                            syncModeToReal()
                        }
                    }
                    Label {
                        text: (Wifi && Wifi.listening) ? "监听中" : "未监听"
                        color: (Wifi && Wifi.listening) ? "seagreen" : "gray"
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }

    }
}
