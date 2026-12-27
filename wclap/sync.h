/*
    What the engine (module.wasm) and the editor (ui.wasm) tell each other beside parameters and states. Both hold a complete
    SqueezerAudioProcessor, but the editor's never plays.

        levels  module -> UI   Levels for the meters, when they have changed
        reset   UI -> module   No payload: the button "Reset" sets the meters back
*/

#pragma once

#include "plugin_processor.h"

#include <wclap_juce/protocol.h>

namespace squeezer_sync
{
constexpr uint8_t kLevels = juce::webclap::protocol::firstPluginType;
constexpr uint8_t kReset  = juce::webclap::protocol::firstPluginType + 1;

struct Levels
{
    struct Channel
    {
        float gainReduction, peakInput, peakOutput, averageInput, averageOutput;
        bool operator== (const Channel&) const = default;
    };

#ifdef SQUEEZER_MONO
    static constexpr int numChannels = 1;
#else
    static constexpr int numChannels = 2;
#endif

    Channel channels[numChannels];
    bool operator== (const Levels&) const = default;
};
} // namespace squeezer_sync
