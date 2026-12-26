import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Components"

PageType {
    id: root

    Component.onCompleted: MonitorController.setScreenActive(true)
    Component.onDestruction: MonitorController.setScreenActive(false)
    onVisibleChanged: MonitorController.setScreenActive(visible)

    Connections {
        target: LanguageUiController

        function onTranslationsUpdated() {
            MonitorController.reformat()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        NavigationBarType {
            Layout.fillWidth: true
            title: qsTr("Monitor and devices")
        }

        ListViewType {
            id: devicesView

            Layout.fillWidth: true
            Layout.fillHeight: true

            model: MonitorController.devices
            spacing: 0
            bottomMargin: 16 + PageController.safeAreaBottomMargin

            section.property: "server"
            section.criteria: ViewSection.FullString
            section.delegate: Item {
                width: devicesView.width
                height: 36

                SmallTextType {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    text: section
                    color: AmneziaStyle.color.textTertiary
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
            }

            header: ColumnLayout {
                width: devicesView.width
                spacing: 0

                CaptionTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    visible: MonitorController.statusText !== ""
                    text: MonitorController.statusText
                    color: MonitorController.reachable ? AmneziaStyle.color.textTertiary : AmneziaStyle.color.statusWarning
                }

                ButtonType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8

                    text: qsTr("Refresh")
                    variant: ButtonType.Tonal
                    loading: MonitorController.refreshing

                    onClicked: MonitorController.refresh()
                }

                BodyTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 24
                    text: qsTr("Server health")
                    color: AmneziaStyle.color.textTertiary
                }

                Repeater {
                    model: MonitorController.servers

                    delegate: MonitorServerCard {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 16
                        Layout.topMargin: 8

                        required property var modelData

                        serverName: modelData.name || ""
                        hostName: modelData.host || ""
                        online: !!modelData.online
                        pingText: modelData.pingText || ""
                        cpuText: modelData.cpuText || ""
                        ramText: modelData.ramText || ""
                        uptimeText: modelData.uptimeText || ""
                        trafficText: modelData.trafficText || ""
                        blockAlert: !!modelData.blockAlert
                        peersOnline: modelData.peersOnline === undefined ? -1 : modelData.peersOnline
                        peersTotal: modelData.peersTotal === undefined ? -1 : modelData.peersTotal
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 12
                    visible: MonitorController.bestServerName !== ""
                    spacing: 2

                    CaptionTextType {
                        Layout.fillWidth: true
                        text: qsTr("Best server")
                        color: AmneziaStyle.color.textAccent
                    }

                    BodyTextType {
                        Layout.fillWidth: true
                        text: MonitorController.bestServerName
                        color: AmneziaStyle.color.textPrimary
                    }

                    SmallTextType {
                        Layout.fillWidth: true
                        visible: MonitorController.bestServerHint !== ""
                        text: MonitorController.bestServerHint
                        color: AmneziaStyle.color.textSecondary
                    }
                }

                BodyTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 24
                    text: qsTr("Devices")
                    color: AmneziaStyle.color.textTertiary
                }

                TextFieldType {
                    id: searchField

                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8

                    headerText: qsTr("Search devices or servers")
                    textField.onTextChanged: MonitorController.searchText = textField.text
                }

                ListItemType {
                    id: onlineRow

                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16

                    text: qsTr("Online only")

                    onClicked: {
                        onlineSwitch.toggle()
                        onlineSwitch.toggled()
                    }

                    SwitchType {
                        id: onlineSwitch

                        focusPolicy: Qt.NoFocus
                        checked: MonitorController.onlineOnly

                        onToggled: function() {
                            if (checked !== MonitorController.onlineOnly)
                                MonitorController.onlineOnly = checked
                        }
                    }
                }

                Flickable {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    Layout.bottomMargin: 8
                    Layout.preferredHeight: serverRow.implicitHeight

                    contentWidth: serverRow.implicitWidth
                    contentHeight: serverRow.implicitHeight
                    flickableDirection: Flickable.HorizontalFlick
                    clip: true

                    Row {
                        id: serverRow
                        spacing: 8

                        ButtonType {
                            text: qsTr("All servers")
                            size: ButtonType.Small
                            variant: MonitorController.serverFilter === "" ? ButtonType.Primary : ButtonType.Secondary

                            onClicked: MonitorController.serverFilter = ""
                        }

                        Repeater {
                            model: MonitorController.serverNames

                            delegate: ButtonType {
                                required property string modelData

                                text: modelData
                                size: ButtonType.Small
                                variant: MonitorController.serverFilter === modelData ? ButtonType.Primary : ButtonType.Secondary

                                onClicked: {
                                    MonitorController.serverFilter = MonitorController.serverFilter === modelData ? "" : modelData
                                }
                            }
                        }
                    }
                }
            }

            delegate: Item {
                id: deviceDelegate

                required property string name
                required property bool online
                required property string handshake
                required property string rx
                required property string tx
                required property string protocol
                required property string vpnIp

                width: devicesView.width
                height: deviceRow.implicitHeight

                MonitorDeviceRow {
                    id: deviceRow

                    width: deviceDelegate.width
                    deviceName: deviceDelegate.name
                    online: deviceDelegate.online
                    handshakeText: deviceDelegate.handshake
                    rxText: deviceDelegate.rx
                    txText: deviceDelegate.tx
                    protocolName: deviceDelegate.protocol
                    vpnAddress: deviceDelegate.vpnIp
                }
            }

            footer: Item {
                width: devicesView.width
                height: emptyLabel.visible ? emptyLabel.implicitHeight + 32 : 8

                CaptionTextType {
                    id: emptyLabel

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.topMargin: 12

                    visible: MonitorController.devices.count === 0
                    horizontalAlignment: Text.AlignHCenter
                    text: MonitorController.hasDevices ? qsTr("No devices match this filter") : qsTr("No devices yet")
                }
            }
        }
    }
}
