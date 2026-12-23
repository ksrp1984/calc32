// "2 + 2 * 2 =" -> button presses. Shared by the tests.
#pragma once
#include <QtTest>
#include <QHash>
extern "C" {
#include "calc_core.h"
}
extern "C" int calc_fixes;

inline int keyId(const QString &k)
{
#define B(name, id) { QStringLiteral(name), id }
    static const QHash<QString, int> t = {
        B("0", IDC_BUTTON_0), B("1", IDC_BUTTON_1), B("2", IDC_BUTTON_2), B("3", IDC_BUTTON_3), B("4", IDC_BUTTON_4),
        B("5", IDC_BUTTON_5), B("6", IDC_BUTTON_6), B("7", IDC_BUTTON_7), B("8", IDC_BUTTON_8), B("9", IDC_BUTTON_9),
        B("A", IDC_BUTTON_A), B("B", IDC_BUTTON_B), B("C", IDC_BUTTON_C), B("D", IDC_BUTTON_D), B("E", IDC_BUTTON_E),
        B("F", IDC_BUTTON_F), B(".", IDC_BUTTON_DOT), B("+", IDC_BUTTON_ADD), B("-", IDC_BUTTON_SUB),
        B("*", IDC_BUTTON_MULT), B("/", IDC_BUTTON_DIV), B("=", IDC_BUTTON_EQU), B("%", IDC_BUTTON_PERCENT),
        B("neg", IDC_BUTTON_SIGN), B("back", IDC_BUTTON_BACK), B("ce", IDC_BUTTON_CE), B("c", IDC_BUTTON_CANC),
        B("mc", IDC_BUTTON_MC), B("mr", IDC_BUTTON_MR), B("ms", IDC_BUTTON_MS), B("m+", IDC_BUTTON_MP),
        B("sqrt", IDC_BUTTON_SQRT), B("1/x", IDC_BUTTON_RX), B("(", IDC_BUTTON_LEFTPAR), B(")", IDC_BUTTON_RIGHTPAR),
        B("mod", IDC_BUTTON_MOD), B("and", IDC_BUTTON_AND), B("or", IDC_BUTTON_OR), B("xor", IDC_BUTTON_XOR),
        B("lsh", IDC_BUTTON_LSH), B("not", IDC_BUTTON_NOT), B("int", IDC_BUTTON_INT), B("x^y", IDC_BUTTON_XeY),
        B("x^2", IDC_BUTTON_Xe2), B("x^3", IDC_BUTTON_Xe3), B("n!", IDC_BUTTON_NF), B("exp", IDC_BUTTON_EXP),
        B("fe", IDC_BUTTON_FE), B("dms", IDC_BUTTON_DMS), B("sin", IDC_BUTTON_SIN), B("cos", IDC_BUTTON_COS),
        B("tan", IDC_BUTTON_TAN), B("ln", IDC_BUTTON_LN), B("log", IDC_BUTTON_LOG), B("pi", IDC_BUTTON_PI),
        B("inv", IDC_CHECK_INV), B("hyp", IDC_CHECK_HYP), B("hex", IDC_RADIO_HEX), B("dec", IDC_RADIO_DEC),
        B("oct", IDC_RADIO_OCT), B("bin", IDC_RADIO_BIN), B("deg", IDC_RADIO_DEG), B("rad", IDC_RADIO_RAD),
        B("grad", IDC_RADIO_GRAD), B("qword", IDC_RADIO_QWORD), B("dword", IDC_RADIO_DWORD), B("word", IDC_RADIO_WORD),
        B("byte", IDC_RADIO_BYTE), B("dat", IDC_BUTTON_DAT), B("ave", IDC_BUTTON_AVE), B("sum", IDC_BUTTON_SUM), B("s", IDC_BUTTON_S),
    };
#undef B
    const int id = t.value(k, 0);
    if (!id) qFatal("unknown key %s", qPrintable(k));
    return id;
}

// Numbers may be written together: "360 sin"; hex letters must be separated by spaces: "F F"
inline QStringList splitKeys(const QString &s)
{
    QStringList out;
    for (const QString &t : s.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        if (t.size() > 1 && t.at(0).isDigit() && t != QLatin1String("1/x"))
            for (QChar c : t) out << QString(c);
        else out << t;
    }
    return out;
}
