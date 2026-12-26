import QtQuick
import QtQuick.Layouts

import Style 1.0

import "../Controls2"
import "../Controls2/TextTypes"

Item {
    id: root

    property string serverName
    property string hostName
    property bool online: false
    property string pingText
    property string cpuText
    property string ramText
    property string uptimeText
    property string trafficText
    property bool blockAlert: false
    property int peersOnline: -1
    property int peersTotal: -1

    implicitWidth: card.implicitWidth
    implicitHeight: card.implicitHeight

    Rectangle {
        id: card

        width: root.width
        implicitHeight: column.implicitHeight + 24
        radius: 16
        color: AmneziaStyle.color.bgSurface
        border.width: 1
        border.color: root.blockAlert ? AmneziaStyle.color.statusDestructive : AmneziaStyle.color.borderSoft

        ColumnLayout {
            id: column

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 12
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                BodyTextType {
                    Layout.fillWidth: true
                    text: root.serverName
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
                visible: root.hostName !== ""
                text: root.hostName
                color: AmneziaStyle.color.textTertiary
                maximumLineCount: 1
                elide: Text.ElideRight
            }

            SmallTextType {
                Layout.fillWidth: true
                text: qsTr("Ping %1 · CPU %2 · RAM %3").arg(root.pingText).arg(root.cpuText).arg(root.ramText)
                color: AmneziaStyle.color.textSecondary
            }

            SmallTextType {
                Layout.fillWidth: true
                visible: root.uptimeText !== "" || root.trafficText !== ""
                text: {
                    const parts = []
                    if (root.uptimeText !== "")
                        parts.push(qsTr("Uptime %1").arg(root.uptimeText))
                    if (root.trafficText !== "")
                        parts.push(qsTr("Traffic now %1").arg(root.trafficText))
                    return parts.join(" · ")
                }
                color: AmneziaStyle.color.textSecondary
            }

            SmallTextType {
                Layout.fillWidth: true
                visible: root.peersOnline >= 0
                text: qsTr("%1 / %2 peers").arg(root.peersOnline).arg(root.peersTotal < 0 ? root.peersOnline : root.peersTotal)
                color: AmneziaStyle.color.textTertiary
            }

            StatusBadgeType {
                visible: root.blockAlert
                variant: StatusBadgeType.Destructive
                text: qsTr("Block / DPI")
            }
        }
    }
}
