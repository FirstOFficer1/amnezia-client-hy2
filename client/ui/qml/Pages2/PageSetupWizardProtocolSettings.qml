import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import SortFilterProxyModel 0.2

import PageEnum 1.0
import ContainerProps 1.0
import ProtocolProps 1.0
import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Config"
import "../Components"

PageType {
    id: root

    property Item settingsItem: null

    SortFilterProxyModel {
        id: proxyContainersModel
        sourceModel: ContainersModel
        filters: [
            ValueFilter {
                roleName: "isCurrentlyProcessed"
                value: true
            }
        ]
    }

    FlickableType {
        id: flickable

        anchors.top: parent.top
        anchors.bottom: bottomBar.top

        contentHeight: content.implicitHeight + 16

        ColumnLayout {
            id: content

            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right

            spacing: 0

            Repeater {
                model: proxyContainersModel

                delegate: ColumnLayout {
                    id: delegateRoot

                    required property string name
                    required property string description
                    required property string detailedDescription
                    required property int dockerContainer
                    required property bool isTProxy
                    required property string containerString
                    readonly property bool hy2: containerString === "amnezia-hy2"
                    readonly property bool ready: !hy2 || (acceptTerms.checked && port.textField.acceptableInput && !InstallController.hy2Busy)

                    function provisionHy2(attach) {
                        if (InstallController.hy2Busy)
                            return
                        if (ConnectionController.isConnected) {
                            PageController.showNotificationMessage(qsTr("Сначала отключите VPN"))
                            return
                        }
                        var serverId = ServersUiController.processedServerId
                        var udpPort = attach ? 0 : Number(port.textField.text)
                        var merge = attach && mergeHy2.checked
                        PageController.goToPage(PageEnum.PageSetupWizardInstalling)
                        InstallController.installHysteria2(serverId, udpPort, merge)
                    }

                    function install() {
                        if (hy2) {
                            if (ready)
                                provisionHy2(false)
                            return
                        }
                        if (isTProxy) {
                            tproxyHostname.errorText = ""
                            tproxyEmail.errorText = ""

                            var host = TProxyConfigModel.sanitizeHostnameFieldText(tproxyHostname.textField.text)
                            var email = TProxyConfigModel.sanitizeAcmeEmailFieldText(tproxyEmail.textField.text)
                            tproxyHostname.textField.text = host
                            tproxyEmail.textField.text = email

                            var hasError = false

                            if (!TProxyConfigModel.isValidHostname(host)) {
                                tproxyHostname.errorText = qsTr("Enter a lowercase DNS hostname")
                                hasError = true
                            }
                            if (!TProxyConfigModel.isValidAcmeEmail(email)) {
                                tproxyEmail.errorText = qsTr("Enter a valid email for the TLS certificate")
                                hasError = true
                            }
                            if (hasError) {
                                return
                            }

                            port.textField.text = TProxyConfigModel.defaultPort()
                            TProxyConfigModel.setHostname(host)
                            TProxyConfigModel.setAcmeEmail(email)
                            TProxyConfigModel.setPort(TProxyConfigModel.defaultPort())
                            TProxyConfigModel.setHttpPort(TProxyConfigModel.defaultHttpPort())
                        } else if (!port.textField.acceptableInput &&
                                ContainerProps.containerTypeToString(dockerContainer) !== "torwebsite" &&
                                ContainerProps.containerTypeToString(dockerContainer) !== "ikev2") {
                            port.errorText = qsTr("The port must be in the range of 1 to 65535")
                            return
                        }

                        PageController.goToPage(PageEnum.PageSetupWizardInstalling);
                        InstallController.install(dockerContainer, port.textField.text, transportProtoSelector.currentIndex, ServersUiController.processedServerId)
                    }

                    Layout.fillWidth: true

                    spacing: 0

                    NavigationBarType {
                        Layout.fillWidth: true

                        title: qsTr("Installing %1").arg(delegateRoot.name)
                        description: delegateRoot.description
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 16

                        spacing: 12

                        ButtonType {
                            id: showDetailsButton

                            Layout.alignment: Qt.AlignLeft

                            variant: ButtonType.Text
                            size: ButtonType.Medium

                            text: qsTr("More detailed")

                            onClicked: {
                                showDetailsDrawer.open()
                            }
                        }

                        BodyTextType {
                            id: transportProtoHeader

                            Layout.fillWidth: true

                            text: qsTr("Network protocol")
                            color: AmneziaStyle.color.textTertiary
                        }

                        TransportProtoSelector {
                            id: transportProtoSelector

                            Layout.fillWidth: true
                        }

                        ColumnLayout {
                            visible: delegateRoot.hy2
                            Layout.fillWidth: true
                            spacing: 12
                            BodyTextType {
                                Layout.fillWidth: true
                                text: qsTr("Уже установлена на сервере?")
                            }
                            CaptionTextType {
                                Layout.fillWidth: true
                                color: AmneziaStyle.color.textTertiary
                                text: qsTr("Клиент прочитает порт и ключ по SSH. Настройки сервера останутся прежними.")
                            }
                            CheckBoxType {
                                id: mergeHy2
                                Layout.fillWidth: true
                                text: qsTr("Убрать отдельный профиль")
                                descriptionText: qsTr("Только если совпадут адрес, ключ, настройки и исходное название профиля.")
                            }
                            ButtonType {
                                Layout.fillWidth: true
                                variant: ButtonType.Text
                                size: ButtonType.Medium
                                enabled: !InstallController.hy2Busy
                                text: qsTr("Подключить установленную")
                                onClicked: delegateRoot.provisionHy2(true)
                            }
                            BodyTextType {
                                Layout.topMargin: 12
                                Layout.fillWidth: true
                                text: qsTr("Новая установка")
                            }
                            CaptionTextType {
                                Layout.fillWidth: true
                                color: AmneziaStyle.color.textTertiary
                                text: qsTr("Нужны Docker, systemd и свободный TCP 80, доступный из интернета для продления сертификата. Публичный IPv4 попадёт в журналы сертификатов.")
                            }
                        }
                        TextFieldType {
                            id: port

                            Layout.fillWidth: true

                            visible: !delegateRoot.isTProxy

                            headerText: delegateRoot.hy2 ? qsTr("Порт UDP") : qsTr("Port")
                            textField.maximumLength: 5
                            textField.validator: IntValidator { bottom: 1; top: 65535 }
                        }

                        ButtonType {
                            visible: delegateRoot.hy2
                            Layout.fillWidth: true
                            variant: ButtonType.Text
                            size: ButtonType.Medium
                            text: qsTr("Условия Let's Encrypt")
                            onClicked: Qt.openUrlExternally("https://letsencrypt.org/repository/")
                        }
                        CheckBoxType {
                            id: acceptTerms
                            visible: delegateRoot.hy2
                            Layout.fillWidth: true
                            text: qsTr("Принимаю условия Let's Encrypt")
                        }
                        TextFieldType {
                            id: tproxyHostname

                            Layout.fillWidth: true

                            visible: delegateRoot.isTProxy

                            headerText: qsTr("Hostname")
                            textField.placeholderText: qsTr("proxy.example.com")
                            textField.onTextChanged: {
                                var cur = tproxyHostname.textField.text
                                var clean = TProxyConfigModel.sanitizeHostnameFieldText(cur)
                                if (clean !== cur) {
                                    textField.text = clean
                                    textField.cursorPosition = clean.length
                                    return
                                }
                                if (TProxyConfigModel.isHostnameTypingIncomplete(cur)) {
                                    tproxyHostname.errorText = ""
                                    return
                                }
                                if (!TProxyConfigModel.isValidHostname(clean)) {
                                    tproxyHostname.errorText = qsTr("Use lowercase letters, digits, dots and hyphens")
                                    return
                                }
                                tproxyHostname.errorText = ""
                            }
                        }

                        TextFieldType {
                            id: tproxyEmail

                            Layout.fillWidth: true

                            visible: delegateRoot.isTProxy

                            headerText: qsTr("ACME email")
                            textField.placeholderText: qsTr("you@example.com")
                            textField.onTextChanged: {
                                var cur = tproxyEmail.textField.text
                                var clean = TProxyConfigModel.sanitizeAcmeEmailFieldText(cur)
                                if (clean !== cur) {
                                    textField.text = clean
                                    textField.cursorPosition = clean.length
                                    return
                                }
                                if (TProxyConfigModel.isAcmeEmailTypingIncomplete(cur)) {
                                    tproxyEmail.errorText = ""
                                    return
                                }
                                if (!TProxyConfigModel.isValidAcmeEmail(clean)) {
                                    tproxyEmail.errorText = qsTr("Enter a valid email for the TLS certificate")
                                    return
                                }
                                tproxyEmail.errorText = ""
                            }
                        }

                        CaptionTextType {
                            Layout.fillWidth: true

                            visible: delegateRoot.isTProxy

                            text: qsTr("Needs a DNS A record and free, internet-reachable ports 443 (HTTPS) and 80 (ACME). If either port is busy or blocked, the proxy will not work. Classic Telegram MTProxy links will not work.")
                            color: AmneziaStyle.color.textAccent
                        }
                    }

                    SheetType {
                        id: showDetailsDrawer

                        parent: root

                        expandedHeight: windowHeight * 0.9

                        Loader {
                            anchors.fill: parent

                            active: showDetailsDrawer.visible

                            sourceComponent: Item {
                                Item {
                                    id: showDetailsNavigation

                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right

                                    height: 48

                                    IconButtonType {
                                        x: 4
                                        y: 0
                                        icon.source: "qrc:/images/controls/arrow-left.svg"
                                        Accessible.name: qsTr("Back")

                                        onClicked: showDetailsDrawer.close()
                                    }
                                }

                                FlickableType {
                                    id: showDetailsFlickable

                                    anchors.top: showDetailsNavigation.bottom
                                    anchors.bottom: showDetailsCloseBar.top

                                    contentHeight: showDetailsContent.implicitHeight + 28

                                    ColumnLayout {
                                        id: showDetailsContent

                                        anchors.top: parent.top
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.topMargin: 12
                                        anchors.leftMargin: 16
                                        anchors.rightMargin: 16

                                        spacing: 8

                                        SectionHeaderType {
                                            Layout.fillWidth: true

                                            headerText: delegateRoot.name
                                        }

                                        BodyTextType {
                                            Layout.fillWidth: true

                                            text: delegateRoot.detailedDescription
                                            textFormat: Text.MarkdownText
                                        }
                                    }
                                }

                                BottomBarType {
                                    id: showDetailsCloseBar

                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom

                                    color: AmneziaStyle.color.transparent

                                    ButtonType {
                                        Layout.fillWidth: true

                                        text: qsTr("Close")

                                        onClicked: showDetailsDrawer.close()
                                    }
                                }
                            }
                        }
                    }

                    Component.onCompleted: {
                        root.settingsItem = delegateRoot

                        if (hy2) {
                            port.textField.text = "8443"
                            transportProtoSelector.visible = false
                            transportProtoHeader.visible = false
                            return
                        }
                        var defaultContainerProto = ContainerProps.defaultProtocol(dockerContainer)

                        if (InstallController.defaultPort(defaultContainerProto) < 0) {
                            port.visible = false
                        } else {
                            port.textField.text = InstallController.getPortForInstall(defaultContainerProto)
                        }
                        transportProtoSelector.currentIndex = InstallController.defaultTransportProto(defaultContainerProto)

                        port.enabled = InstallController.defaultPortChangeable(defaultContainerProto)
                        var protocolSelectorVisible = InstallController.defaultTransportProtoChangeable(defaultContainerProto)
                        transportProtoSelector.visible = protocolSelectorVisible
                        transportProtoHeader.visible = protocolSelectorVisible
                    }
                }
            }
        }
    }

    BottomBarType {
        id: bottomBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        ButtonType {
            id: installButton

            Layout.fillWidth: true

            enabled: root.settingsItem !== null && root.settingsItem.ready

            text: root.settingsItem && root.settingsItem.hy2 ? qsTr("Установить Hysteria 2") : qsTr("Install")

            onClicked: {
                if (root.settingsItem) {
                    root.settingsItem.install()
                }
            }
        }
    }
}
