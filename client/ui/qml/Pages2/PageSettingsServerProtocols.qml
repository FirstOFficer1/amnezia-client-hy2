import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import SortFilterProxyModel 0.2

import PageEnum 1.0
import ContainerProps 1.0
import ContainersModelFilters 1.0
import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Config"
import "../Components"

PageType {
    id: root

    readonly property int installedProtocolsCount: proxyContainersModel.count

    SettingsContainersListView {
        id: settingsContainersListView

        anchors.fill: parent

        property bool canInstallHy2: false
        header: Column {
            width: settingsContainersListView.width
            height: settingsContainersListView.canInstallHy2 ? implicitHeight : 0
            visible: settingsContainersListView.canInstallHy2
            spacing: 8

            Button {
                id: toggleHy2
                width: parent.width
                text: qsTr("Hysteria 2 · без домена (тест)")
                checkable: true
            }
            Column {
                visible: toggleHy2.checked
                width: parent.width - 32
                x: 16
                spacing: 8
                Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    color: "white"
                    text: qsTr("Установка по SSH. Нужны публичный IPv4, Docker, systemd и свободный TCP 80, доступный извне для выпуска и продления сертификата. IP попадёт в публичные журналы сертификатов. Укажите открытый UDP-порт.")
                }
                TextField {
                    id: hy2Port
                    width: parent.width
                    text: "8443"
                    enabled: !InstallController.hy2Busy
                    inputMethodHints: Qt.ImhDigitsOnly
                    validator: IntValidator { bottom: 1; top: 65535 }
                }
                Button {
                    width: parent.width
                    text: qsTr("Условия Let's Encrypt")
                    onClicked: Qt.openUrlExternally("https://letsencrypt.org/repository/")
                }
                CheckBox {
                    id: agreeHy2
                    text: qsTr("Принимаю условия Let's Encrypt")
                    enabled: !InstallController.hy2Busy
                }
                Button {
                    width: parent.width
                    enabled: !InstallController.hy2Busy && agreeHy2.checked && hy2Port.acceptableInput
                    text: InstallController.hy2Busy ? qsTr("Установка…") : qsTr("Установить и добавить профиль")
                    onClicked: {
                        statusHy2.text = ""
                        agreeHy2.checked = false
                        InstallController.installHysteria2(ServersUiController.processedServerId, Number(hy2Port.text))
                    }
                }
                Label {
                    id: statusHy2
                    width: parent.width
                    wrapMode: Text.Wrap
                    color: "white"
                    visible: text.length > 0
                }
                Connections {
                    target: InstallController
                    function onHy2Result(serverId, message) {
                        if (serverId === ServersUiController.processedServerId)
                            statusHy2.text = message
                    }
                }
                Connections {
                    target: ServersUiController
                    function onProcessedServerIdChanged() {
                        agreeHy2.checked = false
                        statusHy2.text = ""
                        toggleHy2.checked = false
                    }
                }
            }
        }


        Connections {
            target: ServersUiController

            function onProcessedServerIdChanged() {
                settingsContainersListView.updateContainersModelFilters()
            }
        }

        function updateContainersModelFilters() {
            canInstallHy2 = ServersUiController.isProcessedServerHasWriteAccess()
            if (canInstallHy2) {
                proxyContainersModel.filters = ContainersModelFilters.getWriteAccessProtocolsListFilters()
            } else {
                proxyContainersModel.filters = ContainersModelFilters.getReadAccessProtocolsListFilters()
            }
        }

        model: SortFilterProxyModel {
            id: proxyContainersModel
            sourceModel: ContainersModel
            sorters: [
                RoleSorter { roleName: "isInstalled"; sortOrder: Qt.DescendingOrder },
                RoleSorter { roleName: "installPageOrder"; sortOrder: Qt.AscendingOrder }
            ]
        }

        Component.onCompleted: updateContainersModelFilters()
    }
}
