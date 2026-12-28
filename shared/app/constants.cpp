#include "constants.h"

namespace calc32 {

// SI units; CODATA 2022, https://physics.nist.gov/cuu/Constants. The values without uncertainty have more digits
const Constant constants[] = {
    { "constant.mathematics", nullptr, nullptr },
    { "constant.pi", "π", nullptr },                         // calculated, as with the button
    { "constant.euler", "e", "2.7182818284590452353602874713526624977572" },
    { "constant.golden", "φ", "1.6180339887498948482045868343656381177203" },

    { "constant.electromagnetism", nullptr, nullptr },
    { "constant.light", "c", "299792458" },
    { "constant.charge", "qₑ", "1.602176634e-19" },
    { "constant.impedance", "Z₀", "376.730313412" },
    { "constant.permeability", "μ₀", "1.25663706127e-6" },
    { "constant.permittivity", "ε₀", "8.8541878188e-12" },

    { "constant.particles", nullptr, nullptr },
    { "constant.planck", "h", "6.62607015e-34" },
    { "constant.charge", "qₑ", "1.602176634e-19" },
    { "constant.fine-structure", "α", "7.2973525643e-3" },

    { "constant.thermodynamics", nullptr, nullptr },
    { "constant.boltzmann", "k", "1.380649e-23" },
    { "constant.mass", "u", "1.66053906892e-27" },
    { "constant.gas", "R", "8.31446261815324" },
    { "constant.stefan-boltzmann", "σ", "5.6703744191844294539709967318892e-8" },
    { "constant.avogadro", "Nₐ", "6.02214076e23" },

    { "constant.gravitation", nullptr, nullptr },
    { "constant.gravitational", "G", "6.67430e-11" },
    { "constant.gravity", "g", "9.80665" },
};
const int constantCount = int(sizeof(constants) / sizeof(constants[0]));

} // namespace calc32
