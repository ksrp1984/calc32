#include "constants.h"

namespace calc32 {

// SI units; CODATA 2022, https://physics.nist.gov/cuu/Constants. The values without uncertainty have more digits
const Constant constants[] = {
    { "Mathematics", "Математика", nullptr, nullptr },
    { "Pi", "Число пи", "π", nullptr },                         // calculated, as with the button
    { "Euler's number", "Число Эйлера", "e", "2.7182818284590452353602874713526624977572" },
    { "Golden ratio", "Золотое сечение", "φ", "1.6180339887498948482045868343656381177203" },

    { "Electromagnetism", "Электромагнетизм", nullptr, nullptr },
    { "Speed of light", "Скорость света", "c", "299792458" },
    { "Elementary charge", "Элементарный заряд", "qₑ", "1.602176634e-19" },
    { "Impedance of vacuum", "Волновое сопротивление вакуума", "Z₀", "376.730313412" },
    { "Permeability of vacuum", "Магнитная постоянная", "μ₀", "1.25663706127e-6" },
    { "Permittivity of vacuum", "Электрическая постоянная", "ε₀", "8.8541878188e-12" },

    { "Elementary particles", "Элементарные частицы", nullptr, nullptr },
    { "Planck constant", "Постоянная Планка", "h", "6.62607015e-34" },
    { "Elementary charge", "Элементарный заряд", "qₑ", "1.602176634e-19" },
    { "Fine-structure constant", "Постоянная тонкой структуры", "α", "7.2973525643e-3" },

    { "Thermodynamics", "Термодинамика", nullptr, nullptr },
    { "Boltzmann constant", "Постоянная Больцмана", "k", "1.380649e-23" },
    { "Atomic mass unit", "Атомная единица массы", "u", "1.66053906892e-27" },
    { "Molar gas constant", "Универсальная газовая постоянная", "R", "8.31446261815324" },
    { "Stefan-Boltzmann constant", "Постоянная Стефана - Больцмана", "σ", "5.6703744191844294539709967318892e-8" },
    { "Avogadro constant", "Число Авогадро", "Nₐ", "6.02214076e23" },

    { "Gravitation", "Гравитация", nullptr, nullptr },
    { "Gravitational constant", "Гравитационная постоянная", "G", "6.67430e-11" },
    { "Gravity of Earth", "Ускорение свободного падения", "g", "9.80665" },
};
const int constantCount = int(sizeof(constants) / sizeof(constants[0]));

} // namespace calc32
