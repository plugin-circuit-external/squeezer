/*
    Squeezer as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. SQUEEZER_HEADLESS leaves out the editor,
    which is ui.wasm (editor.cpp). sync.h lists what the two tell each other.
*/

#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

namespace
{
using namespace squeezer_sync;

struct Page final : wclap_juce::PageExtension
{
    void opened() override { sent.reset(); }

    void update (juce::AudioProcessor& processor, const Sender& send) override
    {
        auto& p = static_cast<SqueezerAudioProcessor&> (processor);
        Levels levels;

        for (int channel = 0; channel < Levels::numChannels; ++channel)
            levels.channels[channel] = { p.getGainReduction (channel), p.getPeakMeterInputLevel (channel), p.getPeakMeterOutputLevel (channel),
                p.getAverageMeterInputLevel (channel), p.getAverageMeterOutputLevel (channel) };

        if (sent == levels)
            return;

        sent = levels;
        send (kLevels, &levels, sizeof (levels));
    }

    void receive (juce::AudioProcessor& processor, uint8_t type, const void*, size_t) override
    {
        if (type == kReset)
            static_cast<SqueezerAudioProcessor&> (processor).resetMeters();
    }

    // A mode switch moves its value to the nearest preset, which the host has to hear
    bool needsMainThread (juce::AudioProcessor& processor) const noexcept override { return modesOf (processor) != modes; }

    void runMainThread (juce::AudioProcessor& processor) override
    {
        const auto now = modesOf (processor);

        for (size_t i = 0; i < now.size(); ++i)
            if (std::exchange (modes[i], now[i]) != now[i])
            {
                auto* value = processor.getParameters()[switches[i] + 1];
                value->sendValueChangedMessageToListeners (value->getValue());
            }
    }

private:
    using P = SqueezerPluginParameters;
    static constexpr std::array switches { P::selThresholdSwitch, P::selRatioSwitch, P::selAttackRateSwitch, P::selReleaseRateSwitch,
        P::selMakeupGainSwitch, P::selWetMixSwitch, P::selSidechainHPFCutoffSwitch, P::selSidechainLPFCutoffSwitch,
        P::selInputTrimSwitch, P::selStereoLinkSwitch };
    using Modes = std::array<bool, switches.size()>;

    static Modes modesOf (juce::AudioProcessor& processor) noexcept
    {
        Modes result;
        for (size_t i = 0; i < result.size(); ++i)
            result[i] = processor.getParameters()[switches[i]]->getValue() != 0.0f;
        return result;
    }

    Modes modes = [] { Modes m; m.fill (true); return m; }(); // they start with presets
    std::optional<Levels> sent;
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
#ifdef SQUEEZER_MONO
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_COMPRESSOR, CLAP_PLUGIN_FEATURE_MONO, nullptr };
#else
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_COMPRESSOR, CLAP_PLUGIN_FEATURE_STEREO, nullptr };
#endif

    static const PluginInfo info {
#ifdef SQUEEZER_MONO
        "de.mzuther.squeezer-mono", // the original has no CLAP, its bundle identifier is de.mzuther.Squeezer
#else
        "de.mzuther.squeezer", // the original has no CLAP, its bundle identifier is de.mzuther.Squeezer
#endif
        JucePlugin_Name,
        JucePlugin_Manufacturer,
        "https://github.com/mzuther/Squeezer",
        JucePlugin_VersionString,
        JucePlugin_Desc,
        features,
        "/ui/index.html",
        773,
        213
    };

    return info;
}
