import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import SortFilterProxyModel 0.2

import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Components"

PageType {
    id: root

    property string appQuery

    Component.onCompleted: AppMonitorController.setScreenActive(true)
    Component.onDestruction: AppMonitorController.setScreenActive(false)
    onVisibleChanged: AppMonitorController.setScreenActive(visible)

    Connections {
        target: AppMonitorController

        function onBypassChanged(enabled) {
            if (enabled && ConnectionController.isConnected)
                PageController.showNotificationMessage(qsTr("Bypass applies the next time the VPN connects"))
        }
    }

    function limitationText(code) {
        switch (code) {
        case "desktop":
            return qsTr("Per-app traffic is not available on this system yet. Apps you already bypass are listed below.")
        case "windows-service":
            return qsTr("FreeonVPN service is not running, so live app traffic cannot be read.")
        case "windows-tables":
            return qsTr("Windows could not read the connection table.")
        case "android-old":
            return qsTr("Live per-app attribution needs Android 10 or a readable connection table.")
        case "android-limited":
            return qsTr("This device hides other apps' connections. Installed apps are listed below. Russia traffic can go direct, and external traffic can go through the VPN.")
        case "unreadable":
            return qsTr("The traffic snapshot could not be read.")
        default:
            return ""
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        NavigationBarType {
            Layout.fillWidth: true
            title: qsTr("App monitor")
        }

        ListViewType {
            id: appsView

            Layout.fillWidth: true
            Layout.fillHeight: true

            model: SortFilterProxyModel {
                id: proxyApps
                sourceModel: AppMonitorController.apps
                filters: RegExpFilter {
                    roleName: "searchText"
                    pattern: root.appQuery === "" ? ".*" : (".*" + root.appQuery.replace(/[.*+?^${}()|[\]\\]/g, "\\$&") + ".*")
                    caseSensitivity: Qt.CaseInsensitive
                }
            }
            spacing: 0
            bottomMargin: 16 + PageController.safeAreaBottomMargin

            header: ColumnLayout {
                width: appsView.width
                spacing: 0

                CaptionTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    text: qsTr("Polling runs only while this screen is open, or while live monitoring is on.")
                    color: AmneziaStyle.color.textTertiary
                    wrapMode: Text.WordWrap
                }

                ListItemType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8

                    text: qsTr("Live monitoring")

                    onClicked: {
                        liveSwitch.toggle()
                        liveSwitch.toggled()
                    }

                    SwitchType {
                        id: liveSwitch

                        focusPolicy: Qt.NoFocus
                        checked: AppMonitorController.liveMonitoring

                        onToggled: function() {
                            if (checked !== AppMonitorController.liveMonitoring)
                                AppMonitorController.liveMonitoring = checked
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    visible: limitationLabel.text !== ""
                    implicitHeight: limitationLabel.implicitHeight + 24
                    radius: 16
                    color: AmneziaStyle.color.bgSurface
                    border.color: AmneziaStyle.color.borderSoft
                    border.width: 1

                    SmallTextType {
                        id: limitationLabel

                        anchors.fill: parent
                        anchors.margins: 12
                        text: root.limitationText(AppMonitorController.limitation)
                        color: AmneziaStyle.color.textSecondary
                        wrapMode: Text.WordWrap
                    }
                }

                BodyTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 24
                    text: qsTr("Probe log")
                    color: AmneziaStyle.color.textTertiary
                }

                CaptionTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    visible: AppMonitorController.probeLog.length === 0
                    text: qsTr("No VPN probes from watched apps")
                    color: AmneziaStyle.color.textSecondary
                    wrapMode: Text.WordWrap
                }

                Repeater {
                    model: AppMonitorController.probeLog

                    delegate: CaptionTextType {
                        required property var modelData

                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 16
                        Layout.topMargin: 6
                        text: qsTr("%1 reached %2 through the VPN").arg(modelData.appName).arg(modelData.target)
                               + " · " + Qt.formatTime(new Date(modelData.epochMs), "hh:mm:ss")
                        color: AmneziaStyle.color.statusWarning
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }

                BodyTextType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 24
                    text: qsTr("Apps")
                    color: AmneziaStyle.color.textTertiary
                }

                SearchFieldType {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 8
                    visible: Qt.platform.os === "android"
                    placeholderText: qsTr("Name or package")
                    onTextChanged: root.appQuery = text
                }
            }

            delegate: Item {
                id: appDelegate

                required property string appId
                required property string appName
                required property bool viaTunnel
                required property bool direct
                required property bool bypassed
                required property bool watched
                required property bool userWatched
                required property bool catalogWatched
                required property bool probe
                required property bool active
                required property string destinations
                required property string probeTargets

                width: appsView.width
                height: appRow.implicitHeight

                AppMonitorRow {
                    id: appRow

                    width: appDelegate.width
                    appId: appDelegate.appId
                    appName: appDelegate.appName
                    viaTunnel: appDelegate.viaTunnel
                    direct: appDelegate.direct
                    bypassed: appDelegate.bypassed
                    watched: appDelegate.watched
                    userWatched: appDelegate.userWatched
                    catalogWatched: appDelegate.catalogWatched
                    probe: appDelegate.probe
                    active: appDelegate.active
                    destinations: appDelegate.destinations
                    probeTargets: appDelegate.probeTargets
                }
            }

            footer: Item {
                width: appsView.width
                height: emptyLabel.visible ? emptyLabel.implicitHeight + 32 : 8

                CaptionTextType {
                    id: emptyLabel

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.topMargin: 12

                    visible: appsView.count === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: root.appQuery !== "" ? qsTr("No apps match this search")
                                               : (Qt.platform.os === "android" ? qsTr("No apps to show yet")
                                                                               : qsTr("No app traffic yet"))
                    color: AmneziaStyle.color.textSecondary
                }
            }
        }
    }
}
