import QtQuick
import QtQuick.Layouts

import Style 1.0

import "../Controls2"
import "../Controls2/TextTypes"

Item {
    id: root

    property string appId
    property string appName
    property bool viaTunnel: false
    property bool direct: false
    property bool bypassed: false
    property bool watched: false
    property bool userWatched: false
    property bool catalogWatched: false
    property bool probe: false
    property bool active: false
    property string destinations
    property string probeTargets
    property bool phoneApps: Qt.platform.os === "android"

    implicitHeight: column.implicitHeight + 16

    ColumnLayout {
        id: column

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.topMargin: 12
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Image {
                visible: root.phoneApps
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                asynchronous: true
                cache: true
                source: root.phoneApps ? "image://installedAppImage/" + root.appId : ""
                sourceSize.width: 32
                sourceSize.height: 32
            }

            BodyTextType {
                Layout.fillWidth: true
                text: root.appName !== "" ? root.appName : root.appId
                color: AmneziaStyle.color.textPrimary
                maximumLineCount: 1
                elide: Text.ElideRight
            }

            StatusBadgeType {
                visible: root.active
                variant: StatusBadgeType.Success
                dot: true
                text: qsTr("Active")
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 6

            StatusBadgeType {
                visible: root.probe
                variant: StatusBadgeType.Destructive
                text: qsTr("VPN probe")
            }

            StatusBadgeType {
                visible: root.viaTunnel
                variant: StatusBadgeType.Warning
                text: qsTr("Via VPN")
            }

            StatusBadgeType {
                visible: root.direct
                variant: StatusBadgeType.Neutral
                text: qsTr("Direct")
            }

            StatusBadgeType {
                visible: root.watched
                variant: StatusBadgeType.Recommendation
                text: qsTr("RU")
            }
        }

        CaptionTextType {
            Layout.fillWidth: true
            visible: root.probeTargets !== ""
            text: qsTr("Probe target: %1").arg(root.probeTargets)
            color: AmneziaStyle.color.statusDestructive
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        SmallTextType {
            Layout.fillWidth: true
            visible: root.destinations !== ""
            text: qsTr("Recent destinations: %1").arg(root.destinations)
            color: AmneziaStyle.color.textSecondary
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }

        CaptionTextType {
            Layout.fillWidth: true
            visible: root.destinations === "" && !root.active && (root.bypassed || root.watched || root.phoneApps)
            text: root.bypassed ? qsTr("Russia traffic goes direct")
                                : (root.phoneApps ? qsTr("External traffic goes through the VPN")
                                                  : (root.watched ? qsTr("Watched, no live traffic") : qsTr("In the bypass list")))
            color: AmneziaStyle.color.textTertiary
        }

        ButtonType {
            Layout.fillWidth: true
            visible: !root.phoneApps
            text: root.bypassed ? qsTr("Bypassed") : qsTr("Bypass VPN completely")
            size: ButtonType.Small
            variant: root.bypassed ? ButtonType.Secondary : ButtonType.Primary

            onClicked: AppMonitorController.toggleBypass(root.appId)
        }

        ButtonType {
            Layout.fillWidth: true
            visible: root.phoneApps
            text: qsTr("Russia · direct")
            size: ButtonType.Small
            variant: root.bypassed ? ButtonType.Primary : ButtonType.Secondary

            onClicked: AppMonitorController.setRussiaDirect(root.appId)
        }

        ButtonType {
            Layout.fillWidth: true
            visible: root.phoneApps
            text: qsTr("External · VPN")
            size: ButtonType.Small
            variant: root.bypassed ? ButtonType.Secondary : ButtonType.Primary

            onClicked: AppMonitorController.setExternalVpn(root.appId)
        }

        ButtonType {
            Layout.fillWidth: true
            visible: !root.catalogWatched
            text: root.userWatched ? qsTr("Stop watching") : qsTr("Watch as RU app")
            size: ButtonType.Small
            variant: ButtonType.Text

            onClicked: AppMonitorController.toggleWatch(root.appId)
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        height: 1
        color: AmneziaStyle.color.borderSoft
    }
}
