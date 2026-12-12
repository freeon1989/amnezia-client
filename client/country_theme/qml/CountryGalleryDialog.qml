import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Style 1.0

import "qrc:/ui/qml/Controls2"
import "qrc:/ui/qml/Controls2/TextTypes"

Popup {
    id: popup

    property string previewCode: ""

    readonly property int columns: width < 520 ? 2 : (width < 860 ? 3 : 4)
    readonly property var previewTheme: previewCode === "" ? null : CountryThemeController.themeByCode(previewCode)
    readonly property bool compact: width < 640

    modal: true
    padding: 0
    parent: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    width: Math.max(300, Math.min(parent ? parent.width - 24 : 360, 980))
    height: Math.max(420, Math.min(parent ? parent.height - 24 : 640, 900))
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    onClosed: previewCode = ""

    background: Rectangle {
        radius: 20
        color: AmneziaStyle.color.bgSheet
        border.width: 1
        border.color: AmneziaStyle.color.borderSoft
    }

    contentItem: Item {
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                ButtonType {
                    visible: popup.previewCode !== ""
                    variant: ButtonType.Text
                    size: ButtonType.Small
                    text: qsTr("Back")
                    onClicked: popup.previewCode = ""
                }

                H3TextType {
                    Layout.fillWidth: true
                    text: popup.previewTheme ? popup.previewTheme.name : qsTr("Heroines gallery")
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                ButtonType {
                    variant: ButtonType.Text
                    size: ButtonType.Small
                    text: qsTr("Close")
                    onClicked: popup.close()
                }
            }

            CaptionTextType {
                Layout.fillWidth: true
                visible: CountryThemeController.mode === "classic" && popup.previewCode === ""
                text: qsTr("Classic theme is on. A pinned country appears on the home screen after you switch to heroines or backgrounds.")
                wrapMode: Text.WordWrap
            }

            SearchFieldType {
                id: searchField

                Layout.fillWidth: true
                visible: popup.previewCode === ""
                placeholderText: qsTr("Country or code")
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: popup.previewCode === ""

                Flickable {
                    id: scroller

                    anchors.fill: parent
                    contentWidth: width
                    contentHeight: grid.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    GridLayout {
                        id: grid

                        width: scroller.width
                        columns: popup.columns
                        columnSpacing: 8
                        rowSpacing: 8

                        Repeater {
                            id: countryRepeater

                            model: CountryThemeController.useRussianNames
                                  ? CountryThemeController.gallery(searchField.text)
                                  : CountryThemeController.gallery(searchField.text)

                            delegate: CountryGalleryCard {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.max(168, scroller.width / popup.columns * 1.15)

                                countryName: modelData.name
                                backgroundUrl: modelData.background
                                heroineUrl: modelData.heroine
                                flagUrl: modelData.flag

                                onClicked: popup.previewCode = modelData.code
                            }
                        }
                    }
                }

                CaptionTextType {
                    anchors.centerIn: parent
                    visible: countryRepeater.count === 0
                    text: qsTr("No countries")
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: popup.previewTheme !== null

                Image {
                    anchors.fill: parent
                    source: popup.previewTheme ? popup.previewTheme.background : ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    enabled: false
                }

                Rectangle {
                    anchors.fill: parent
                    color: Qt.rgba(AmneziaStyle.color.bgBase.r, AmneziaStyle.color.bgBase.g, AmneziaStyle.color.bgBase.b, 0.28)
                }

                Rectangle {
                    id: previewGlow

                    width: previewHeroine.width * 0.72
                    height: width
                    radius: width / 2
                    x: previewHeroine.x + (previewHeroine.width - width) / 2
                    y: previewHeroine.y + previewHeroine.height * 0.18
                    color: popup.previewTheme ? popup.previewTheme.glow : AmneziaStyle.color.transparent
                }

                Image {
                    id: previewHeroine

                    width: popup.compact ? parent.width * 0.72 : parent.width * 0.46
                    height: parent.height * 0.86
                    x: popup.compact ? (parent.width - width) / 2 : parent.width - width - 8
                    y: parent.height - height
                    source: popup.previewTheme ? popup.previewTheme.heroine : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: true
                    enabled: false
                }

                RowLayout {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 8

                    Image {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 20
                        source: popup.previewTheme ? popup.previewTheme.flag : ""
                        fillMode: Image.PreserveAspectFit
                        enabled: false
                    }

                    H3TextType {
                        text: popup.previewTheme ? popup.previewTheme.name : ""
                        color: AmneziaStyle.color.textStaticWhite
                    }
                }
            }

            CaptionTextType {
                Layout.fillWidth: true
                visible: popup.previewTheme !== null && CountryThemeController.pinnedCode === popup.previewCode
                text: qsTr("This country is pinned")
            }

            ButtonType {
                Layout.fillWidth: true
                visible: popup.previewTheme !== null
                enabled: CountryThemeController.pinnedCode !== popup.previewCode
                text: qsTr("Pin this theme")
                onClicked: CountryThemeController.pinCountry(popup.previewCode)
            }

            ButtonType {
                Layout.fillWidth: true
                visible: popup.previewTheme !== null
                variant: ButtonType.Secondary
                enabled: CountryThemeController.pinned
                text: qsTr("Auto by VPN")
                onClicked: CountryThemeController.clearPin()
            }
        }
    }
}
