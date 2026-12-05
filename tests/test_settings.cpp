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
        s.skipGroups       = false;
        s.syncFromHass     = false;
        s.blackTurnsOff    = false;
        s.excludedEntities = {QStringLiteral("light.b"), QStringLiteral("light.a")};

        const Settings back = Settings::fromJson(s.toJson());
        QCOMPARE(back.serverUrl, s.serverUrl);
        QCOMPARE(back.accessToken, s.accessToken);
        QCOMPARE(back.minIntervalMs, 750);
        QCOMPARE(back.skipGroups, false);
        QCOMPARE(back.syncFromHass, false);
        QCOMPARE(back.blackTurnsOff, false);
        QCOMPARE(back.excludedEntities, s.excludedEntities);
        QCOMPARE(s.toJson().value(QStringLiteral("excluded")).toArray(),
                 (QJsonArray{QStringLiteral("light.a"), QStringLiteral("light.b")}));   // stable order
    }

    void defaultsFromEmptyJson()
    {
        const Settings s = Settings::fromJson({});
        QCOMPARE(s.minIntervalMs, 500);
        QVERIFY(s.skipGroups);
        QVERIFY(!s.isComplete());   // no token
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
