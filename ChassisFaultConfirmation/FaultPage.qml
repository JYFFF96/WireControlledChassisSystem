import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    required property string systemId

    function sections() {
        return AppConfig.sections(systemId)
    }

    function faultClickable(v) {
        if (v === undefined || v === null)
            return true

        if (v === true)
            return true

        if (v === false)
            return false

        var s = String(v).toLowerCase().trim()
        return s === "true" || s === "1" || s === "yes"
    }

    Flickable {
        anchors.fill: parent

        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 60

        clip: true

        Column {
            id: contentColumn

            width: parent.width

            spacing: 18
            padding: 16

            Repeater {
                model: root.sections()

                delegate: Column {
                    width: contentColumn.width - contentColumn.padding * 2
                    spacing: 10

                    Text {
                        text: modelData.title

                        font.pixelSize: 16
                        font.bold: true

                        color: "#111111"
                    }

                    Rectangle {
                        width: parent.width
                        height: grid.implicitHeight + 24

                        radius: 4
                        color: "transparent"

                        border.color: "#9b9b9b"
                        border.width: 1

                        GridLayout {
                            id: grid

                            anchors.fill: parent
                            anchors.margins: 12

                            columns: 3

                            rowSpacing: 12
                            columnSpacing: 8

                            Repeater {
                                model: modelData.items

                                delegate: SwitchTile {
                                    text: modelData.text
                                    key: modelData.key

                                    enabled: root.faultClickable(modelData.clickable)

                                    value: typeof Backend !== "undefined"
                                           && Backend.states
                                           && Backend.states[modelData.key] === true

                                    onToggleRequested: function(k, newValue) {
                                        if (!enabled)
                                            return

                                        if (typeof Backend === "undefined") {
                                            value = newValue
                                            return
                                        }

                                        var cur = modelData
                                        var allFaultItems = AppConfig.allFaults()

                                        function faultNameByKey(key) {
                                            for (var i = 0; i < allFaultItems.length; ++i) {
                                                if (allFaultItems[i].key === key)
                                                    return allFaultItems[i].text
                                            }
                                            return key
                                        }

                                        function setFaultByKey(key, value) {
                                            return Backend.setFaultSilent(key, value)
                                        }

                                        function forEachFault(callback) {
                                            for (var i = 0; i < allFaultItems.length; ++i) {
                                                callback(allFaultItems[i])
                                            }
                                        }

                                        function isSameGroup(f) {
                                            // 同一组以 ID + R 为准，确保跨页面/跨系统的两根线也能同步。
                                            return String(f.boardId) === String(cur.boardId)
                                                    && String(f.relayIndex) === String(cur.relayIndex)
                                        }

                                        function isSameLine(f) {
                                            return isSameGroup(f) && String(f.line) === String(cur.line)
                                        }

                                        // 关闭当前 line 的其它故障：每根线最多一种故障
                                        function closeSameLineOtherTypes() {
                                            forEachFault(function(f) {
                                                if (isSameLine(f) && f.key !== cur.key) {
                                                    setFaultByKey(f.key, false)
                                                }
                                            })
                                        }

                                        // 关闭同组两根线的所有短路
                                        function closeGroupShorts() {
                                            forEachFault(function(f) {
                                                if (isSameGroup(f) && String(f.faultType) === "short") {
                                                    setFaultByKey(f.key, false)
                                                }
                                            })
                                        }

                                        // 打开同组两根线的短路
                                        function openGroupShorts() {
                                            forEachFault(function(f) {
                                                if (isSameGroup(f) && String(f.faultType) === "short") {
                                                    setFaultByKey(f.key, true)
                                                }
                                            })
                                        }

                                        // 关闭同组两根线的非短路
                                        function closeGroupNonShorts() {
                                            forEachFault(function(f) {
                                                if (isSameGroup(f) && String(f.faultType) !== "short") {
                                                    setFaultByKey(f.key, false)
                                                }
                                            })
                                        }

                                        // 取消当前故障
                                        if (!newValue) {
                                            if (String(cur.faultType) === "short") {
                                                // 两条线的短路必须同时关闭
                                                closeGroupShorts()
                                            } else {
                                                setFaultByKey(cur.key, false)
                                            }
                                            return
                                        }

                                        // 开启短路：关闭同组其它故障，两根线短路同时打开
                                        if (String(cur.faultType) === "short") {
                                            closeGroupNonShorts()
                                            openGroupShorts()
                                            return
                                        }

                                        // 开启断路/虚接：
                                        // 1. 如果当前组处于短路，同组两根线短路同时关闭
                                        // 2. 当前 line 内三选一
                                        closeGroupShorts()
                                        closeSameLineOtherTypes()
                                        setFaultByKey(cur.key, true)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
