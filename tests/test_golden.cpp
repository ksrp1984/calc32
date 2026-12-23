// Comparison with a recording of the original ReactOS Calc (golden.txt) made under Wine.
#include "keys.h"

class TestGolden : public QObject
{
    Q_OBJECT
    // libm versions differ in the last digit; everything else must match exactly
    static bool same(const QStringList &a, const QStringList &b)
    {
        if (a == b) return true;
        if (a.size() != 3 || b.size() != 3 || a.mid(1) != b.mid(1)) return false;
        bool o1, o2;
        const double x = QString(a[0]).remove(QLatin1Char(',')).toDouble(&o1), y = QString(b[0]).remove(QLatin1Char(',')).toDouble(&o2);
        return o1 && o2 && qAbs(x - y) <= 2e-14 * qMax(qAbs(x), qAbs(y));
    }
private slots:
    void replay()
    {
        QFile f(QStringLiteral(TEST_DATA "/golden.txt"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        calc_fixes = 0;                                 // exact behaviour of the original
        core_reset(); core_set_locale(".", ","); core_set_error_text("Error");
        int seqs = 0, keys = 0, bad = 0;
        while (!f.atEnd()) {
            const QString in = QString::fromUtf8(f.readLine()).trimmed();
            const QStringList want = QString::fromUtf8(f.readLine()).remove(QLatin1Char('\n')).split(QLatin1Char('\t'));
            const QStringList cmd = in.section(QLatin1Char(';'), 1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            core_reset();
            core_set_layout(in.section(QLatin1Char(';'), 0, 0).toInt());
            for (int i = 0; i < cmd.size(); i++, keys++) {
                const QString &c = cmd[i];
                if (c[0] == QLatin1Char('G')) core_set_grouping(!core_grouping());
                else if (c[0] == QLatin1Char('S')) core_stat_open(1);
                else if (c[0] == QLatin1Char('K')) {
                    const QStringList k = c.mid(1).split(QLatin1Char(','));
                    core_convert(k[0].toInt(), k[1].toInt(), k[2].toInt());
                } else core_press(c.toInt());
                const QStringList got = { QString::fromUtf8(core_display()), QString::fromUtf8(core_paren()), QString::fromUtf8(core_memory()) };
                if (!same(got, want[i].split(QLatin1Char('|')))) {
                    qWarning() << "mismatch" << in << "step" << i + 1 << "ReactOS:" << want[i] << "port:" << got;
                    bad++;
                    break;
                }
            }
            seqs++;
        }
        calc_fixes = 1;
        qInfo("sequences compared: %d, key presses: %d", seqs, keys);
        QVERIFY(seqs > 1000);
        QCOMPARE(bad, 0);
    }
};
QTEST_APPLESS_MAIN(TestGolden)
#include "test_golden.moc"
