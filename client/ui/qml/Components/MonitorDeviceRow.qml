import QtQuick
import QtQuick.Layouts

import Style 1.0

import "../Controls2"
import "../Controls2/TextTypes"

Item {
    id: root

    property string deviceName
    property bool online: false
    property string handshakeText
    property string rxText
    property string txText
    property string protocolName
    property string vpnAddress

    implicitHeight: column.implicitHeight + 16

    ColumnLayout {
        id: column

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.topMargin: 8
        spacing: 2

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            BodyTextType {
                Layout.fillWidth: true
                text: root.deviceName
                color: AmneziaStyle.color.textPrimary
                maximumLineCount: 1
                elide: Text.ElideRight
            }

            StatusBadgeType {
                variant: root.online ? StatusBadgeType.Success : StatusBadgeType.Neutral
                dot: true
                text: root.online ? qsTr("Online") : qsTr("Offline")
            }
        }

        SmallTextType {
            Layout.fillWidth: true
            visible: detailText !== ""
            text: detailText
            color: AmneziaStyle.color.textSecondary
            maximumLineCount: 2
            elide: Text.ElideRight

            readonly property string detailText: {
                const parts = []
                if (root.protocolName !== "")
                    parts.push(root.protocolName)
                if (root.vpnAddress !== "")
                    parts.push(root.vpnAddress)
                return parts.join(" · ")
            }
        }

        CaptionTextType {
            Layout.fillWidth: true
            text: qsTr("Last handshake: %1").arg(root.handshakeText)
            color: AmneziaStyle.color.textTertiary
        }

        CaptionTextType {
            Layout.fillWidth: true
            text: qsTr("Downloaded %1 · Uploaded %2").arg(root.rxText).arg(root.txText)
            color: AmneziaStyle.color.textSecondary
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
