import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import PageEnum 1.0
import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Config"

PageType {
    id: root

    property bool isAppSplitTinnelingEnabled: Qt.platform.os === "windows" || Qt.platform.os === "android"
    readonly property bool ruTrafficSupported: Qt.platform.os === "windows" || Qt.platform.os === "linux" || Qt.platform.os === "android"

    function selectRuTrafficMode(mode) {
        if (SettingsController.ruTrafficMode === mode)
            return

        SettingsController.ruTrafficMode = mode
        if (ConnectionController.isConnected)
            PageController.showNotificationMessage(qsTr("Russian traffic mode applies on the next connection"))
    }

    function ruSubnetSourceLabel(source) {
        if (source === "builtin")
            return qsTr("Built-in")
        if (source === "cached")
            return qsTr("Cached")
        if (source === "updated")
            return qsTr("Updated")
        return ""
    }

    function ruSubnetStatusText() {
        if (RuSubnetUpdater.updateStatus === "loading")
            return qsTr("Updating…")
        if (RuSubnetUpdater.updateStatus === "success")
            return qsTr("Subnet list updated")
        if (RuSubnetUpdater.updateStatus === "error")
            return qsTr("Could not update the subnet list. Using the previous list.")
        return ""
    }

    FlickableType {
        id: flickable

        anchors.top: parent.top

        contentHeight: content.implicitHeight

        ColumnLayout {
            id: content

            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right

            spacing: 0

            NavigationBarType {
                Layout.fillWidth: true

                title: qsTr("Connection")
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.bottomMargin: 24 + PageController.safeAreaBottomMargin

                spacing: 0

                ListItemType {
                    id: amneziaDnsRow

                    Layout.fillWidth: true

                    text: qsTr("Use AmneziaDNS")
                    subtitle: qsTr("If AmneziaDNS is installed on the server")

                    onClicked: {
                        amneziaDnsSwitch.toggle()
                        amneziaDnsSwitch.toggled()
                    }

                    SwitchType {
                        id: amneziaDnsSwitch

                        focusPolicy: Qt.NoFocus

                        checked: SettingsController.isAmneziaDnsEnabled()
                        onToggled: function() {
                            if (checked !== SettingsController.isAmneziaDnsEnabled()) {
                                SettingsController.toggleAmneziaDns(checked)
                            }
                        }
                    }
                }

                ListItemType {
                    id: dnsServersButton

                    Layout.fillWidth: true

                    text: qsTr("DNS servers")
                    subtitle: qsTr("When AmneziaDNS is not used or installed")
                    trailingIconSource: "qrc:/images/controls/chevron-right.svg"

                    onClicked: {
                        PageController.goToPage(PageEnum.PageSettingsDns)
                    }
                }

                ListItemType {
                    id: splitTunnelingButton

                    Layout.fillWidth: true

                    text: qsTr("Site-based split tunneling")
                    subtitle: qsTr("Allows you to select which sites you want to access through the VPN")
                    trailingIconSource: "qrc:/images/controls/chevron-right.svg"

                    onClicked: {
                        PageController.goToPage(PageEnum.PageSettingsSplitTunneling)
                    }
                }

                ListItemType {
                    id: splitTunnelingButton2

                    Layout.fillWidth: true

                    visible: root.isAppSplitTinnelingEnabled

                    text: qsTr("App-based split tunneling")
                    subtitle: qsTr("Allows you to use the VPN only for certain Apps")
                    trailingIconSource: "qrc:/images/controls/chevron-right.svg"

                    onClicked: {
                        PageController.goToPage(PageEnum.PageSettingsAppSplitTunneling)
                    }
                }

                H3TextType {
                    Layout.fillWidth: true
                    Layout.topMargin: 16

                    visible: root.ruTrafficSupported
                    text: qsTr("Russian traffic")
                }

                CaptionTextType {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8

                    visible: root.ruTrafficSupported
                    text: qsTr("Bypass sends Russian traffic directly for masking. Strict Block drops it while VPN is on.")
                }

                RadioItemType {
                    Layout.fillWidth: true

                    visible: root.ruTrafficSupported
                    checked: SettingsController.ruTrafficMode === 0
                    text: qsTr("RU Bypass (Default)")

                    onClicked: root.selectRuTrafficMode(0)
                }

                RadioItemType {
                    Layout.fillWidth: true

                    visible: root.ruTrafficSupported
                    checked: SettingsController.ruTrafficMode === 1
                    text: qsTr("Strict RU Block")

                    onClicked: root.selectRuTrafficMode(1)
                }

                RadioItemType {
                    Layout.fillWidth: true

                    visible: root.ruTrafficSupported
                    checked: SettingsController.ruTrafficMode === 2
                    text: qsTr("Off")

                    onClicked: root.selectRuTrafficMode(2)
                }

                ListItemType {
                    Layout.fillWidth: true

                    visible: root.ruTrafficSupported
                    text: qsTr("Update subnet lists daily")
                    subtitle: qsTr("Download the Russian IPv4 list once a day")

                    onClicked: {
                        ruSubnetAutoUpdate.toggle()
                        ruSubnetAutoUpdate.toggled()
                    }

                    SwitchType {
                        id: ruSubnetAutoUpdate

                        focusPolicy: Qt.NoFocus

                        checked: RuSubnetUpdater.autoUpdateEnabled
                        onToggled: function() {
                            if (checked !== RuSubnetUpdater.autoUpdateEnabled)
                                RuSubnetUpdater.autoUpdateEnabled = checked
                        }
                    }
                }

                CaptionTextType {
                    id: ruSubnetSummary

                    Layout.fillWidth: true
                    Layout.topMargin: 8

                    visible: root.ruTrafficSupported
                    bottomPadding: Math.max(2, ruSubnetSummary.overflow)
                    text: qsTr("Last updated: %1\nSource: %2\nSubnets: %3")
                          .arg(RuSubnetUpdater.lastUpdated.length > 0 ? RuSubnetUpdater.lastUpdated : "—")
                          .arg(root.ruSubnetSourceLabel(RuSubnetUpdater.source))
                          .arg(RuSubnetUpdater.subnetCount)
                }

                ButtonType {
                    Layout.fillWidth: true
                    Layout.topMargin: 8

                    visible: root.ruTrafficSupported
                    variant: ButtonType.Secondary
                    size: ButtonType.Medium
                    text: qsTr("Update now")
                    loading: RuSubnetUpdater.updating
                    enabled: !RuSubnetUpdater.updating

                    onClicked: RuSubnetUpdater.updateNow()
                }

                CaptionTextType {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    Layout.bottomMargin: 8

                    visible: root.ruTrafficSupported && root.ruSubnetStatusText() !== ""
                    text: root.ruSubnetStatusText()
                    color: RuSubnetUpdater.updateStatus === "error" ? AmneziaStyle.color.statusDestructive
                                                                     : (RuSubnetUpdater.updateStatus === "success" ? AmneziaStyle.color.statusSuccess
                                                                                                                   : AmneziaStyle.color.textTertiary)
                }

                ListItemType {
                    id: killSwitchButton

                    Layout.fillWidth: true

                    visible: !GC.isMobile()

                    text: qsTr("KillSwitch")
                    subtitle: qsTr("Blocks network connections without VPN")
                    trailingIconSource: "qrc:/images/controls/chevron-right.svg"

                    onClicked: {
                        PageController.goToPage(PageEnum.PageSettingsKillSwitch)
                    }
                }
            }
        }
    }
}
