import QtQuick
import QtQuick.Layouts

import Style 1.0

import "qrc:/ui/qml/Controls2"
import "qrc:/ui/qml/Controls2/TextTypes"

Item {
    id: root

    implicitWidth: column.implicitWidth
    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column

        width: parent.width
        height: implicitHeight

        spacing: 0

        H3TextType {
            Layout.fillWidth: true
            Layout.topMargin: 16

            text: qsTr("Country theme")
        }

        CaptionTextType {
            Layout.fillWidth: true
            Layout.bottomMargin: 8

            text: qsTr("Choose how the home screen uses country art.")
            wrapMode: Text.WordWrap
        }

        RadioItemType {
            Layout.fillWidth: true

            checked: CountryThemeController.mode === "full"
            text: qsTr("Heroines & country themes (63 countries)")
            onClicked: CountryThemeController.mode = "full"
        }

        RadioItemType {
            Layout.fillWidth: true

            checked: CountryThemeController.mode === "minimal"
            text: qsTr("Backgrounds & flags only")
            onClicked: CountryThemeController.mode = "minimal"
        }

        RadioItemType {
            Layout.fillWidth: true

            checked: CountryThemeController.mode === "classic"
            text: qsTr("Classic theme")
            showSeparator: false
            onClicked: CountryThemeController.mode = "classic"
        }

        CaptionTextType {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 8

            visible: CountryThemeController.mode === "classic"
            text: qsTr("The home screen uses the classic Amnezia theme. Open the gallery to preview countries, or switch mode to show a theme.")
            wrapMode: Text.WordWrap
        }

        ButtonType {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 8

            variant: ButtonType.Secondary
            text: qsTr("Heroines gallery")
            onClicked: gallery.open()
        }
    }

    CountryGalleryDialog {
        id: gallery
    }
}
