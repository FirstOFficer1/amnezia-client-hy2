#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QSignalSpy>
#include <QTest>

#include "utils/testCoreController.h"
#include "core/controllers/selfhosted/installController.h"
#include "core/models/serverDescription.h"
#include "core/utils/constants/configKeys.h"
#include "ui/models/serversModel.h"
#include "utils/testUtils.h"
#include "vpnConnection.h"
#include "secureQSettings.h"

using namespace amnezia;
using namespace amnezia::test;

class TestMultipleImports : public QObject
{
    Q_OBJECT

private:
    TestCoreController* m_coreController;
    SecureQSettings* m_settings;

    void serverImportTest(QSignalSpy &importFinishedSpy, QSignalSpy &defaultServerChangedSpy, const QString &key, const int &expected, const QString &expectedDescription) {
        auto importResult = m_coreController->m_importCoreController->extractConfigFromData(key);
        QVERIFY2(importResult.errorCode == ErrorCode::NoError, qPrintable(QString("Import should succeed, expected times: %1").arg(expected)));

        m_coreController->m_importCoreController->importConfig(importResult.config);

        QVERIFY2(importFinishedSpy.count() == expected, qPrintable(QString("importFinished signal should be emitted times: %1").arg(expected)));
        QVERIFY2(defaultServerChangedSpy.count() == expected-1, qPrintable(QString("defaultServerChanged signal should be emitted times: %1").arg(expected-1)));
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == expected, qPrintable(QString("After import servers count should be: %1").arg(expected)));
        if (m_coreController->m_serversModel) {
            QVERIFY2(m_coreController->m_serversModel->rowCount() == expected, qPrintable(QString("After import model row count should be: %1").arg(expected)));
        }
        QVERIFY2(m_coreController->m_serversRepository->defaultServerIndex() == expected-1, qPrintable(QString("Default server index should be: %1").arg(expected-1)));

        const auto description = serverDescriptionAt(m_coreController->m_serversRepository, expected-1);
        QVERIFY2(description.has_value(), "Server config should exist");
        if (*description != expectedDescription) qWarning() << "Server description should match";

        if (m_coreController->m_serversModel) {
            QString modelDesc = m_coreController->m_serversModel->data(m_coreController->m_serversModel->index(expected-1, 0), ServersModel::NameRole).toString();
            if (modelDesc != expectedDescription) qWarning() << "Server description in model should match";
        }
    }

private slots:
    void initTestCase() {
        QString testOrg = "AmneziaVPN-Test-" + QUuid::createUuid().toString();
        m_settings = new SecureQSettings(testOrg, "amnezia-client", nullptr, false);
        
        auto vpnConnection = QSharedPointer<VpnConnection>::create(nullptr, nullptr);
        
        m_coreController = new TestCoreController(vpnConnection, m_settings, nullptr, this);
    }

    void cleanupTestCase() {
        m_settings->clearSettings();
        delete m_coreController;
        delete m_settings;
    }

    void init() {
        m_settings->clearSettings();
        m_coreController->m_serversRepository->invalidateCache();
        if (m_coreController->m_serversModel) {
            m_coreController->m_serversModel->updateModel(QVector<ServerDescription>(), QString{});
        }
    }


    void testHysteria2Discovery() {
        const QString host = QStringLiteral("192.0.2.1");
        const QString response = QStringLiteral("HY2_STAGE_ATTACH\r\nHY2_OK_") + QString(64, QLatin1Char('a'))
                + QStringLiteral("_8443\r\n");
        const auto link = InstallController::hy2LinkFromResponse(host, 8443, response);
        QVERIFY(!link.isEmpty());
        QVERIFY(InstallController::hy2LinkFromResponse(host, 0, response) == link);
        QVERIFY(InstallController::hy2LinkFromResponse(host, 443, response).isEmpty());
        QVERIFY(InstallController::hy2LinkFromResponse(host, 0, QStringLiteral("HY2_STAGE_ATTACH")).isEmpty());
        QVERIFY(InstallController::hy2LinkFromResponse(host, 0, response.left(40)).isEmpty());
        const auto result = m_coreController->m_importCoreController->extractConfigFromData(link);
        QCOMPARE(result.errorCode, ErrorCode::NoError);
        const auto entries = result.config.value(configKey::containers).toArray();
        QCOMPARE(entries.size(), 1);
        const auto tunnel = ContainerConfig::fromJson(entries.first().toObject());
        QVERIFY(tunnel.container == DockerContainer::Hy2);
        QVERIFY(tunnel.protocolConfig.hasClientConfig());
        QVERIFY(ContainerConfig::fromJson(tunnel.toJson()).protocolConfig.hasClientConfig());
    }

    void testHysteria2Import_data() {
        QTest::addColumn<QString>("link");
        QTest::addColumn<QString>("host");
        QTest::addColumn<int>("port");
        QTest::addColumn<QString>("auth");
        QTest::addColumn<QString>("sni");
        QTest::addColumn<QString>("obfsPassword");
        QTest::newRow("default port and encoded auth")
            << QStringLiteral("hysteria2://secret%40token@vpn.example/#Test")
            << QStringLiteral("vpn.example") << 443 << QStringLiteral("secret@token")
            << QStringLiteral("vpn.example") << QString();
        QTest::newRow("userpass and SNI")
            << QStringLiteral("hy2://user:pass%3Aword@vpn.example:8443/?sni=cert.example&insecure=0")
            << QStringLiteral("vpn.example") << 8443 << QStringLiteral("user:pass:word")
            << QStringLiteral("cert.example") << QString();
        QTest::newRow("salamander")
            << QStringLiteral("hy2://token@vpn.example:8443/?obfs=salamander&obfs-password=my%20secret")
            << QStringLiteral("vpn.example") << 8443 << QStringLiteral("token")
            << QStringLiteral("vpn.example") << QStringLiteral("my secret");
        QTest::newRow("IPv6")
            << QStringLiteral("hy2://token@[2001:db8::1]:443/?sni=cert.example")
            << QStringLiteral("2001:db8::1") << 443 << QStringLiteral("token")
            << QStringLiteral("cert.example") << QString();
    }

    void testHysteria2Import() {
        QFETCH(QString, link);
        QFETCH(QString, host);
        QFETCH(int, port);
        QFETCH(QString, auth);
        QFETCH(QString, sni);
        QFETCH(QString, obfsPassword);
        const auto result = m_coreController->m_importCoreController->extractConfigFromData(link);
        QCOMPARE(result.errorCode, ErrorCode::NoError);
        QCOMPARE(result.config.value(configKey::hostName).toString(), host);
        QCOMPARE(result.config.value(configKey::defaultContainer).toString(), QStringLiteral("amnezia-hy2"));
        QVERIFY(result.config.value(configKey::description).toString().startsWith(QStringLiteral("Hysteria 2")));
        const QJsonObject container = result.config.value(configKey::containers).toArray().first().toObject();
        QCOMPARE(container.value(configKey::container).toString(), QStringLiteral("amnezia-hy2"));
        const QJsonObject profile = container.value(configKey::xray).toObject();
        QVERIFY(profile.value(configKey::isThirdPartyConfig).toBool());
        const QJsonObject native = QJsonDocument::fromJson(
            profile.value(configKey::lastConfig).toString().toUtf8()).object();
        const QJsonObject inbound = native.value("inbounds").toArray().first().toObject();
        QCOMPARE(inbound.value("protocol").toString(), QStringLiteral("socks"));
        QCOMPARE(inbound.value("listen").toString(), QStringLiteral("127.0.0.1"));
        QVERIFY(inbound.value("settings").toObject().value("udp").toBool());
        const QJsonObject outbound = native.value("outbounds").toArray().first().toObject();
        QCOMPARE(outbound.value("protocol").toString(), QStringLiteral("hysteria"));
        const QJsonObject settings = outbound.value("settings").toObject();
        QCOMPARE(settings.value("version").toInt(), 2);
        QCOMPARE(settings.value("address").toString(), host);
        QCOMPARE(settings.value("port").toInt(), port);
        const QJsonObject stream = outbound.value("streamSettings").toObject();
        QCOMPARE(stream.value("network").toString(), QStringLiteral("hysteria"));
        QCOMPARE(stream.value("security").toString(), QStringLiteral("tls"));
        QCOMPARE(stream.value("tlsSettings").toObject().value("serverName").toString(), sni);
        QVERIFY(!stream.value("tlsSettings").toObject().contains("allowInsecure"));
        QCOMPARE(stream.value("hysteriaSettings").toObject().value("auth").toString(), auth);
        if (!obfsPassword.isEmpty()) {
            const QJsonObject mask = stream.value("finalmask").toObject().value("udp").toArray().first().toObject();
            QCOMPARE(mask.value("type").toString(), QStringLiteral("salamander"));
            QCOMPARE(mask.value("settings").toObject().value("password").toString(), obfsPassword);
        } else {
            QVERIFY(!stream.contains("finalmask"));
        }
    }

    void testHysteria2RejectsUnsupportedOptions_data() {
        QTest::addColumn<QString>("link");
        QTest::newRow("insecure TLS") << QStringLiteral("hy2://token@vpn.example/?insecure=1");
        QTest::newRow("certificate pin") << QStringLiteral("hy2://token@vpn.example/?pinSHA256=abc");
        QTest::newRow("port hopping") << QStringLiteral("hy2://token@vpn.example:1000-2000/");
        QTest::newRow("missing host") << QStringLiteral("hy2://token@/");
        QTest::newRow("zero port") << QStringLiteral("hy2://token@vpn.example:0/");
        QTest::newRow("unsupported obfuscation") << QStringLiteral("hy2://token@vpn.example/?obfs=gecko&obfs-password=abc");
        QTest::newRow("duplicate SNI") << QStringLiteral("hy2://token@vpn.example/?sni=a.example&sni=b.example");
        QTest::newRow("missing obfs password") << QStringLiteral("hy2://token@vpn.example/?obfs=salamander");
    }

    void testHysteria2RejectsUnsupportedOptions() {
        QFETCH(QString, link);
        const auto result = m_coreController->m_importCoreController->extractConfigFromData(link);
        QCOMPARE(result.errorCode, ErrorCode::ImportInvalidConfigError);
        QVERIFY(result.config.isEmpty());
    }

    void testMultipleImports() {
        QString awgKey = getEnvValue("THIRD_PARTY_AWG_VPN_KEY");
        QString xrayKey = getEnvValue("THIRD_PARTY_XRAY_VPN_KEY");
        QString wgKey = getEnvValue("THIRD_PARTY_WIRE_GUARD_VPN_KEY");
        QString ovpnKey = getEnvValue("THIRD_PARTY_OPEN_VPN_KEY");
        QString cloakKey = getEnvValue("THIRD_PARTY_CLOAK_VPN_KEY");
        QString ssKey = getEnvValue("THIRD_PARTY_SS_VPN_KEY");
        QString premKey = getEnvValue("THIRD_PARTY_PREMIUM_VPN_KEY");

        logEnvValueState("THIRD_PARTY_AWG_VPN_KEY");
        logEnvValueState("THIRD_PARTY_XRAY_VPN_KEY");
        logEnvValueState("THIRD_PARTY_WIRE_GUARD_VPN_KEY");
        logEnvValueState("THIRD_PARTY_OPEN_VPN_KEY");
        logEnvValueState("THIRD_PARTY_CLOAK_VPN_KEY");
        logEnvValueState("THIRD_PARTY_SS_VPN_KEY");
        logEnvValueState("THIRD_PARTY_PREMIUM_VPN_KEY");

        if (!isEnvValueConfigured(awgKey) || !isEnvValueConfigured(xrayKey) || !isEnvValueConfigured(wgKey)
            || !isEnvValueConfigured(ovpnKey) || !isEnvValueConfigured(cloakKey) || !isEnvValueConfigured(ssKey)
            || !isEnvValueConfigured(premKey)) {
            QSKIP("Set THIRD_PARTY_AWG_VPN_KEY, THIRD_PARTY_XRAY_VPN_KEY, THIRD_PARTY_WIRE_GUARD_VPN_KEY, "
                  "THIRD_PARTY_OPEN_VPN_KEY, THIRD_PARTY_CLOAK_VPN_KEY, THIRD_PARTY_SS_VPN_KEY, "
                  "THIRD_PARTY_PREMIUM_VPN_KEY");
        }

        QSignalSpy importFinishedSpy(m_coreController->m_importCoreController, &ImportController::importFinished);
        QSignalSpy defaultServerChangedSpy(m_coreController->m_serversRepository, &SecureServersRepository::defaultServerChanged);
        
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == 0, "Initial servers count should be 0");
        if (m_coreController->m_serversModel) {
            QVERIFY2(m_coreController->m_serversModel->rowCount() == 0, "Initial model row count should be 0");
        }

        serverImportTest(importFinishedSpy, defaultServerChangedSpy, awgKey,   1, "AWG Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, xrayKey,  2, "Xray Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, wgKey,    3, "WireGuard Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, ovpnKey,  4, "OpenVPN Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, cloakKey, 5, "Cloak Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, ssKey,    6, "ShadowSocks Server");
        serverImportTest(importFinishedSpy, defaultServerChangedSpy, premKey,  7, "Amnezia Premium");
    }

    void testMultipleImportsRemoval() {
        QString awgKey = getEnvValue("THIRD_PARTY_AWG_VPN_KEY");
        QString xrayKey = getEnvValue("THIRD_PARTY_XRAY_VPN_KEY");

        if (!isEnvValueConfigured(awgKey) || !isEnvValueConfigured(xrayKey)) {
            QSKIP("Set THIRD_PARTY_AWG_VPN_KEY and THIRD_PARTY_XRAY_VPN_KEY");
        }

        QSignalSpy importFinishedSpy(m_coreController->m_importCoreController, &ImportController::importFinished);
        QSignalSpy defaultServerChangedSpy(m_coreController->m_serversRepository, &SecureServersRepository::defaultServerChanged);
        QSignalSpy serverRemovedSpy(m_coreController->m_serversRepository, &SecureServersRepository::serverRemoved);
        
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == 0, "Initial servers count should be 0");

        auto importResult1 = m_coreController->m_importCoreController->extractConfigFromData(awgKey);
        QVERIFY2(importResult1.errorCode == ErrorCode::NoError, "First import should succeed");
        m_coreController->m_importCoreController->importConfig(importResult1.config);
        
        auto importResult2 = m_coreController->m_importCoreController->extractConfigFromData(xrayKey);
        QVERIFY2(importResult2.errorCode == ErrorCode::NoError, "Second import should succeed");
        m_coreController->m_importCoreController->importConfig(importResult2.config);
        
        QVERIFY2(importFinishedSpy.count() == 2, "importFinished signal should be emitted twice");
        QVERIFY2(defaultServerChangedSpy.count() == 1, "defaultServerChanged signal should be emitted once (0->1, first import doesn't emit)");
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == 2, "After two imports servers count should be 2");
        QVERIFY2(m_coreController->m_serversRepository->defaultServerIndex() == 1, "Second server should be default");
        
        const auto description0 = serverDescriptionAt(m_coreController->m_serversRepository, 0);
        const auto description1 = serverDescriptionAt(m_coreController->m_serversRepository, 1);
        QVERIFY2(description0.has_value() && description1.has_value(), "Server configs should exist");
        if (*description0 != "AWG Server") qWarning() << "First server description should match";
        if (*description1 != "Xray Server") qWarning() << "Second server description should match";

        defaultServerChangedSpy.clear();
        serverRemovedSpy.clear();

        m_coreController->m_serversController->removeServer(m_coreController->m_serversController->getServerId(0));
        
        QVERIFY2(serverRemovedSpy.count() == 1, "serverRemoved signal should be emitted");
        QVERIFY2(serverRemovedSpy.at(0).at(1).toInt() == 0, "serverRemoved should emit removed index 0");
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == 1, "After removing first server, servers count should be 1");
        QVERIFY2(m_coreController->m_serversRepository->defaultServerIndex() == 0, "After removing first server, default index should be 0");
        
        const auto remainingDescription = serverDescriptionAt(m_coreController->m_serversRepository, 0);
        QVERIFY2(remainingDescription.has_value(), "Server config should exist");
        if (*remainingDescription == "Xray Server") qWarning() << "Remaining server should be Xray Server";
        
        if (m_coreController->m_serversModel) {
            QVERIFY2(m_coreController->m_serversModel->rowCount() == 1, "After removing first server, model row count should be 1");
            QString modelDesc = m_coreController->m_serversModel->data(m_coreController->m_serversModel->index(0, 0), ServersModel::NameRole).toString();
            if (modelDesc != "Xray Server") qWarning() << "Remaining server description in model should match";
        }

        defaultServerChangedSpy.clear();
        serverRemovedSpy.clear();

        m_coreController->m_serversController->removeServer(m_coreController->m_serversController->getServerId(0));
        
        QVERIFY2(serverRemovedSpy.count() == 1, "serverRemoved signal should be emitted");
        QVERIFY2(serverRemovedSpy.at(0).at(1).toInt() == 0, "serverRemoved should emit removed index 0");
        QVERIFY2(m_coreController->m_serversRepository->serversCount() == 0, "After removing last server, servers count should be 0");
        QVERIFY2(m_coreController->m_serversRepository->defaultServerIndex() == 0, "After removing last server, default index should be 0");
        
        if (m_coreController->m_serversModel) {
            QVERIFY2(m_coreController->m_serversModel->rowCount() == 0, "After removing last server, model row count should be 0");
        }
    }

    void testListImports() {
        const QString dnsListPath = QFINDTESTDATA("data/dns_list.json");
        const QString ipListPath = QFINDTESTDATA("data/ip_list.json");

        QVERIFY2(!dnsListPath.isEmpty(), "data/dns_list.json not found");
        QVERIFY2(!ipListPath.isEmpty(), "data/ip_list.json not found");

        QSignalSpy dnsErrorOccurredSpy(m_coreController->m_allowedDnsUiController, &AllowedDnsUiController::errorOccurred);
        QSignalSpy dnsFinishedSpy(m_coreController->m_allowedDnsUiController, &AllowedDnsUiController::finished);

        QSignalSpy ipErrorOccurredSpy(m_coreController->m_ipSplitTunnelingUiController, &IpSplitTunnelingUiController::errorOccurred);
        QSignalSpy ipFinishedSpy(m_coreController->m_ipSplitTunnelingUiController, &IpSplitTunnelingUiController::finished);

        m_coreController->m_allowedDnsUiController->importDns(dnsListPath, true);
        if (dnsErrorOccurredSpy.count() > 0) {
            qWarning() << "(dns) errorOccurred:" << dnsErrorOccurredSpy.at(0).at(0).toString();
        }
        QVERIFY2(dnsErrorOccurredSpy.count() == 0, "(dns) errorOccurred signal should NOT be emitted");
        QVERIFY2(dnsFinishedSpy.count() == 1, "(dns) finished signal should be emitted");

        m_coreController->m_ipSplitTunnelingUiController->importSites(ipListPath, true);
        if (ipErrorOccurredSpy.count() > 0) {
            qWarning() << "(ip) errorOccurred:" << ipErrorOccurredSpy.at(0).at(0).toString();
        }
        QVERIFY2(ipErrorOccurredSpy.count() == 0, "(ip) errorOccurred signal should NOT be emitted");
        QVERIFY2(ipFinishedSpy.count() == 1, "(ip) finished signal should be emitted");
    }
};

QTEST_MAIN(TestMultipleImports)
#include "testMultipleImports.moc"
