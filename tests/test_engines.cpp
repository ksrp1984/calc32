// The new engine (Ratpack) against the original ReactOS engine (double) on random key presses.
// They share the button logic, so the numbers must agree within double precision.
#include <QtTest>
#include <QProcess>
#include <cmath>
#include "../core/resource.h"

class TestEngines : public QObject
{
    Q_OBJECT
    quint32 seed = 1;
    int rnd(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % quint32(n)); }

    QList<QByteArray> play(const char *exe, const QByteArray &input)
    {
        QProcess p;
        p.start(QString::fromUtf8(exe), QStringList());
        p.write(input);
        p.closeWriteChannel();
        if (!p.waitForFinished(300000) || p.exitStatus() != QProcess::NormalExit || p.exitCode()) {
            qWarning() << exe << p.readAllStandardError().left(3000);
            return {};
        }
        return p.readAllStandardOutput().split('\n');
    }
private slots:
    void compare()
    {
        const QList<int> ops = { IDC_BUTTON_ADD, IDC_BUTTON_SUB, IDC_BUTTON_MULT, IDC_BUTTON_DIV };
        const QList<int> sci = { IDC_BUTTON_SIN, IDC_BUTTON_COS, IDC_BUTTON_TAN, IDC_BUTTON_LN, IDC_BUTTON_LOG, IDC_BUTTON_Xe2,
            IDC_BUTTON_Xe3, IDC_BUTTON_RX, IDC_BUTTON_INT, IDC_BUTTON_PI, IDC_CHECK_INV, IDC_CHECK_HYP, IDC_BUTTON_XeY, IDC_BUTTON_MOD,
            IDC_BUTTON_LEFTPAR, IDC_BUTTON_RIGHTPAR, IDC_RADIO_RAD, IDC_RADIO_DEG, IDC_RADIO_GRAD, IDC_BUTTON_AND, IDC_BUTTON_OR,
            IDC_BUTTON_XOR, IDC_BUTTON_LSH, IDC_BUTTON_NOT };
        const QList<int> hex = { IDC_BUTTON_AND, IDC_BUTTON_OR, IDC_BUTTON_XOR, IDC_BUTTON_LSH, IDC_BUTTON_NOT, IDC_BUTTON_MOD, IDC_CHECK_INV,
            IDC_BUTTON_Xe2, IDC_BUTTON_LEFTPAR, IDC_BUTTON_RIGHTPAR, IDC_RADIO_QWORD, IDC_RADIO_DWORD, IDC_RADIO_WORD, IDC_RADIO_BYTE,
            IDC_RADIO_HEX, IDC_RADIO_OCT, IDC_RADIO_BIN, IDC_BUTTON_A, IDC_BUTTON_F };
        const QList<int> misc = { IDC_BUTTON_EQU, IDC_BUTTON_EQU, IDC_BUTTON_EQU, IDC_BUTTON_SIGN, IDC_BUTTON_BACK, IDC_BUTTON_DOT,
            IDC_BUTTON_MS, IDC_BUTTON_MR, IDC_BUTTON_MP, IDC_BUTTON_CE, IDC_BUTTON_CANC };
        const QList<int> digits = { IDC_BUTTON_0, IDC_BUTTON_1, IDC_BUTTON_2, IDC_BUTTON_3, IDC_BUTTON_4, IDC_BUTTON_5, IDC_BUTTON_6,
            IDC_BUTTON_7, IDC_BUTTON_8, IDC_BUTTON_9 };

        QByteArray in;
        const int N = 6000;
        QList<int> kinds;
        for (int i = 0; i < N; i++) {
            const int kind = i % 3;                     // 0 standard, 1 functions, 2 integers in Hex
            kinds << kind;
            in += kind == 0 ? "1;" : "0;";
            if (kind == 2) in += QByteArray::number(IDC_RADIO_HEX) + ' ';
            for (int k = 0, n = 4 + rnd(16), run = 0; k < n; k++) {
                const int r = rnd(100);
                int id;
                if (r < 50 && run < 5) { id = digits[rnd(10)]; run++; }     // short numbers: exact in double
                else {
                    run = 0;
                    id = r < 72 ? ops[rnd(4)] : r < 88 ? misc[rnd(misc.size())]
                       : kind == 0 ? (rnd(2) ? IDC_BUTTON_PERCENT : IDC_BUTTON_SQRT)
                       : kind == 1 ? sci[rnd(sci.size())] : hex[rnd(hex.size())];
                }
                in += QByteArray::number(id) + ' ';
            }
            in += '\n';
        }
        const auto rat = play(RUNNER, in), ref = play(RUNNER_REACTOS, in), lines = in.split('\n');
        QVERIFY(rat.size() > N && ref.size() > N);

        int bad = 0, keys = 0, dropped = 0;
        for (int i = 0; i < N; i++) {
            const auto a = rat[i].split('\t'), b = ref[i].split('\t');
            double scale = 1;                           // largest number of the session: measures the loss in subtraction
            for (int k = 0; k + 1 < a.size(); k++) {
                const auto x = a[k].split('|'), y = b[k].split('|');
                bool okx, oky;
                const double vx = x[0].toDouble(&okx), vy = y[0].toDouble(&oky);
                bool same = x[0] == y[0];
                if (!same && kinds[i] != 2 && okx && oky) {
                    scale = qMax(scale, qMax(qAbs(vx), qAbs(vy)));
                    same = qAbs(vx - vy) <= 1e-9 * scale;
                }
                same = same && x[1] == y[1];
                if (same) { keys++; continue; }
                // from here the sessions may differ: double ran out of range or precision
                // (0 against 1e-17), or there is no power in Hex
                const auto cmd = lines[i].split(';')[1].split(' ');
                const int id = cmd[k].toInt();
                const bool limit = y[0] == "Error" && (kinds[i] == 2 || (okx && (qAbs(vx) > 1e15 || scale > 1e15)));
                const bool lost  = scale > 1e15 || (x[0] == "Error") != (y[0] == "Error");
                if (limit || (lost && kinds[i] == 1 && id != 0)) { dropped++; break; }
                if (++bad <= 12) qWarning() << lines[i] << "step" << k + 1 << "id" << id << "Ratpack" << a[k] << "double" << b[k] << "before" << (k ? a[k-1] : QByteArray());
                break;
            }
        }
        qInfo("sessions %d, matching key presses %d, stopped at the limits of double %d, mismatches %d", N, keys, dropped, bad);
        QCOMPARE(bad, 0);
        QVERIFY(dropped < N / 20);
    }
};
QTEST_APPLESS_MAIN(TestEngines)
#include "test_engines.moc"
