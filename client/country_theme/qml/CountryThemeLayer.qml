import QtQuick

import Style 1.0

import "qrc:/ui/qml/Controls2/TextTypes"

Item {
    id: root

    function syncFromApp() {
        CountryThemeController.noteServer(
                    ServersUiController.defaultServerName,
                    ServersUiController.defaultServerDescriptionCollapsed + "\n"
                    + ServersUiController.defaultServerDescriptionExpanded + "\n"
                    + ServersUiController.defaultServerImagePathCollapsed)
        CountryThemeController.noteServerCountry(ServersUiController.defaultServerCountryCode)
        CountryThemeController.setVpnConnected(ConnectionController.isConnected)
        CountryThemeController.useRussianNames = LanguageUiController.currentLanguageName === "Русский"
    }

    property bool backdropReady: false

    function loadBackground() {
        const url = CountryThemeController.backgroundUrl
        if (url === "")
            return
        if ((photoA.front && photoA.loadedSource === url) || (photoB.front && photoB.loadedSource === url))
            return
        const hidden = photoA.front ? photoB : photoA
        const shown = hidden === photoA ? photoB : photoA
        hidden.loadedSource = url
        hidden.source = url
        if (hidden.status === Image.Ready) {
            hidden.front = true
            shown.front = false
        }
    }

    Component.onCompleted: {
        root.syncFromApp()
        photoA.loadedSource = CountryThemeController.backgroundUrl
        photoA.source = photoA.loadedSource
        photoA.front = true
        photoB.front = false
        root.backdropReady = true
    }

    Connections {
        target: ServersUiController

        function onDefaultServerIdChanged() {
            root.syncFromApp()
        }
    }

    Connections {
        target: ConnectionController

        function onConnectionStateChanged() {
            root.syncFromApp()
        }
    }

    Connections {
        target: LanguageUiController

        function onTranslationsUpdated() {
            root.syncFromApp()
        }
    }

    Item {
        anchors.fill: parent
        visible: CountryThemeController.showArtwork

        Image {
            id: photoA

            property bool front: true
            property string loadedSource: ""

            anchors.fill: parent
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            enabled: false
            opacity: front ? 1 : 0

            Behavior on opacity {
                NumberAnimation {
                    duration: 460
                    easing.type: Easing.OutCubic
                }
            }

            onStatusChanged: {
                if (status === Image.Ready && loadedSource === CountryThemeController.backgroundUrl && !front) {
                    front = true
                    photoB.front = false
                }
            }
        }

        Image {
            id: photoB

            property bool front: false
            property string loadedSource: ""

            anchors.fill: parent
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            enabled: false
            opacity: front ? 1 : 0

            Behavior on opacity {
                NumberAnimation {
                    duration: 460
                    easing.type: Easing.OutCubic
                }
            }

            onStatusChanged: {
                if (status === Image.Ready && loadedSource === CountryThemeController.backgroundUrl && !front) {
                    front = true
                    photoA.front = false
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            color: AmneziaStyle.color.bgBase
            opacity: 0.34
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(AmneziaStyle.color.bgBase.r, AmneziaStyle.color.bgBase.g, AmneziaStyle.color.bgBase.b, 0.62)
                }
                GradientStop {
                    position: 0.42
                    color: Qt.rgba(AmneziaStyle.color.bgBase.r, AmneziaStyle.color.bgBase.g, AmneziaStyle.color.bgBase.b, 0.08)
                }
                GradientStop {
                    position: 1.0
                    color: Qt.rgba(AmneziaStyle.color.bgBase.r, AmneziaStyle.color.bgBase.g, AmneziaStyle.color.bgBase.b, 0.78)
                }
            }
        }

        Rectangle {
            id: heroineGlow

            visible: CountryThemeController.showHeroine
            width: heroine.width * 0.78
            height: width
            radius: width / 2
            x: heroine.x + (heroine.width - width) / 2
            y: heroine.y + heroine.height * 0.16
            color: CountryThemeController.glow
            enabled: false
        }

        Image {
            id: heroine

            readonly property bool compact: root.width < 760
            readonly property bool narrow: root.width < 420

            enabled: false
            opacity: CountryThemeController.showHeroine ? 1 : 0
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: true
            smooth: true
            mipmap: true
            source: CountryThemeController.heroineUrl
            width: compact ? (narrow ? Math.min(root.width * 0.46, 190) : Math.min(root.width * 0.48, 280))
                           : Math.min(root.width * 0.42, 520)
            height: compact ? (narrow ? Math.min(root.height * 0.34, 270) : Math.min(root.height * 0.54, 460))
                            : Math.min(root.height * 0.90, 820)
            x: root.width - width - (compact ? 0 : 8)
            y: root.height - height - (compact ? Math.max(root.height * 0.22, 148) : 0)

            Behavior on opacity {
                NumberAnimation {
                    duration: 280
                }
            }
        }

        Rectangle {
            id: badge

            visible: CountryThemeController.showBadge && CountryThemeController.countryName !== ""
            radius: height / 2
            color: Qt.rgba(AmneziaStyle.color.bgSurface.r, AmneziaStyle.color.bgSurface.g, AmneziaStyle.color.bgSurface.b, 0.94)
            border.width: 1
            border.color: AmneziaStyle.color.borderSoft
            x: 16
            y: PageController.safeAreaTopMargin + 12
            implicitWidth: badgeRow.implicitWidth + 22
            implicitHeight: badgeRow.implicitHeight + 12
            width: implicitWidth
            height: implicitHeight

            Rectangle {
                width: 3
                radius: 2
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.leftMargin: 8
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                color: CountryThemeController.accent
            }

            Row {
                id: badgeRow

                anchors.centerIn: parent
                anchors.horizontalCenterOffset: 4
                spacing: 8

                Image {
                    width: 22
                    height: 16
                    anchors.verticalCenter: parent.verticalCenter
                    visible: CountryThemeController.flagUrl !== ""
                    source: CountryThemeController.flagUrl
                    fillMode: Image.PreserveAspectFit
                    enabled: false
                }

                Column {
                    spacing: 0

                    BodyTextType {
                        text: CountryThemeController.countryName
                        color: AmneziaStyle.color.textPrimary
                    }

                    CaptionTextType {
                        readonly property string pingText: {
                            if (CountryThemeController.pinned) {
                                return ""
                            }
                            return ServerLatencyController.revision >= 0
                                    ? ServerLatencyController.pingTextForServer(ServersUiController.defaultServerId) : ""
                        }
                        readonly property string detailText: {
                            const detail = CountryThemeController.badgeDetail
                            if (detail === "") {
                                return pingText
                            }
                            if (pingText === "") {
                                return detail
                            }
                            return detail + " · " + pingText
                        }

                        visible: detailText !== ""
                        text: detailText
                        color: AmneziaStyle.color.textSecondary
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: gallery.open()
            }
        }
    }

    CountryGalleryDialog {
        id: gallery
    }

    Connections {
        target: CountryThemeController

        function onThemeChanged() {
            if (root.backdropReady)
                root.loadBackground()
        }
    }
}
