#include "FactoryPresets_FX.h"

std::vector<PresetBar::Factory> makeFactoryPresets()
{
    return {
        { "Init", "", { { "hpCutoff", 20.0 }, { "lpCutoff", 20000.0 } } },
        { "Dark Filter 1", "Dark", { { "hpCutoff", 20.0 }, { "lpCutoff", 10000.0 } } },
        { "Dark Filter 2", "Dark", { { "hpCutoff", 20.0 }, { "lpCutoff", 5000.0 } } },
        { "Bright Filter 1", "Bright", { { "hpCutoff", 500.0 }, { "lpCutoff", 20000.0 } } },
        { "Bright Filter 2", "Bright", { { "hpCutoff", 1000.0 }, { "lpCutoff", 20000.0 } } },
    };
}
