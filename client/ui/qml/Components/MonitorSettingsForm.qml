import QtQuick
import QtQuick.Layouts

import Style 1.0

import "../Controls2"
import "../Controls2/TextTypes"

ColumnLayout {
    id: root

    spacing: 0

    BodyTextType {
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8
        text: qsTr("Integration")
        color: AmneziaStyle.color.textTertiary
    }

    CaptionTextType {
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 4
        Layout.bottomMargin: 8
        visible: MonitorController.statusText !== ""
        text: MonitorController.statusText
        color: MonitorController.reachable ? AmneziaStyle.color.textTertiary : AmneziaStyle.color.statusWarning
    }

    ListItemType {
        id: enabledRow

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16

        text: qsTr("Use local AmneziaMonitor")

        onClicked: {
            enabledSwitch.toggle()
            enabledSwitch.toggled()
        }

        SwitchType {
            id: enabledSwitch

            focusPolicy: Qt.NoFocus
            checked: MonitorController.enabled

            onToggled: function() {
                if (checked !== MonitorController.enabled)
                    MonitorController.enabled = checked
            }
        }
    }

    TextFieldType {
        id: urlField

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8

        headerText: qsTr("Monitor URL")
        textField.placeholderText: "http://127.0.0.1:8765"

        Component.onCompleted: textField.text = MonitorController.baseUrl

        textField.onEditingFinished: MonitorController.baseUrl = textField.text

        Connections {
            target: MonitorController

            function onBaseUrlChanged() {
                if (!urlField.textField.activeFocus)
                    urlField.textField.text = MonitorController.baseUrl
            }
        }
    }

    TextFieldType {
        id: tokenField

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8

        headerText: qsTr("Auth token")
        helperText: qsTr("Optional. Sent as X-Amnezia-Token")
        passwordToggle: true

        Component.onCompleted: textField.text = MonitorController.authToken

        textField.onEditingFinished: MonitorController.authToken = textField.text
    }

    ListItemType {
        id: themeRow

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8

        text: qsTr("Sync heroine theme while connected")
        subtitle: MonitorController.themeSyncNote !== "" ? MonitorController.themeSyncNote : ""

        onClicked: {
            themeSwitch.toggle()
            themeSwitch.toggled()
        }

        SwitchType {
            id: themeSwitch

            focusPolicy: Qt.NoFocus
            checked: MonitorController.themeSyncEnabled

            onToggled: function() {
                if (checked !== MonitorController.themeSyncEnabled)
                    MonitorController.themeSyncEnabled = checked
            }
        }
    }

    TextFieldType {
        id: foregroundField

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8

        headerText: qsTr("Refresh on this screen, seconds")
        textField.validator: IntValidator {
            bottom: 2
            top: 3600
        }

        Component.onCompleted: textField.text = MonitorController.foregroundPollSeconds

        textField.onEditingFinished: {
            const value = parseInt(textField.text, 10)
            if (!isNaN(value))
                MonitorController.foregroundPollSeconds = value
        }

        Connections {
            target: MonitorController

            function onPollIntervalChanged() {
                if (!foregroundField.textField.activeFocus)
                    foregroundField.textField.text = MonitorController.foregroundPollSeconds
            }
        }
    }

    TextFieldType {
        id: backgroundField

        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 8

        headerText: qsTr("Background refresh, seconds")
        textField.validator: IntValidator {
            bottom: 2
            top: 3600
        }

        Component.onCompleted: textField.text = MonitorController.backgroundPollSeconds

        textField.onEditingFinished: {
            const value = parseInt(textField.text, 10)
            if (!isNaN(value))
                MonitorController.backgroundPollSeconds = value
        }

        Connections {
            target: MonitorController

            function onPollIntervalChanged() {
                if (!backgroundField.textField.activeFocus)
                    backgroundField.textField.text = MonitorController.backgroundPollSeconds
            }
        }
    }

    ButtonType {
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 16

        text: qsTr("Open AmneziaMonitor")
        variant: ButtonType.Secondary

        onClicked: MonitorController.openMonitor()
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
}
