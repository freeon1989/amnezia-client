import QtQuick
import QtQuick.Layouts

import Style 1.0

import "qrc:/ui/qml/Controls2/TextTypes"

Rectangle {
    id: root

    property string countryName
    property string backgroundUrl
    property string heroineUrl
    property string flagUrl

    signal clicked()

    radius: 16
    clip: true
    color: AmneziaStyle.color.bgBase
    border.width: 1
    border.color: AmneziaStyle.color.borderSoft

    Image {
        anchors.fill: parent

        source: root.backgroundUrl
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        enabled: false
    }

    Image {
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        width: parent.width * 0.64
        height: parent.height
        source: root.heroineUrl
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        cache: true
        enabled: false
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        height: 52
        color: Qt.rgba(AmneziaStyle.color.bgBase.r, AmneziaStyle.color.bgBase.g, AmneziaStyle.color.bgBase.b, 0.78)
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10

        spacing: 8

        Image {
            Layout.preferredWidth: 22
            Layout.preferredHeight: 16
            Layout.alignment: Qt.AlignVCenter

            source: root.flagUrl
            fillMode: Image.PreserveAspectFit
            enabled: false
        }

        BodyTextType {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter

            text: root.countryName
            color: AmneziaStyle.color.textPrimary
            elide: Text.ElideRight
            maximumLineCount: 1
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
