// SPDX-License-Identifier: GPL-2.0-or-later
#include "CommandQueue.h"

#include <QTest>
#include <thread>
#include <vector>

using namespace hass;

namespace
{
LightCommand on(int brightness)
{
    return {QStringLiteral("turn_on"), {{QStringLiteral("brightness"), brightness}}};
}
const QString kA = QStringLiteral("light.a");
const QString kB = QStringLiteral("light.b");
}

class TestCommandQueue : public QObject
{
    Q_OBJECT

private slots:
    void firstCommandGoesOutImmediately()
    {
        CommandQueue q(500);
        q.submit(kA, on(10));
        const auto due = q.takeDue(0);
        QCOMPARE(due.size(), 1);
        QCOMPARE(due.first().command, on(10));
    }

    void latestWinsWithinInterval()
    {
        CommandQueue q(500);
        q.submit(kA, on(10));
        QCOMPARE(q.takeDue(1000).size(), 1);
        q.submit(kA, on(20));
        q.submit(kA, on(30));
        QVERIFY(q.takeDue(1200).isEmpty());           // still inside the interval
        const auto due = q.takeDue(1500);
        QCOMPARE(due.size(), 1);
        QCOMPARE(due.first().command, on(30));        // only the newest
    }

    void lightsAreIndependent()
    {
        CommandQueue q(500);
        q.submit(kA, on(1));
        QCOMPARE(q.takeDue(0).size(), 1);
        q.submit(kA, on(2));
        q.submit(kB, on(3));
        const auto due = q.takeDue(100);
        QCOMPARE(due.size(), 1);
        QCOMPARE(due.first().entityId, kB);
    }

    void dropsRepeatsOfLastSent()
    {
        CommandQueue q(500);
        q.submit(kA, on(10));
        QCOMPARE(q.takeDue(0).size(), 1);
        q.submit(kA, on(10));
        QVERIFY(!q.hasPending());
        QVERIFY(q.takeDue(10000).isEmpty());
    }

    void returningToShownColourCancelsPending()
    {
        CommandQueue q(500);
        q.submit(kA, on(10));
        QCOMPARE(q.takeDue(0).size(), 1);
        q.submit(kA, on(99));     // flicker away ...
        q.submit(kA, on(10));     // ... and back before it was sent
        QVERIFY(q.takeDue(10000).isEmpty());
    }

    void invalidateResendsSameCommand()
    {
        CommandQueue q(500);
        q.submit(kA, on(10));
        QCOMPARE(q.takeDue(0).size(), 1);
        q.invalidate(kA);         // HA changed the light behind our back
        q.submit(kA, on(10));
        QCOMPARE(q.takeDue(600).size(), 1);
    }

    void intervalIsClamped()
    {
        CommandQueue q(0);
        q.submit(kA, on(1));
        QCOMPARE(q.takeDue(0).size(), 1);
        q.submit(kA, on(2));
        QVERIFY(q.takeDue(10).isEmpty());             // floor is 50 ms
        QCOMPARE(q.takeDue(50).size(), 1);
    }

    void concurrentSubmitsAreSafe()
    {
        CommandQueue q(50);
        std::vector<std::thread> threads;
        for(int t = 0; t < 4; t++)
        {
            threads.emplace_back([&q, t] {
                for(int i = 0; i < 2000; i++)
                {
                    q.submit(QStringLiteral("light.%1").arg(t), on(i));
                }
            });
        }
        for(auto& th : threads)
        {
            th.join();
        }
        QCOMPARE(q.takeDue(0).size(), 4);
    }
};

QTEST_APPLESS_MAIN(TestCommandQueue)
#include "test_commandqueue.moc"
