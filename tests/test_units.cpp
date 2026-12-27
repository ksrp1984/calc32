// Every unit of the conversion mode against its definition, calculated here independently of conv_table.c.
// A unit that is not listed here fails the test, so a new one cannot come without its definition.
#include "catch_amalgamated.hpp"
#include "conv_table.h"
#include "keys.h"
#include <cmath>
#include <map>

static const double PI = 3.14159265358979323846, YARD = 0.9144, FOOT = YARD / 3, INCH = FOOT / 12, POUND = 0.45359237,
    GRAVITY = 9.80665, US_GALLON = 231 * INCH * INCH * INCH * 1000, UK_GALLON = 4.54609, SHAKU = 10.0 / 33,
    TSUBO = 36 * SHAKU * SHAKU, SHO = 2401.0 / 1331, AU = 149597870700.0, BTU = 1055.05585262,
    BUSHEL = 2150.42 * INCH * INCH * INCH * 1000, WA = 2, FATHOM_HUNGARY = 1.8964838;

// How many base units there are in one unit
static const std::map<unsigned, double> units = {
    // degrees
    { IDS_ANGLE_DEGREES, 1 }, { IDS_ANGLE_ARCMINUTES, 1 / 60.0 }, { IDS_ANGLE_ARCSECONDS, 1 / 3600.0 },
    { IDS_ANGLE_GRADIANS, 360 / 400.0 }, { IDS_ANGLE_RADIANS, 180 / PI },
    // square metres
    { IDS_AREA_SQUARE_METER, 1 }, { IDS_AREA_ARES, 10 * 10 }, { IDS_AREA_HECTARES, 100 * 100 },
    { IDS_AREA_SQUARE_KILOMETERS, 1e3 * 1e3 }, { IDS_AREA_SQUARE_CENTIMETERS, 1e-2 * 1e-2 }, { IDS_AREA_SQUARE_MILLIMETERS, 1e-3 * 1e-3 },
    { IDS_AREA_SQUARE_INCHES, INCH * INCH }, { IDS_AREA_SQUARE_FEET, FOOT * FOOT }, { IDS_AREA_SQUARE_YARD, YARD * YARD },
    { IDS_AREA_SQUARE_FATHOMS, 4 * YARD * YARD }, { IDS_AREA_SQUARE_MILES, 1760 * YARD * 1760 * YARD },
    { IDS_AREA_ACRES, 4840 * YARD * YARD }, { IDS_AREA_ACRES_US, 4840 * (36 / 39.37) * (36 / 39.37) },
    { IDS_AREA_ACRES_SCOTS, 5000 },                         // as in ReactOS; the old acre was not the same everywhere
    { IDS_AREA_SQUARE_FATHOMS_HUNGARY, FATHOM_HUNGARY * FATHOM_HUNGARY },
    { IDS_AREA_SQUARE_SHAKU, SHAKU * SHAKU }, { IDS_AREA_TSUBO, TSUBO }, { IDS_AREA_PYEONG, TSUBO }, { IDS_AREA_SE, 30 * TSUBO },
    { IDS_AREA_TAN, 300 * TSUBO }, { IDS_AREA_DANBO, 300 * TSUBO }, { IDS_AREA_CHOU, 3000 * TSUBO }, { IDS_AREA_JEONGBO, 3000 * TSUBO },
    { IDS_AREA_MU, 10000 / 15.0 }, { IDS_AREA_SQUARE_VA, WA * WA }, { IDS_AREA_RAI, 400 * WA * WA },
    // joules
    { IDS_ENERGY_JOULES, 1 }, { IDS_ENERGY_KILOJOULES, 1000 }, { IDS_ENERGY_KILOWATT_HOURS, 1000.0 * 3600 }, { IDS_ENERGY_ERGS, 1e-7 },
    { IDS_ENERGY_EVS, 1.602176634e-19 }, { IDS_ENERGY_FOOT_POUNDS, FOOT * POUND * GRAVITY }, { IDS_ENERGY_BTUS, BTU },
    { IDS_ENERGY_15_C_CALORIES, 4.1855 }, { IDS_ENERGY_IT_CALORIES, 4.1868 }, { IDS_ENERGY_IT_KILOCALORIES, 4186.8 },
    { IDS_ENERGY_TH_CALORIES, 4.184 }, { IDS_ENERGY_NUTRITION_CALORIES, 4184 },
    // metres
    { IDS_LENGTH_METERS, 1 }, { IDS_LENGTH_KILOMETERS, 1e3 }, { IDS_LENGTH_CENTIMETERS, 1e-2 }, { IDS_LENGTH_MILLIMETERS, 1e-3 },
    { IDS_LENGTH_MICRONS, 1e-6 }, { IDS_LENGTH_ANGSTROMS, 1e-10 }, { IDS_LENGTH_ASTRONOMICAL_UNITS, AU },
    { IDS_LENGTH_PARSECS, AU * 648000 / PI }, { IDS_LENGTH_LIGHT_YEARS, 299792458.0 * 86400 * 365.25 }, { IDS_LENGTH_NAUTICAL_MILES, 1852 },
    { IDS_LENGTH_INCHES, INCH }, { IDS_LENGTH_FEET, FOOT }, { IDS_LENGTH_YARDS, YARD }, { IDS_LENGTH_MILES, 1760 * YARD },
    { IDS_LENGTH_FATHOMS, 2 * YARD }, { IDS_LENGTH_RODS, 5.5 * YARD }, { IDS_LENGTH_CHAINS_UK, 22 * YARD }, { IDS_LENGTH_LINKS_UK, 0.22 * YARD },
    { IDS_LENGTH_FURLONGS, 220 * YARD }, { IDS_LENGTH_HANDS, 4 * INCH }, { IDS_LENGTH_SPAN, 9 * INCH }, { IDS_LENGTH_PICAS, INCH / 6 },
    { IDS_LENGTH_BARLEYCORNS, INCH / 3 }, { IDS_LENGTH_FATHOMS_HUNGARY, FATHOM_HUNGARY },
    { IDS_LENGTH_CHI, 1 / 3.0 }, { IDS_LENGTH_CUN, 1 / 30.0 }, { IDS_LENGTH_ZHANG, 10 / 3.0 },
    { IDS_LENGTH_SUN, SHAKU / 10 }, { IDS_LENGTH_SHAKU, SHAKU }, { IDS_LENGTH_KEN, 6 * SHAKU }, { IDS_LENGTH_CHOU, 360 * SHAKU },
    { IDS_LENGTH_RI_JAPAN, 36 * 360 * SHAKU }, { IDS_LENGTH_RI_KOREA, 1296 * SHAKU },
    { IDS_LENGTH_VA, WA }, { IDS_LENGTH_SAWK, WA / 4 }, { IDS_LENGTH_KEUB, WA / 8 }, { IDS_LENGTH_NIEU, WA / 96 }, { IDS_LENGTH_KABIET, WA / 384 },
    { IDS_LENGTH_HUNH, WA / 768 }, { IDS_LENGTH_SEN, 20 * WA }, { IDS_LENGTH_YOTE, 8000 * WA },
    // watts
    { IDS_POWER_WATTS, 1 }, { IDS_POWER_KILOWATTS, 1e3 }, { IDS_POWER_MEGAWATTS, 1e6 }, { IDS_POWER_BTUS_PER_MINUTE, BTU / 60 },
    { IDS_POWER_FPS_PER_MINUTE, FOOT * POUND * GRAVITY / 60 }, { IDS_POWER_HORSEPOWER, 550 * FOOT * POUND * GRAVITY },
    // pascals
    { IDS_PRESSURE_PASCALS, 1 }, { IDS_PRESSURE_HECTOPASCALS, 100 }, { IDS_PRESSURE_KILOPASCALS, 1000 }, { IDS_PRESSURE_BARS, 1e5 },
    { IDS_PRESSURE_ATMOSPHERES, 101325 }, { IDS_PRESSURE_MM_OF_MERCURY, 13.5951 * GRAVITY }, { IDS_PRESSURE_PSI, POUND * GRAVITY / INCH / INCH },
    // seconds
    { IDS_TIME_SECONDS, 1 }, { IDS_TIME_MINUTES, 60 }, { IDS_TIME_HOURS, 3600 }, { IDS_TIME_DAYS, 86400 }, { IDS_TIME_WEEKS, 7 * 86400 },
    { IDS_TIME_YEARS, 365.2425 * 86400 }, { IDS_TIME_MILLISECONDS, 1e-3 }, { IDS_TIME_MICROSECONDS, 1e-6 }, { IDS_TIME_NANOSECONDS, 1e-9 },
    // metres per second
    { IDS_VELOCITY_METERS_SECOND, 1 }, { IDS_VELOCITY_CMS_SECOND, 0.01 }, { IDS_VELOCITY_KILOMETERS_HOUR, 1 / 3.6 },
    { IDS_VELOCITY_FEET_SECOND, FOOT }, { IDS_VELOCITY_FEET_HOUR, FOOT / 3600 }, { IDS_VELOCITY_MILES_HOUR, 1760 * YARD / 3600 },
    { IDS_VELOCITY_KNOTS, 1852 / 3600.0 }, { IDS_VELOCITY_MACH, 340.3 },             // at 15 degrees Celsius
    // litres
    { IDS_VOLUME_LITERS, 1 }, { IDS_VOLUME_MILLILITERS, 1e-3 }, { IDS_VOLUME_CUBIC_CENTIMETERS, 1e-3 }, { IDS_VOLUME_CUBIC_METERS, 1e3 },
    { IDS_VOLUME_CUBIC_INCHES, INCH * INCH * INCH * 1e3 }, { IDS_VOLUME_CUBIC_FEET, FOOT * FOOT * FOOT * 1e3 },
    { IDS_VOLUME_CUBIC_YARDS, YARD * YARD * YARD * 1e3 },
    { IDS_VOLUME_GALLONS_UK, UK_GALLON }, { IDS_VOLUME_QUARTS_UK, UK_GALLON / 4 }, { IDS_VOLUME_PINTS_UK, UK_GALLON / 8 },
    { IDS_VOLUME_FLUID_OUNCES_UK, UK_GALLON / 160 }, { IDS_VOLUME_BUSHELS_UK, 8 * UK_GALLON }, { IDS_VOLUME_BARRELS_UK, 36 * UK_GALLON },
    { IDS_VOLUME_GALLONS_LIQUID_US, US_GALLON }, { IDS_VOLUME_QUARTS_LIQUID_US, US_GALLON / 4 }, { IDS_VOLUME_PINTS_LIQUID_US, US_GALLON / 8 },
    { IDS_VOLUME_FLUID_OUNCES_US, US_GALLON / 128 }, { IDS_VOLUME_BARRELS_OIL, 42 * US_GALLON },
    { IDS_VOLUME_BUSHELS_US, BUSHEL }, { IDS_VOLUME_GALLONS_DRY_US, BUSHEL / 8 }, { IDS_VOLUME_QUARTS_DRY_US, BUSHEL / 32 },
    { IDS_VOLUME_PINTS_DRY_US, BUSHEL / 64 }, { IDS_VOLUME_GOU, SHO / 10 }, { IDS_VOLUME_TO, 10 * SHO },
    { IDS_VOLUME_TANANLOUNG, 1 }, { IDS_VOLUME_TANG, 20 }, { IDS_VOLUME_BUN, 1000 }, { IDS_VOLUME_KWIAN, 2000 },
    // grams
    { IDS_WEIGHT_GRAMS, 1 }, { IDS_WEIGHT_KILOGRAMS, 1e3 }, { IDS_WEIGHT_TONNES, 1e6 }, { IDS_WEIGHT_QUINTAL_METRIC, 1e5 }, { IDS_WEIGHT_CARATS, 0.2 },
    { IDS_WEIGHT_POUNDS, POUND * 1e3 }, { IDS_WEIGHT_OUNCES_AVOIRDUPOIS, POUND * 1e3 / 16 }, { IDS_WEIGHT_OUNCES_TROY, 480 * 0.06479891 },
    { IDS_WEIGHT_STONES, 14 * POUND * 1e3 }, { IDS_WEIGHT_TONS_UK, 2240 * POUND * 1e3 }, { IDS_WEIGHT_TONS_US, 2000 * POUND * 1e3 },
    { IDS_WEIGHT_MONME, 3.75 }, { IDS_WEIGHT_KIN, 160 * 3.75 }, { IDS_WEIGHT_KAN, 1000 * 3.75 }, { IDS_WEIGHT_BAHT, 15 },
};

static std::string convert(const std::string &number, int category, int from, int to)
{
    core_reset();
    core_paste(number.c_str() + (number[0] == '-'));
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

static bool simple(unsigned category) { return category != IDS_CONV_TEMPERATURE && category != IDS_CONV_CONSUMPTION; }

TEST_CASE("every unit has the right size")
{
    prepare();
    size_t checked = 0;
    for (int c = 0; c < int(conv_table_len); c++) {
        if (!simple(conv_table[c].category)) continue;
        for (int from = 0; from < count(c); from++) for (int to = 0; to < count(c); to++) {
            const unsigned a = conv_table[c].items[from].unit, b = conv_table[c].items[to].unit;
            CAPTURE(conv_table[c].category, a, b);
            REQUIRE(units.count(a) == 1);
            const double expected = 7 * units.at(a) / units.at(b), got = value(convert("7", c, from, to));
            CHECK(std::fabs(got / expected - 1) < 1e-14);
        }
        checked += size_t(count(c));
    }
    CHECK(checked == units.size());                         // nothing disappeared either
}

TEST_CASE("there and back again")
{
    prepare();
    for (int c = 0; c < int(conv_table_len); c++)
        for (int from = 0; from < count(c); from++) for (int to = 0; to < count(c); to++) {
            CAPTURE(conv_table[c].items[from].unit, conv_table[c].items[to].unit);
            convert("7", c, from, to);
            core_convert(c, to, from);
            CHECK(std::string(core_display()) == "7.");
        }
}

static int find(unsigned category, unsigned unit, int *index)
{
    for (int c = 0; c < int(conv_table_len); c++)
        for (int i = 0; conv_table[c].category == category && i < count(c); i++)
            if (conv_table[c].items[i].unit == unit) { *index = i; return c; }
    FAIL("no unit " << unit);
    return 0;
}

TEST_CASE("temperature and fuel consumption")
{
    prepare();
    static const struct { unsigned category; const char *number; unsigned from, to; double expected; } known[] = {
        { IDS_CONV_TEMPERATURE, "100",  IDS_TEMPERATURE_CELSIUS,    IDS_TEMPERATURE_FAHRENHEIT, 212 },
        { IDS_CONV_TEMPERATURE, "-40",  IDS_TEMPERATURE_CELSIUS,    IDS_TEMPERATURE_FAHRENHEIT, -40 },
        { IDS_CONV_TEMPERATURE, "32",   IDS_TEMPERATURE_FAHRENHEIT, IDS_TEMPERATURE_CELSIUS,    0 },
        { IDS_CONV_TEMPERATURE, "0",    IDS_TEMPERATURE_CELSIUS,    IDS_TEMPERATURE_KELVIN,     273.15 },
        { IDS_CONV_TEMPERATURE, "0",    IDS_TEMPERATURE_CELSIUS,    IDS_TEMPERATURE_RANKINE,    491.67 },
        { IDS_CONV_TEMPERATURE, "0",    IDS_TEMPERATURE_KELVIN,     IDS_TEMPERATURE_FAHRENHEIT, -459.67 },
        { IDS_CONV_CONSUMPTION, "5",    IDS_CONSUMPTION_L_PER_100_KM, IDS_CONSUMPTION_KM_PER_L, 20 },
        { IDS_CONV_CONSUMPTION, "20",   IDS_CONSUMPTION_KM_PER_L, IDS_CONSUMPTION_L_PER_100_KM, 5 },
        { IDS_CONV_CONSUMPTION, "30",   IDS_CONSUMPTION_MILES_GALLON_US, IDS_CONSUMPTION_KM_PER_L, 30 * 1.609344 / US_GALLON },
        { IDS_CONV_CONSUMPTION, "30",   IDS_CONSUMPTION_MILES_GALLON_UK, IDS_CONSUMPTION_L_PER_100_KM, 100 * UK_GALLON / 30 / 1.609344 },
    };
    for (const auto &k : known) {
        int from = 0, to = 0;
        const int c = find(k.category, k.from, &from);
        find(k.category, k.to, &to);
        CAPTURE(k.number, k.from, k.to);
        CHECK(std::fabs(value(convert(k.number, c, from, to)) - k.expected) < 1e-12);
    }
}

// Rates change and the calculator does not go to the internet for them
TEST_CASE("no currencies")
{
    for (unsigned c = 0; c < conv_table_len; c++) CHECK(conv_table[c].category != IDS_CONV_CURRENCY);
}
