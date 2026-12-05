// SPDX-License-Identifier: GPL-2.0-or-later
// Enforces the project's size limit: no source file over 1000 lines.
#include <QDirIterator>
#include <QFile>
#include <QTest>

class TestSourceSize : public QObject
{
    Q_OBJECT

private slots:
    void noSourceFileExceedsLimit()
    {
        constexpr int kLimit = 1000;
        QStringList   over;
        int           checked = 0;

        for(const char* dir : {"/src", "/tests"})
        {
            QDirIterator it(QStringLiteral(HASS_SOURCE_DIR) + QLatin1String(dir),
                            {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files,
                            QDirIterator::Subdirectories);
            while(it.hasNext())
            {
                QFile file(it.next());
                QVERIFY(file.open(QIODevice::ReadOnly));
                const int lines = static_cast<int>(file.readAll().count('\n'));
                checked++;
                if(lines > kLimit)
                {
                    over << QStringLiteral("%1 - %2 lines").arg(file.fileName()).arg(lines);
                }
            }
        }
        QVERIFY2(checked > 10, "source files not found: wrong HASS_SOURCE_DIR?");
        QVERIFY2(over.isEmpty(), qPrintable(over.join(QLatin1Char('\n'))));
    }
};

QTEST_APPLESS_MAIN(TestSourceSize)
#include "test_sourcesize.moc"
