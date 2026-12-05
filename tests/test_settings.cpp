// SPDX-License-Identifier: GPL-2.0-or-later
#include "Settings.h"

#include <QJsonArray>
#include <QTest>

using namespace hass;

class TestSettings : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip()
    {
        Settings s;
        s.serverUrl        = QStringLiteral("http://192.168.2.4:8123");
        s.accessToken      = QStringLiteral("abc");
        s.minIntervalMs    = 750;
        s.syncFromHass     = false;
        s.blackTurnsOff    = false;
        s.excludedEntities = {QStringLiteral("light.b"), QStringLiteral("light.a")};
        s.includedEntities = {QStringLiteral("light.group")};

        const Settings back = Settings::fromJson(s.toJson());
        QCOMPARE(back.serverUrl, s.serverUrl);
        QCOMPARE(back.accessToken, s.accessToken);
        QCOMPARE(back.minIntervalMs, 750);
        QCOMPARE(back.syncFromHass, false);
        QCOMPARE(back.blackTurnsOff, false);
        QCOMPARE(back.excludedEntities, s.excludedEntities);
        QCOMPARE(back.includedEntities, s.includedEntities);
        QCOMPARE(s.toJson().value(QStringLiteral("excluded")).toArray(),
                 (QJsonArray{QStringLiteral("light.a"), QStringLiteral("light.b")}));   // stable order
    }

    void defaultsFromEmptyJson()
    {
        const Settings s = Settings::fromJson({});
        QCOMPARE(s.minIntervalMs, 500);
        QVERIFY(s.excludedEntities.isEmpty() && s.includedEntities.isEmpty());
        QVERIFY(!s.isComplete());   // no token
    }

    void defaultVisibility()
    {
        LightInfo plain;
        plain.entityId = QStringLiteral("light.plain");
        LightInfo group = plain;
        group.entityId  = QStringLiteral("light.group");
        group.isGroup   = true;
        LightInfo loop  = plain;
        loop.entityId   = QStringLiteral("light.loop");
        loop.platform   = QStringLiteral("openrgb");

        const Settings s;
        QVERIFY(s.isShown(plain));
        QVERIFY(!s.isShown(group));
        QVERIFY(!s.isShown(loop));
    }

    void userOverridesEitherWay()
    {
        LightInfo plain;
        plain.entityId = QStringLiteral("light.plain");
        LightInfo group = plain;
        group.entityId  = QStringLiteral("light.group");
        group.isGroup   = true;

        Settings s;
        s.setShown(plain, false);
        s.setShown(group, true);
        QVERIFY(!s.isShown(plain));
        QVERIFY(s.isShown(group));
        QCOMPARE(s.excludedEntities, QSet<QString>{plain.entityId});
        QCOMPARE(s.includedEntities, QSet<QString>{group.entityId});

        // Back to the defaults leaves no stale entries behind.
        s.setShown(plain, true);
        s.setShown(group, false);
        QVERIFY(s.isShown(plain));
        QVERIFY(!s.isShown(group));
        QVERIFY(s.excludedEntities.isEmpty() && s.includedEntities.isEmpty());
    }

    void clampsInterval()
    {
        QCOMPARE(Settings::fromJson({{QStringLiteral("min_interval_ms"), 1}}).minIntervalMs, 50);
        QCOMPARE(Settings::fromJson({{QStringLiteral("min_interval_ms"), 999999}}).minIntervalMs, 10000);
    }

    void webSocketUrl_data()
    {
        QTest::addColumn<QString>("server");
        QTest::addColumn<QString>("expected");
        QTest::newRow("http")      << "http://192.168.2.4:8123"        << "ws://192.168.2.4:8123/api/websocket";
        QTest::newRow("slash")     << "http://ha.local:8123/"          << "ws://ha.local:8123/api/websocket";
        QTest::newRow("https")     << "https://ha.example.org"         << "wss://ha.example.org/api/websocket";
        QTest::newRow("subpath")   << "https://x.org/ha/"              << "wss://x.org/ha/api/websocket";
        QTest::newRow("ws given")  << "ws://ha:8123"                   << "ws://ha:8123/api/websocket";
        QTest::newRow("no scheme") << "192.168.2.4:8123"               << "";
        QTest::newRow("ftp")       << "ftp://ha"                       << "";
    }

    void webSocketUrl()
    {
        QFETCH(QString, server);
        QFETCH(QString, expected);
        Settings s;
        s.serverUrl = server;
        QCOMPARE(s.webSocketUrl().toString(), expected);
    }
};

QTEST_APPLESS_MAIN(TestSettings)
#include "test_settings.moc"
