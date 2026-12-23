// Comparison with a recording of the Windows XP calculator (calc.exe 5.1.2600), see tools/xpdrive.c.
// xp.txt: "mode;keys", then the display after each key, separated by "|" (empty: not checked).
// "a -> b": XP shows a, Calc32 deliberately shows b; the reasons are in docs/xp-comparison.md.
#include "keys.h"

class TestXp : public QObject
{
    Q_OBJECT
private slots:
    void replay()
    {
        QFile f(QStringLiteral(TEST_DATA "/xp.txt"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        calc_fixes = 1;
        core_reset(); core_set_locale(".", ","); core_set_error_text("Error");
        int sessions = 0, compared = 0, same = 0, bad = 0;
        while (!f.atEnd()) {
            const QString in = QString::fromUtf8(f.readLine()).trimmed();
            const QStringList want = QString::fromUtf8(f.readLine()).remove(QLatin1Char('\n')).split(QLatin1Char('|'));
            const QStringList keys = in.mid(2).split(QLatin1Char(' '));
            QCOMPARE(want.size(), keys.size());
            core_reset();
            core_set_layout(in[0] == QLatin1Char('1') ? LAYOUT_SCIENTIFIC : LAYOUT_STANDARD);
            for (int i = 0; i < keys.size(); i++) {
                core_press(keyId(keys[i]));
                if (want[i].isEmpty()) continue;
                const QString got = QString::fromUtf8(core_display());
                compared++;
                if (got == want[i]) { same++; continue; }
                if (want[i].endsWith(QStringLiteral(" -> ") + got)) continue;
                if (++bad <= 20) qWarning() << in << "step" << i + 1 << "expected" << want[i] << "got" << got;
                break;
            }
            sessions++;
        }
        qInfo("sessions: %d, results compared: %d, same as XP: %d", sessions, compared, same);
        QVERIFY(sessions > 3000);
        QCOMPARE(bad, 0);
    }
};
QTEST_APPLESS_MAIN(TestXp)
#include "test_xp.moc"
