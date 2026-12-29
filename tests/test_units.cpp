// Every unit of the conversion mode against its definition, calculated here independently of conv_table.c, under the name that
// the user reads: "Centimeters/hour" was a hundredth of a metre per second.
// A unit that is not listed here fails the test, so a new one cannot come without its definition.
#include "catch_amalgamated.hpp"
#include "conv_table.h"
#include "keys.h"
#include "layout.h"
#include "units.h"
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

static std::string text(int ids, bool russian) { return calc32::unitName(ids, *calc32::findLanguage(russian ? "ru" : "en")); }

static const double PI = 3.14159265358979323846, YARD = 0.9144, FOOT = YARD / 3, INCH = FOOT / 12, POUND = 0.45359237,
    GRAVITY = 9.80665, US_GALLON = 231 * INCH * INCH * INCH * 1000, UK_GALLON = 4.54609, SHAKU = 10.0 / 33,
    TSUBO = 36 * SHAKU * SHAKU, SHO = 2401.0 / 1331, AU = 149597870700.0, BTU = 1055.05585262,
    BUSHEL = 2150.42 * INCH * INCH * INCH * 1000, WA = 2, FATHOM_HUNGARY = 1.8964838;

// The names in both languages, and how many base units there are in one unit; 0: they are not proportional, see below
struct Unit { const char *english, *russian; double size; };
struct Category { const char *english, *russian; std::vector<Unit> units; };
static const std::vector<Category> categories = {
    { "Angle", "Угол", {                        // degrees
        { "Degrees", "градус", 1 }, { "Minute of arc", "угловая минута", 1 / 60.0 }, { "Second of arc", "угловая секунда", 1 / 3600.0 },
        { "Gradians", "град", 360 / 400.0 }, { "Radians", "радиан", 180 / PI },
    } },
    { "Area", "Площадь", {                      // square metres
        { "Square meter", "квадратный метр", 1 }, { "Ares", "ар", 10 * 10 }, { "Hectares", "гектар", 100 * 100 },
        { "Square kilometers", "квадратный километр", 1e3 * 1e3 }, { "Square centimeters", "квадратный сантиметр", 1e-2 * 1e-2 },
        { "Square millimeters", "квадратный миллиметр", 1e-3 * 1e-3 }, { "Square inches", "квадратный дюйм", INCH * INCH },
        { "Square feet", "квадратный фут", FOOT * FOOT }, { "Square yard", "квадратный ярд", YARD * YARD },
        { "Square fathoms", "квадратный фатом", 4 * YARD * YARD }, { "Square miles", "квадратная миля", 1760 * YARD * 1760 * YARD },
        { "Acres", "акр", 4840 * YARD * YARD }, { "Acres (US)", "акр (США)", 4840 * (36 / 39.37) * (36 / 39.37) },
        { "Acres (Scots)", "акр (шотландский)", 5000 },     // as in ReactOS; the old acre was not the same everywhere
        { "Square fathoms (Hungary)", "квадратный фатом (венгерский)", FATHOM_HUNGARY * FATHOM_HUNGARY },
        { "Square shaku", "квадратный сяку", SHAKU * SHAKU }, { "Tsubo", "цубо", TSUBO }, { "Pyeong", "пхён", TSUBO }, { "Se", "сэ", 30 * TSUBO },
        { "Tan", "тан", 300 * TSUBO }, { "Danbo", "танбо", 300 * TSUBO }, { "Chou", "тё", 3000 * TSUBO }, { "Jeongbo", "чонбо", 3000 * TSUBO },
        { "Mu", "му", 10000 / 15.0 }, { "Square va", "квадратная ва", WA * WA }, { "Rai", "рай", 400 * WA * WA },
    } },
    { "Energy", "Энергия", {                    // joules
        { "Joules", "джоуль", 1 }, { "Kilojoules", "килоджоуль", 1000 }, { "Kilowatt hours", "киловатт-час", 1000.0 * 3600 },
        { "Ergs", "эрг", 1e-7 }, { "Electron-Volts", "электронвольт", 1.602176634e-19 }, { "Foot-Pounds", "футофунт", FOOT * POUND * GRAVITY },
        { "British Thermal Units", "британская тепловая единица", BTU }, { "15 °C calories", "калория пятнадцатиградусная", 4.1855 },
        { "International Table calories", "калория международная", 4.1868 },
        { "International Table kilocalories", "килокалория международная", 4186.8 }, { "Thermochemical calorie", "калория термохимическая", 4.184 },
        { "Nutrition calories", "калория пищевая", 4184 },
    } },
    { "Lengths", "Длина", {                     // metres
        { "Meters", "метр", 1 }, { "Kilometers", "километр", 1e3 }, { "Centimeters", "сантиметр", 1e-2 }, { "Millimeters", "миллиметр", 1e-3 },
        { "Microns", "микрометр", 1e-6 }, { "Ångströms", "ангстрем", 1e-10 }, { "Astronomical units", "астрономическая единица", AU },
        { "Parsecs", "парсек", AU * 648000 / PI }, { "Light years", "световой год", 299792458.0 * 86400 * 365.25 },
        { "Nautical miles", "морская миля", 1852 }, { "Inches", "дюйм", INCH }, { "Feet", "фут", FOOT }, { "Yards", "ярд", YARD },
        { "Miles", "миля", 1760 * YARD }, { "Fathoms", "фатом", 2 * YARD }, { "Rods", "род", 5.5 * YARD },
        { "Chains (UK)", "чейн (британский)", 22 * YARD }, { "Links (UK)", "линк (британский)", 0.22 * YARD },
        { "Furlongs", "фарлонг", 220 * YARD }, { "Hands", "ладонь", 4 * INCH }, { "Span", "спан", 9 * INCH }, { "Picas", "пика", INCH / 6 },
        { "Barleycorns", "барлейкорн", INCH / 3 }, { "Fathoms (Hungary)", "фатом (венгерский)", FATHOM_HUNGARY }, { "Chi", "чи", 1 / 3.0 },
        { "Cun", "цунь", 1 / 30.0 }, { "Zhang", "чжан", 10 / 3.0 }, { "Sun", "сун", SHAKU / 10 }, { "Shaku", "сяку", SHAKU },
        { "Ken", "кэн", 6 * SHAKU }, { "Chou", "тё", 360 * SHAKU }, { "Ri (Japan)", "ри (японская)", 36 * 360 * SHAKU },
        { "Ri (Korea)", "ри (корейская)", 1296 * SHAKU }, { "Va", "ва", WA }, { "Sawk", "соук", WA / 4 }, { "Keub", "кеуб", WA / 8 },
        { "Nieu", "ньё", WA / 96 }, { "Kabiet", "кабьет", WA / 384 }, { "Hunh", "ханх", WA / 768 }, { "Sen", "сен", 20 * WA },
        { "Yote", "йоут", 8000 * WA },
    } },
    { "Power", "Мощность", {                    // watts
        { "Watts", "ватт", 1 }, { "Kilowatts", "киловатт", 1e3 }, { "Megawatts", "мегаватт", 1e6 },
        { "British Thermal Units per minute", "британская тепловая единица в минуту", BTU / 60 },
        { "Foot-Pounds per minute", "футофунт в минуту", FOOT * POUND * GRAVITY / 60 },
        { "Horsepower", "лошадиная сила (британская)", 550 * FOOT * POUND * GRAVITY },
        { "Horsepower (metric)", "лошадиная сила (метрическая)", 75 * GRAVITY },
    } },
    { "Pressure", "Давление", {                 // pascals
        { "Pascals", "паскаль", 1 }, { "Hectopascals", "гектопаскаль", 100 }, { "Kilopascals", "килопаскаль", 1000 }, { "Bars", "бар", 1e5 },
        { "Atmospheres", "атмосфера (физическая)", 101325 }, { "Millimeters of mercury", "миллиметр ртутного столба", 13.5951 * GRAVITY },
        { "Pounds-force per square inch", "фунт на квадратный дюйм", POUND * GRAVITY / INCH / INCH },
    } },
    { "Time", "Время", {                        // seconds
        { "Seconds", "секунда", 1 }, { "Minutes", "минута", 60 }, { "Hours", "час", 3600 }, { "Days", "день", 86400 },
        { "Weeks", "неделя", 7 * 86400 }, { "Years", "год", 365.2425 * 86400 }, { "Milliseconds", "миллисекунда", 1e-3 },
        { "Microseconds", "микросекунда", 1e-6 }, { "Nanoseconds", "наносекунда", 1e-9 },
    } },
    { "Velocity", "Скорость", {                 // metres per second
        { "Meters/second", "метр в секунду", 1 }, { "Centimeters/second", "сантиметр в секунду", 0.01 },
        { "Kilometers/hour", "километр в час", 1 / 3.6 }, { "Feet/second", "фут в секунду", FOOT }, { "Feet/hour", "фут в час", FOOT / 3600 },
        { "Miles/hour", "миля в час", 1760 * YARD / 3600 }, { "Knots", "узел", 1852 / 3600.0 },
        { "Mach", "мах", 340.3 },                           // at 15 degrees Celsius
    } },
    { "Volume", "Объем", {                      // litres
        { "Liters", "литр", 1 }, { "Milliliters", "миллилитр", 1e-3 }, { "Cubic centimeters", "кубический сантиметр", 1e-3 },
        { "Cubic meters", "кубический метр", 1e3 }, { "Cubic inches", "кубический дюйм", INCH * INCH * INCH * 1e3 },
        { "Cubic feet", "кубический фут", FOOT * FOOT * FOOT * 1e3 }, { "Cubic yards", "кубический ярд", YARD * YARD * YARD * 1e3 },
        { "Gallons (UK)", "галлон (британский)", UK_GALLON }, { "Quarts (UK)", "кварта (британская)", UK_GALLON / 4 },
        { "Pints (UK)", "пинта (британская)", UK_GALLON / 8 }, { "Fluid ounces (UK)", "жидкая унция (британская)", UK_GALLON / 160 },
        { "Bushels (UK)", "бушель (британский)", 8 * UK_GALLON }, { "Barrels (UK)", "баррель (британский)", 36 * UK_GALLON },
        { "Gallons, liquid (US)", "галлон (для жидкостей, США)", US_GALLON },
        { "Quarts, liquid (US)", "кварта (для жидкостей, США)", US_GALLON / 4 },
        { "Pints, liquid (US)", "пинта (для жидкостей, США)", US_GALLON / 8 }, { "Fluid ounces (US)", "жидкая унция (США)", US_GALLON / 128 },
        { "Barrels oil", "баррель нефтяной", 42 * US_GALLON }, { "Bushels (US)", "бушель (США)", BUSHEL },
        { "Gallons, dry (US)", "галлон (для сухих веществ, США)", BUSHEL / 8 },
        { "Quarts, dry (US)", "кварта (для сухих веществ, США)", BUSHEL / 32 },
        { "Pints, dry (US)", "пинта (для сухих веществ, США)", BUSHEL / 64 }, { "Gou", "го", SHO / 10 }, { "To", "то", 10 * SHO },
        { "Tananloung", "тананлунг", 1 }, { "Tang", "тан", 20 }, { "Bun", "бун", 1000 }, { "Kwian", "квиан", 2000 },
    } },
    { "Weights", "Вес", {                       // grams
        { "Grams", "грамм", 1 }, { "Kilograms", "килограмм", 1e3 }, { "Tonnes", "тонна", 1e6 },
        { "Quintal (metric)", "квинтал (метрический)", 1e5 }, { "Carats", "карат", 0.2 }, { "Pounds", "фунт", POUND * 1e3 },
        { "Ounces, avoirdupois", "унция (торговая)", POUND * 1e3 / 16 }, { "Ounces, troy", "унция (тройская)", 480 * 0.06479891 },
        { "Stones", "стоун", 14 * POUND * 1e3 }, { "Tons (UK)", "тонна (британская)", 2240 * POUND * 1e3 },
        { "Tons (US)", "тонна (США)", 2000 * POUND * 1e3 }, { "Monme", "моммэ", 3.75 }, { "Kin", "кин", 160 * 3.75 }, { "Kan", "кан", 1000 * 3.75 },
        { "Baht", "бат", 15 },
    } },
    { "Temperature", "Температура", {
        { "Celsius", "градус (по шкале Цельсия)", 0 }, { "Fahrenheit", "градус (по шкале Фаренгейта)", 0 },
        { "Kelvin", "градус (по шкале Кельвина)", 0 }, { "Rankine", "градус (по шкале Ранкина)", 0 },
    } },
    { "Consumption (engines)", "Расход топлива (двигатели)", {
        { "Kilometer/liter", "километр/литр", 0 }, { "Liters/100 kilometers", "литров/100 километров", 0 },
        { "Miles/gallon (UK)", "миль/галлон (британский)", 0 }, { "Miles/gallon (US)", "миль/галлон (США)", 0 },
    } },
};

static std::string convert(const std::string &number, int category, int from, int to)
{
    core_reset();
    paste(number.c_str() + (number[0] == '-'));
    if (number[0] == '-') core_press(IDC_BUTTON_SIGN);
    core_convert(category, from, to);
    return core_display();
}

static double value(const std::string &text)
{
    double v = 0;
    INFO(text);
    REQUIRE(toDouble(text, &v));
    return v;
}

static int count(int category)
{
    int n = 0;
    while (conv_table[category].items[n].unit) n++;
    return n;
}

static std::string name(int category, int n, bool russian = false) { return text(int(conv_table[category].items[n].unit), russian); }
static std::string title(int category, bool russian = false) { return text(int(conv_table[category].category), russian); }

static const Category &definitions(int category)
{
    for (const Category &c : categories) if (title(category) == c.english) return c;
    throw std::runtime_error("no category " + title(category));
}

static const Unit &definition(int category, int n)
{
    for (const Unit &u : definitions(category).units) if (name(category, n) == u.english) return u;
    throw std::runtime_error("no definition of " + name(category, n));
}

static int find(int category, const std::string &unit)
{
    for (int n = 0; n < count(category); n++) if (name(category, n) == unit) return n;
    throw std::runtime_error("no unit " + unit);
}

TEST_CASE("the names of the units")
{
    CHECK(conv_table_len == categories.size());
    for (int c = 0; c < int(conv_table_len); c++) {
        CHECK(title(c, true) == definitions(c).russian);
        std::set<std::string> english, russian;
        for (int n = 0; n < count(c); n++) {
            CHECK(name(c, n, true) == definition(c, n).russian);
            english.insert(name(c, n));
            russian.insert(name(c, n, true));
        }
        CAPTURE(title(c));
        CHECK(english.size() == definitions(c).units.size());                   // all are there, and no two have the same name
        CHECK(russian.size() == english.size());
        CHECK(int(english.size()) == count(c));
    }
}

// In the lists of every language: no two units with the same name, and "Énergie" is not after "Volume"
TEST_CASE("the units in every language")
{
    for (const calc32::Language &l : calc32::languages()) for (int c = 0; c < int(conv_table_len); c++) {
        std::set<std::string> names;
        for (int n = 0; n < count(c); n++) names.insert(calc32::unitName(int(conv_table[c].items[n].unit), l));
        INFO(l.code() << ", " << title(c));
        CHECK(int(names.size()) == count(c));
        CHECK_FALSE(names.count(""));
        for (const std::string &n : names) CHECK(n.find("unit.") == std::string::npos);
    }
    CHECK(calc32::unitName(-1, calc32::languages()[0]) == "");
    calc32::Units units;
    units.fill(*calc32::findLanguage("fr"));
    CHECK(units.list(calc32::Units::Category).names == std::vector<std::string> { "Angle", "Consommation (moteurs)", "Énergie", "Longueur", "Poids",
        "Pression", "Puissance", "Superficie", "Température", "Temps", "Vitesse", "Volume" });
}

TEST_CASE("every unit has the right size")
{
    prepare();
    for (int c = 0; c < int(conv_table_len); c++)
        for (int from = 0; from < count(c); from++) for (int to = 0; to < count(c); to++) {
            const Unit &a = definition(c, from), &b = definition(c, to);
            if (a.size == 0) continue;
            CAPTURE(a.english, b.english);
            const double expected = 7 * a.size / b.size, got = value(convert("7", c, from, to));
            CHECK(std::fabs(got / expected - 1) < 1e-14);
        }
}

TEST_CASE("there and back again")
{
    prepare();
    for (int c = 0; c < int(conv_table_len); c++)
        for (int from = 0; from < count(c); from++) for (int to = 0; to < count(c); to++) {
            CAPTURE(name(c, from), name(c, to));
            convert("7", c, from, to);
            core_convert(c, to, from);
            CHECK(std::string(core_display()) == "7.");
        }
}

TEST_CASE("temperature and fuel consumption")
{
    prepare();
    static const struct { const char *category, *number, *from, *to; double expected; } known[] = {
        { "Temperature", "100", "Celsius",    "Fahrenheit", 212 },
        { "Temperature", "-40", "Celsius",    "Fahrenheit", -40 },
        { "Temperature", "32",  "Fahrenheit", "Celsius",    0 },
        { "Temperature", "0",   "Celsius",    "Kelvin",     273.15 },
        { "Temperature", "0",   "Celsius",    "Rankine",    491.67 },
        { "Temperature", "0",   "Kelvin",     "Fahrenheit", -459.67 },
        { "Consumption (engines)", "5",  "Liters/100 kilometers", "Kilometer/liter",       20 },
        { "Consumption (engines)", "20", "Kilometer/liter",       "Liters/100 kilometers", 5 },
        { "Consumption (engines)", "30", "Miles/gallon (US)",     "Kilometer/liter",       30 * 1.609344 / US_GALLON },
        { "Consumption (engines)", "30", "Miles/gallon (UK)",     "Liters/100 kilometers", 100 * UK_GALLON / 30 / 1.609344 },
    };
    int checked = 0;
    for (const auto &k : known) for (int c = 0; c < int(conv_table_len); c++) {
        if (title(c) != k.category) continue;
        CAPTURE(k.number, k.from, k.to);
        CHECK(std::fabs(value(convert(k.number, c, find(c, k.from), find(c, k.to))) - k.expected) < 1e-12);
        checked++;
    }
    CHECK(checked == 10);
}

// Rates change and the calculator does not go to the internet for them
TEST_CASE("no currencies")
{
    for (unsigned c = 0; c < conv_table_len; c++) CHECK(conv_table[c].category != IDS_CONV_CURRENCY);
}
