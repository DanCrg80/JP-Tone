#include "FactoryPresets_FX.h"

std::vector<PresetBar::Factory> makeFactoryPresets()
{
    return {
        { "Init", "", { { "bass", 0.0 }, { "treble", 0.0 }, { "autoGain", 0.0 } } },
        { "Epic", "", { { "bass", 28.0 }, { "treble", 23.0 }, { "autoGain", 0.0 } } },
        { "Calm", "", { { "bass", 20.0 }, { "treble", -30.0 }, { "autoGain", 0.0 } } },
    };
}
