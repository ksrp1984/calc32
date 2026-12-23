// All 32 digits against MPFR (512 bits), an independent library.
#include "keys.h"
#include <gmp.h>
#include <mpfr.h>

class TestPrecision : public QObject
{
    Q_OBJECT
    static constexpr mpfr_rnd_t R = MPFR_RNDN;
    static QString press(const QString &keys)
    {
        core_reset();
        core_set_layout(LAYOUT_SCIENTIFIC);
        for (const QString &k : splitKeys(keys)) core_press(keyId(k));
        return QString::fromUtf8(core_display());
    }
    // enter a number like -1.25e-300 with the buttons
    static QString typed(const QString &v)
    {
        QString m = v.section(QLatin1Char('e'), 0, 0), e = v.section(QLatin1Char('e'), 1);
        const bool neg = m.startsWith(QLatin1Char('-'));
        if (neg) m.remove(0, 1);
        QString s;
        for (QChar c : m) s += QString(c) + QLatin1Char(' ');
        if (neg) s += QLatin1String("neg ");
        if (!e.isEmpty()) {
            s += QLatin1String("exp ");
            const bool en = e.startsWith(QLatin1Char('-'));
            if (en) e.remove(0, 1);
            for (QChar c : e) s += QString(c) + QLatin1Char(' ');
            if (en) s += QLatin1String("neg ");
        }
        return s;
    }
private slots:
    void initTestCase() { calc_fixes = 1; core_reset(); core_set_locale(".", ","); mpfr_set_default_prec(512); }

    void digits_data()
    {
        QTest::addColumn<QString>("f"); QTest::addColumn<QString>("x"); QTest::addColumn<QString>("y");
        const QStringList wide = QStringLiteral("0.001 0.1 0.5 0.7 1 1.5 2 3 7.25 10 99.9 1234.5678 98765432.1 1e25 1.7e40 1e300 1e9999 1e-5 1e-25 3e-300 1e-9999").split(QLatin1Char(' '));
        const QStringList mid  = QStringLiteral("0.001 0.1 0.5 0.7 1 1.5 2 3 7.25 10 50.5 99.9 1e-20").split(QLatin1Char(' '));
        const QStringList unit = QStringLiteral("0.001 0.1 0.25 0.5 0.7 0.9 0.999 1e-20").split(QLatin1Char(' '));
        auto add = [](const char *f, const QStringList &l) { for (const QString &x : l) QTest::newRow(qPrintable(QLatin1String(f) + QLatin1Char(' ') + x)) << QString::fromLatin1(f) << x << QString(); };
        add("ln", wide); add("log", wide); add("inv x^2", wide); add("inv x^3", wide);
        add("sin", mid + QStringList{ QStringLiteral("1234.5"), QStringLiteral("1e10"), QStringLiteral("1e25") }); add("cos", mid); add("tan", mid);
        add("inv sin", unit); add("inv cos", unit); add("inv tan", wide);
        add("hyp sin", mid); add("hyp cos", mid); add("hyp tan", mid + QStringList{ QStringLiteral("150") });
        add("inv hyp sin", mid); add("inv hyp tan", unit); add("inv hyp cos", { QStringLiteral("1.001"), QStringLiteral("2"), QStringLiteral("50"), QStringLiteral("1e10") });
        add("inv ln", mid + QStringList{ QStringLiteral("1000"), QStringLiteral("20000"), QStringLiteral("-3.5"), QStringLiteral("-1000") });
        add("inv log", mid + QStringList{ QStringLiteral("-7.5"), QStringLiteral("5000.5") });
        add("n!", { QStringLiteral("5"), QStringLiteral("30"), QStringLiteral("100"), QStringLiteral("0.5"), QStringLiteral("3.7"), QStringLiteral("25.25") });
        for (const char *p : { "2 0.5", "2 100", "1.1 77.7", "1e300 0.3", "1e9000 0.5", "1e-9000 0.25", "9.9 -12.5", "0.5 200", "123456 1.5", "1.0001 123456" }) {
            const QStringList l = QString::fromLatin1(p).split(QLatin1Char(' '));
            QTest::newRow(p) << QStringLiteral("x^y") << l[0] << l[1];
        }
    }
    void digits()
    {
        QFETCH(QString, f); QFETCH(QString, x); QFETCH(QString, y);
        const QString got = press(QStringLiteral("rad ") + typed(x) + f + QLatin1Char(' ') + (y.isEmpty() ? QString() : typed(y) + QStringLiteral("=")));

        mpfr_t a, b, g, d;
        mpfr_inits(a, b, g, d, nullptr);
        mpfr_set_str(a, qPrintable(x), 10, R);
        if (!y.isEmpty()) mpfr_set_str(b, qPrintable(y), 10, R);
        const mpfr_rnd_t r = MPFR_RNDN;
        if (f == QLatin1String("ln")) mpfr_log(a, a, r);
        else if (f == QLatin1String("log")) mpfr_log10(a, a, r);
        else if (f == QLatin1String("inv x^2")) mpfr_sqrt(a, a, r);
        else if (f == QLatin1String("inv x^3")) mpfr_cbrt(a, a, r);
        else if (f == QLatin1String("sin")) mpfr_sin(a, a, r);
        else if (f == QLatin1String("cos")) mpfr_cos(a, a, r);
        else if (f == QLatin1String("tan")) mpfr_tan(a, a, r);
        else if (f == QLatin1String("inv sin")) mpfr_asin(a, a, r);
        else if (f == QLatin1String("inv cos")) mpfr_acos(a, a, r);
        else if (f == QLatin1String("inv tan")) mpfr_atan(a, a, r);
        else if (f == QLatin1String("hyp sin")) mpfr_sinh(a, a, r);
        else if (f == QLatin1String("hyp cos")) mpfr_cosh(a, a, r);
        else if (f == QLatin1String("hyp tan")) mpfr_tanh(a, a, r);
        else if (f == QLatin1String("inv hyp sin")) mpfr_asinh(a, a, r);
        else if (f == QLatin1String("inv hyp cos")) mpfr_acosh(a, a, r);
        else if (f == QLatin1String("inv hyp tan")) mpfr_atanh(a, a, r);
        else if (f == QLatin1String("inv ln")) mpfr_exp(a, a, r);
        else if (f == QLatin1String("inv log")) mpfr_exp10(a, a, r);
        else if (f == QLatin1String("n!")) { mpfr_add_ui(a, a, 1, r); mpfr_gamma(a, a, r); }
        else if (f == QLatin1String("x^y")) mpfr_pow(a, a, b, r);
        else QFAIL("no such function");

        QString s = got;
        if (s.endsWith(QLatin1Char('.'))) s.chop(1);
        const bool parsed = mpfr_set_str(g, qPrintable(s), 10, r) == 0;
        mpfr_sub(d, g, a, r);
        if (!mpfr_zero_p(a)) mpfr_div(d, d, a, r);
        const double err = std::fabs(mpfr_get_d(d, r));
        // plain notation of small numbers (0.000...) shows fewer significant digits
        const double shown = std::fabs(mpfr_get_d(a, r));
        double allow = 1e-30;
        if (!s.contains(QLatin1Char('e')) && shown < 1 && shown > 0) allow = qMax(allow, 1e-31 / shown);
        char want[80];
        mpfr_snprintf(want, sizeof(want), "%.32Rg", a);
        mpfr_clears(a, b, g, d, nullptr);
        QVERIFY2(parsed && err <= allow, qPrintable(QStringLiteral("got %1, MPFR %2, error %3").arg(got, QLatin1String(want)).arg(err)));
    }
};
QTEST_APPLESS_MAIN(TestPrecision)
#include "test_precision.moc"
