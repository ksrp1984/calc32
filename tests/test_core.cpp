// Calculations checked against known answers.
#include "keys.h"
#include <clocale>

class TestCore : public QObject
{
    Q_OBJECT
    static QString run(int layout, const QString &keys)
    {
        core_reset();
        core_set_layout(layout);
        core_stat_open(1);
        for (const QString &k : splitKeys(keys)) core_press(keyId(k));
        return QString::fromUtf8(core_display());
    }
private slots:
    void initTestCase() { calc_fixes = 1; core_reset(); core_set_locale(".", ","); core_set_error_text("Error"); }

    void known_data()
    {
        QTest::addColumn<int>("layout"); QTest::addColumn<QString>("keys"); QTest::addColumn<QString>("expected");
        const int S = LAYOUT_STANDARD, I = LAYOUT_SCIENTIFIC;
        auto t = [](int l, const char *k, const char *e) { QTest::newRow(k) << l << QString::fromUtf8(k) << QString::fromUtf8(e); };
        // standard mode
        t(S, "2 + 2 =", "4.");               t(S, "0.1 + 0.2 =", "0.3");
        t(S, "14 + 14 + 6.3 + 6.3 =", "40.6"); t(S, "1 / 3 * 3 =", "1.");
        t(S, "7 - 10 =", "-3.");             t(S, "2 + 2 * 2 =", "6.");
        t(S, "5 + = =", "15.");              t(S, "2 * 3 = = =", "54.");
        t(S, "5 + * 3 =", "15.");            t(S, "1 / 0 =", "Error");
        t(S, "1 / 0 = 5", "Error");          t(S, "1 / 0 = c 5", "5.");
        t(S, "200 + 10 % =", "220.");        t(S, "50 * 10 % =", "5.");
        t(S, "9 sqrt", "3.");                t(S, "9 neg sqrt", "Error");
        t(S, "4 1/x", "0.25");               t(S, "0 1/x", "Error");
        t(S, "12.5 back back", "12.");       t(S, "5 back", "0.");
        t(S, "5 neg", "-5.");                t(S, "5 neg neg", "5.");
        t(S, "1.2.3", "1.23");               t(S, "8 + 5 ce 2 =", "10.");
        t(S, "5 ms c 3 + mr =", "8.");       t(S, "5 ms mc mr", "0.");
        // precedence and parentheses
        t(I, "( 2 + 2 ) * 2 =", "8.");       t(I, "2 * ( 3 + ( 4 - 1 ) ) =", "12.");
        t(I, "2 + 3 x^y 2 =", "11.");        t(I, "17 mod 5 =", "2.");
        t(I, "( 1 + 2 ) + ( 3 + 4 ) + ( 5 * 6 ) =", "40.");  t(I, "10 + 0 / 7 =", "10.");
        t(I, "10 * ( 1 + 1 ) * ( 2 + 1 ) =", "60.");   t(I, "2 ms c 10 + mr * 3 =", "16.");
        t(I, "10 + pi - pi =", "10.");       t(I, "1 + 2 ) * 3 =", "7.");
        t(I, "2 * ( 3 + 4 =", "14.");        t(I, "1 - 2 * - 3 =", "-4.");
        t(I, "hex 6 or 3 xor 2 =", "5");     t(I, "1 + 2 lsh 3 =", "17.");
        // percent
        t(S, "75 + 63 %", "47.25");          t(S, "75 + 63 % =", "122.25");
        t(S, "200 - 10 % =", "180.");        t(S, "200 * 10 %", "20.");
        t(S, "200 * 10 % = =", "20.");       t(S, "50 / 10 % =", "500.");
        t(S, "5 %", "0.");                   t(S, "5 + 3 = 50 %", "4.");
        t(S, "2 + 200 * 10 % =", "22.");     t(S, "5 + 3 = 10 =", "13.");
        // small numbers: 32 significant digits
        t(S, "30 1/x", "0.033333333333333333333333333333333");
        t(S, "0.000123", "0.000123");        t(S, "0.000123 + 0 =", "0.000123");
        t(S, "1 / 3000 neg =", "-3.3333333333333333333333333333333e-4");
        t(I, "1 / 0 = (", "Error");
        // functions
        t(I, "30 sin", "0.5");               t(I, "60 cos", "0.5");
        t(I, "45 tan", "1.");                t(I, "90 tan", "Error");
        t(I, "180 sin", "0.");               t(I, "90 cos", "0.");
        t(I, "rad pi cos", "-1.");           t(I, "grad 100 sin", "1.");
        t(I, "1 inv sin", "90.");            t(I, "2 inv sin", "Error");
        t(I, "0 hyp cos", "1.");             t(I, "0 inv hyp sin", "0.");
        t(I, "1000 log", "3.");              t(I, "1 ln", "0.");
        t(I, "0 ln", "Error");               t(I, "1 inv ln", "2.7182818284590452353602874713527");
        t(I, "pi", "3.1415926535897932384626433832795");     t(I, "inv pi", "6.283185307179586476925286766559");
        t(I, "5 n!", "120.");                t(I, "171 n!", "1.2410180702176678234248405241031e+309");  t(I, "4000 n!", "Error");
        t(I, "27 inv x^3", "3.");            t(I, "2 inv x^2", "1.4142135623730950488016887242097");
        t(I, "8 inv x^y 3 =", "2.");         t(I, "12.75 int", "12.");
        t(I, "12.75 inv int", "0.75");       t(I, "1.5 dms", "1.3");
        t(I, "1.3 inv dms", "1.5");          t(I, "15 exp 3 =", "15000.");
        t(I, "15 exp 3 neg =", "0.015");
        // number bases
        t(I, "255 hex", "FF");               t(I, "255 oct", "377");
        t(I, "10 bin", "1010");              t(I, "hex F F dec", "255.");
        t(I, "hex 0 not", "FFFFFFFFFFFFFFFF"); t(I, "hex dword 0 not dword", "FFFFFFFF");
        t(I, "300 hex byte", "2C");          t(I, "hex F F and 0 F =", "F");
        t(I, "hex 5 xor 3 =", "6");          t(I, "hex 1 lsh 8 =", "100");
        t(I, "hex 100 inv lsh 4 =", "10");   t(I, "hex 5 / 0 =", "Error");
        // statistics
        t(I, "1 dat 2 dat 3 dat 6 dat ave", "3."); t(I, "1 dat 2 dat 3 dat sum", "6.");
        t(I, "2 dat 4 dat 4 dat 4 dat 5 dat 5 dat 7 dat 9 dat inv s", "2.");
        // precision: what double could not do
        t(S, "0.1 + 0.2 - 0.3 =", "0.");     t(S, "2 sqrt * = - 2 =", "0.");
        t(I, "2 inv x^2 x^2", "2.");         t(I, "2 inv x^2 x^2 - 2 =", "0.");
        t(S, "10000000000000000 + 1 =", "10000000000000001.");
        t(S, "1 / 3 =", "0.33333333333333333333333333333333");
        t(S, "1 / 3 + 1 / 3 =", "0.66666666666666666666666666666667");
        t(S, "12345678901234567890123456789012345", "12345678901234567890123456789012.");   // 32 digits
        t(I, "540 sin", "0.");               t(I, "450 cos", "0.");
        t(I, "270 tan", "Error");            t(I, "45 tan rad", "1.");
        t(I, "0.5 n!", "0.88622692545275801364908374167057");
        t(I, "1 exp 50 =", "1.e+50");        t(I, "1 exp 9999 * 10 = = = = = = = = = = = =", "Error");
        t(I, "27 neg inv x^3", "-3.");       t(I, "8 neg inv x^y 3 =", "-2.");
        t(I, "1.5 fe", "1.5e+0");            t(I, "2 x^y 100 =", "1267650600228229401496703205376.");
        t(I, "9 inv x^2 back", "3.");        t(I, "2 inv x^2 deg x^2", "2.");
        // integers: 64 bits, wrapping around
        t(I, "hex 7 F F F F F F F F F F F F F F F + 1 =", "8000000000000000");
        t(I, "hex 0 not dec", "18446744073709551615.");  t(I, "1 neg hex dec", "18446744073709551615.");
        t(I, "hex 0 not ms dec mr", "18446744073709551615.");  t(I, "1 neg hex dec hex", "FFFFFFFFFFFFFFFF");
        t(I, "hex 0 not dword dec", "4294967295.");  t(I, "hex 0 not + dec 1 =", "18446744073709551616.");
        t(I, "oct 0 not dec", "18446744073709551615.");  t(I, "bin 0 not dec", "18446744073709551615.");
               t(I, "hex F F neg", "FFFFFFFFFFFFFF01");
        t(I, "hex 1 0 inv x^2", "4");        t(I, "18446744073709551616 hex", "0");
        t(I, "hex 1 B x^y 2 =", "2D9");      t(I, "5.7 and 3 =", "1.");
        // ReactOS Calc bugs fixed in the port
        t(I, "360 sin", "0.");               t(I, "10 inv log", "10000000000.");
        t(I, "0 inv log", "1.");             t(S, "5 m+ 5 m+ mr", "10.");
        t(I, "5 ms hex mr", "5");            t(I, "hex F ms dec mr", "15.");
        t(S, "5 % 3 + 4 =", "7.");           t(S, "9 sqrt 5", "5.");
        t(S, "2 + 9 sqrt =", "5.");          t(S, "2 + 9 sqrt + 1 =", "6.");
        t(I, "hex 2 x^y 3 =", "8");      t(I, "100000 hyp sin", "Error");
    }
    void known()
    {
        QFETCH(int, layout); QFETCH(QString, keys); QFETCH(QString, expected);
        QString got = run(layout, keys);
        QCOMPARE(got, expected);
    }

    // comparison with libm functions on a grid of values
    void functionsMatchLibm()
    {
        struct F { const char *keys; double (*f)(double); double from, to; };
        const F list[] = {
            { "rad", ::sin, 0, 6 }, { "rad", ::cos, 0, 6 }, { "rad", ::atan, 0, 9 }, { "rad", ::sqrt, 0, 900 },
            { "rad", ::log, 0.1, 90 }, { "rad", ::log10, 0.1, 90 }, { "rad", ::sinh, 0, 9 }, { "rad", ::asinh, 0, 9 } };
        const char *press[] = { "sin", "cos", "inv tan", "inv x^2", "ln", "log", "hyp sin", "inv hyp sin" };
        for (int i = 0; i < 8; i++)
            for (int n = 0; n <= 50; n++) {
                const double x = list[i].from + (list[i].to - list[i].from) * n / 50;
                const QString sx = QString::number(x, 'f', 4);
                const double got = run(LAYOUT_SCIENTIFIC, QStringLiteral("rad %1 %2").arg(sx, QLatin1String(press[i]))).toDouble();
                const double want = list[i].f(sx.toDouble());
                QVERIFY2(qAbs(got - want) <= 1e-11 * qMax(1.0, qAbs(want)), qPrintable(sx + QLatin1String(press[i])));
            }
    }

    void grouping()
    {
        core_set_locale(",", "\xC2\xA0");               // Russian locale: no-break space
        core_reset(); core_set_grouping(1);
        for (const QString &k : splitKeys(QStringLiteral("1234567.891 neg"))) core_press(keyId(k));
        const QString g = QString::fromUtf8(core_display());
        char copy[1100]; core_copy_text(copy, sizeof(copy));
        core_set_locale(".", ","); core_set_grouping(0);
        QCOMPARE(g, QString::fromUtf8("-1\u00A0234\u00A0567,891"));
        QCOMPARE(QString::fromUtf8(copy), g);
    }

    // Qt enables the system locale, where printf/scanf may expect a decimal comma
    void systemLocaleDoesNotBreakParsing()
    {
        if (!setlocale(LC_ALL, "ru_RU.UTF-8") && !setlocale(LC_ALL, "de_DE.UTF-8")) QSKIP("no locale with a decimal comma");
        const QString r = run(LAYOUT_STANDARD, QStringLiteral("1.5 + 2.25 ="));
        setlocale(LC_ALL, "C");
        QCOMPARE(r, QStringLiteral("3.75"));
    }

    void paste()
    {
        core_reset(); core_paste("(2+3)*4,5="); QCOMPARE(QString::fromUtf8(core_display()), QStringLiteral("22.5"));
        core_reset(); core_paste("12 abc 34");  QVERIFY(QString::fromUtf8(core_display()).size() > 0);
    }

    // random key presses: nothing may crash or hang (most useful with -DSANITIZE=ON)
    void monkey()
    {
        quint32 seed = 12345;
        auto rnd = [&seed](int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % quint32(n)); };
        {
            core_reset();
            for (int i = 0; i < 100000; i++) {
                const int r = rnd(400);
                if (r == 0) core_set_layout(rnd(3));
                else if (r == 1) core_set_grouping(rnd(2));
                else if (r == 2) core_stat_open(rnd(2));
                else if (r == 3) core_convert(rnd(13), rnd(4), rnd(4));
                else if (r < 200) core_press(IDC_BUTTON_7 + rnd(14));
                else core_press(IDC_RADIO_HEX + rnd(IDC_BUTTON_XrY - IDC_RADIO_HEX + 1));
                QVERIFY(qstrlen(core_display()) > 0);
            }
        }
        calc_fixes = 1; core_reset();
    }
};
QTEST_APPLESS_MAIN(TestCore)
#include "test_core.moc"
