/* ----------------------------------------------------------------------------

   Squeezer
   ========
   Flexible general-purpose audio compressor with a touch of citrus

   Copyright (c) 2013-2020 Martin Zuther (http://www.mzuther.de/)

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.

   Thank you for using free software!

---------------------------------------------------------------------------- */

#include "plugin_processor.h"

#if ! SQUEEZER_HEADLESS
#include "plugin_editor.h"
#endif


// What the host and the editor see of a parameter.  Its index is its identifier, as in the versions before.
class HostParameter :
    public AudioProcessorParameter
{
public:
    HostParameter(SqueezerAudioProcessor &processor,
                  SqueezerPluginParameters &parameters,
                  int index) :
        processor_(processor),
        parameter_(*parameters.getPluginParameter(index)),
        index_(index),
        defaultValue_(parameter_.getFloat())
    {
    }

    float getValue() const override
    {
        return parameter_.getFloat();
    }

    void setValue(float newValue) override
    {
        processor_.setParameter(index_, newValue);
    }

    float getDefaultValue() const override
    {
        return defaultValue_;
    }

    String getName(int maximumLength) const override
    {
        return parameter_.getName().substring(0, maximumLength);
    }

    String getLabel() const override
    {
        return {};
    }

    String getText(float value, int maximumLength) const override
    {
        return parameter_.getTextFromFloat(value).substring(0, maximumLength);
    }

    float getValueForText(const String &text) const override
    {
        const float value = parameter_.getFloatFromText(text);
        return value < 0.0f ? getValue() : value;
    }

private:
    SqueezerAudioProcessor &processor_;
    frut::parameters::Parameter &parameter_;
    const int index_;
    const float defaultValue_;
};


/*==============================================================================

Flow of parameter processing:

  Editor:      buttonClicked(button) / sliderValueChanged(slider)
  Processor:   changeParameter(nIndex, fValue)
  Processor:   setParameter(nIndex, fValue)
  Parameters:  setFloat(nIndex, fValue)
  Editor:      timerCallback()
  Editor:      updateParameter(nIndex)

==============================================================================*/

SqueezerAudioProcessor::SqueezerAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(getBusesProperties())
#endif
{
    frut::Frut::printVersionNumbers();

    sampleRateIsValid_ = false;
    hasSideChain_ = false;

    setLatencySamples(0);

    for (int nIndex = 0; nIndex < pluginParameters_.getNumParameters(false); ++nIndex)
    {
        addParameter(new HostParameter(*this, pluginParameters_, nIndex));
    }
}


SqueezerAudioProcessor::~SqueezerAudioProcessor()
{
}


AudioProcessor::BusesProperties SqueezerAudioProcessor::getBusesProperties()
{
#ifdef SQUEEZER_MONO

#if JucePlugin_Build_VST

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

    return BusesProperties()
           .withInput("Main / SC In",
                      AudioChannelSet::discreteChannels(2))
           .withOutput("Main Out",
                       AudioChannelSet::mono())
           .withInput("Disabled In",
                      AudioChannelSet::disabled());

#else // SQUEEZER_EXTERNAL_SIDECHAIN == 1

    return BusesProperties()
           .withInput("Main In",
                      AudioChannelSet::mono())
           .withOutput("Main Out",
                       AudioChannelSet::mono())
           .withInput("Disabled In",
                      AudioChannelSet::disabled());

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

#else // JucePlugin_Build_VST

    return BusesProperties()
           .withInput("Main In",
                      AudioChannelSet::mono())
           .withOutput("Main Out",
                       AudioChannelSet::mono())
           .withInput("Side-Chain In",
                      AudioChannelSet::mono());

#endif // JucePlugin_Build_VST

#else // SQUEEZER_MONO

#if JucePlugin_Build_VST

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

    return BusesProperties()
           .withInput("Main / SC In",
                      AudioChannelSet::discreteChannels(4))
           .withOutput("Main Out",
                       AudioChannelSet::stereo())
           .withInput("Disabled In",
                      AudioChannelSet::disabled());

#else // SQUEEZER_EXTERNAL_SIDECHAIN == 1

    return BusesProperties()
           .withInput("Main In",
                      AudioChannelSet::stereo())
           .withOutput("Main Out",
                       AudioChannelSet::stereo())
           .withInput("Disabled In",
                      AudioChannelSet::disabled());

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

#else // JucePlugin_Build_VST

    return BusesProperties()
           .withInput("Main In",
                      AudioChannelSet::stereo())
           .withOutput("Main Out",
                       AudioChannelSet::stereo())
           .withInput("Side-Chain In",
                      AudioChannelSet::stereo());

#endif // JucePlugin_Build_VST

#endif // SQUEEZER_MONO
}


#ifndef JucePlugin_PreferredChannelConfigurations
bool SqueezerAudioProcessor::isBusesLayoutSupported(
    const BusesLayout &layouts) const
{
    // main bus: do not allow disabling of input channels
    if (layouts.getMainInputChannelSet().isDisabled())
    {
        return false;
    }

#ifdef SQUEEZER_MONO

    // main output must be mono
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::mono())
    {
        return false;
    }

    // main input is mono
    if (layouts.getMainInputChannelSet() == AudioChannelSet::mono())
    {

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

        // side chain input is mono ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::mono())
        {
            return true;
        }

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

        // no side chain input ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::disabled())
        {
            return true;
        }
    }

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

    // main input has two channels
    if (layouts.getMainInputChannelSet().size() == 2)
    {
        // no side chain input ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::disabled())
        {
            return true;
        }
    }

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

#else // SQUEEZER_MONO

    // main output must be stereo
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
    {
        return false;
    }

    // main input is stereo
    if (layouts.getMainInputChannelSet() == AudioChannelSet::stereo())
    {

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

        // side chain input is stereo ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::stereo())
        {
            return true;
        }

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

        // no side chain input ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::disabled())
        {
            return true;
        }
    }

#if SQUEEZER_EXTERNAL_SIDECHAIN == 1

    // main input has four channels
    if (layouts.getMainInputChannelSet().size() == 4)
    {
        // no side chain input ==> okay
        if (layouts.getChannelSet(true, 1) == AudioChannelSet::disabled())
        {
            return true;
        }
    }

#endif // SQUEEZER_EXTERNAL_SIDECHAIN == 1

#endif // SQUEEZER_MONO

    // current channel layout is not allowed
    return false;
}
#endif // JucePlugin_PreferredChannelConfigurations


const String SqueezerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}


int SqueezerAudioProcessor::getNumParameters()
{
    return pluginParameters_.getNumParameters(false);
}


const String SqueezerAudioProcessor::getParameterName(
    int nIndex)
{
    return pluginParameters_.getName(nIndex);
}


const String SqueezerAudioProcessor::getParameterText(
    int nIndex)
{
    return pluginParameters_.getText(nIndex);
}


String SqueezerAudioProcessor::getParameters()
{
    return pluginParameters_.toString();
}


float SqueezerAudioProcessor::getParameter(
    int nIndex)
{
    // This method will be called by the host, probably on the audio
    // thread, so it's absolutely time-critical. Don't use critical
    // sections or anything GUI-related, or anything at all that may
    // block in any way!

    return pluginParameters_.getFloat(nIndex);
}


void SqueezerAudioProcessor::changeParameter(
    int nIndex,
    float fValue)
{
    // This method will be called by the host, probably on the audio
    // thread, so it's absolutely time-critical. Don't use critical
    // sections or anything GUI-related, or anything at all that may
    // block in any way!

    // notify host of parameter change (this will automatically call
    // "setParameter"!)
    AudioProcessorParameter *parameter = AudioProcessor::getParameters()[nIndex];
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(fValue);
    parameter->endChangeGesture();
}


void SqueezerAudioProcessor::setParameter(
    int nIndex,
    float fValue)
{
    // This method will be called by the host, probably on the audio
    // thread, so it's absolutely time-critical. Don't use critical
    // sections or anything GUI-related, or anything at all that may
    // block in any way!

    // Please only call this method directly for non-automatable
    // values!

    // update signal processing unit
    switch (nIndex)
    {
    case SqueezerPluginParameters::selBypass:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            bool bBypassCompressor = pluginParameters_.getBoolean(nIndex);
            compressor_->setBypass(bBypassCompressor);
        }

        break;

    case SqueezerPluginParameters::selRmsWindowSize:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fRmsWindowSizeMilliSeconds = pluginParameters_.getRealFloat(nIndex);
            compressor_->setRmsWindowSize(fRmsWindowSizeMilliSeconds);
        }

        break;

    case SqueezerPluginParameters::selDesign:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nDesign = pluginParameters_.getRealInteger(nIndex);
            compressor_->setDesign(nDesign);
        }

        break;

    case SqueezerPluginParameters::selCurveType:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nCurveType = pluginParameters_.getRealInteger(nIndex);
            compressor_->setCurve(nCurveType);
        }

        break;

    case SqueezerPluginParameters::selGainStage:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nGainStage = pluginParameters_.getRealInteger(nIndex);
            compressor_->setGainStage(nGainStage);
        }

        break;

    case SqueezerPluginParameters::selThreshold:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fThreshold = pluginParameters_.getRealFloat(nIndex);
            compressor_->setThreshold(fThreshold);
        }

        break;

    case SqueezerPluginParameters::selRatio:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fRatio = pluginParameters_.getRealFloat(nIndex);
            compressor_->setRatio(fRatio);
        }

        break;

    case SqueezerPluginParameters::selKneeWidth:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fKneeWidth = pluginParameters_.getRealFloat(nIndex);
            compressor_->setKneeWidth(fKneeWidth);
        }

        break;

    case SqueezerPluginParameters::selAttackRate:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fAttackRate = pluginParameters_.getRealFloat(nIndex);
            compressor_->setAttackRate(fAttackRate);
        }

        break;

    case SqueezerPluginParameters::selReleaseRate:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nReleaseRate = pluginParameters_.getRealInteger(nIndex);
            compressor_->setReleaseRate(nReleaseRate);
        }

        break;

    case SqueezerPluginParameters::selInputTrim:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fInputTrim = pluginParameters_.getRealFloat(nIndex);
            compressor_->setInputTrim(fInputTrim);
        }

        break;

    case SqueezerPluginParameters::selAutoMakeupGain:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            bool bAutoMakeupGain = pluginParameters_.getBoolean(nIndex);
            compressor_->setAutoMakeupGain(bAutoMakeupGain);
        }

        break;

    case SqueezerPluginParameters::selMakeupGain:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            float fMakeupGain = pluginParameters_.getRealFloat(nIndex);
            compressor_->setMakeupGain(fMakeupGain);
        }

        break;

    case SqueezerPluginParameters::selStereoLink:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nStereoLink = pluginParameters_.getRealInteger(nIndex);
            compressor_->setStereoLink(nStereoLink);
        }

        break;

    case SqueezerPluginParameters::selWetMix:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nWetMix = pluginParameters_.getRealInteger(nIndex);
            compressor_->setWetMix(nWetMix);
        }

        break;

    case SqueezerPluginParameters::selSidechainInput:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            bool bSidechainInput = pluginParameters_.getBoolean(nIndex);
            compressor_->setSidechainInput(bSidechainInput);
        }

        break;

    case SqueezerPluginParameters::selSidechainHPFCutoff:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nSidechainHPFCutoff = pluginParameters_.getRealInteger(nIndex);
            compressor_->setSidechainHPFCutoff(nSidechainHPFCutoff);
        }

        break;

    case SqueezerPluginParameters::selSidechainLPFCutoff:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            int nSidechainLPFCutoff = pluginParameters_.getRealInteger(nIndex);
            compressor_->setSidechainLPFCutoff(nSidechainLPFCutoff);
        }

        break;

    case SqueezerPluginParameters::selSidechainListen:

        pluginParameters_.setFloat(nIndex, fValue);

        if (compressor_)
        {
            bool bSidechainListen = pluginParameters_.getBoolean(nIndex);
            compressor_->setSidechainListen(bSidechainListen);
        }

        break;

    default:
    {
        frut::parameters::ParCombined *pCombined = dynamic_cast<frut::parameters::ParCombined *>(pluginParameters_.getPluginParameter(nIndex + 1));

        if (pCombined)
        {
            switch (nIndex)
            {
            case SqueezerPluginParameters::selThresholdSwitch:
            case SqueezerPluginParameters::selRatioSwitch:

            case SqueezerPluginParameters::selAttackRateSwitch:
            case SqueezerPluginParameters::selReleaseRateSwitch:

            case SqueezerPluginParameters::selInputTrimSwitch:
            case SqueezerPluginParameters::selMakeupGainSwitch:
            case SqueezerPluginParameters::selStereoLinkSwitch:
            case SqueezerPluginParameters::selWetMixSwitch:

            case SqueezerPluginParameters::selSidechainHPFCutoffSwitch:
            case SqueezerPluginParameters::selSidechainLPFCutoffSwitch:

                pCombined->setMode(fValue != 0.0f);

                // the value may have moved to the nearest preset
                setParameter(nIndex + 1, pCombined->getFloat());
                break;

            default:
                DBG("[Squeezer] processor::setParameter ==> invalid combined index");
                break;
            }
        }
        else
        {
            DBG("[Squeezer] processor::setParameter ==> invalid index");
        }
    }
    break;
    }

    // the change flag stays set until an editor has shown the new value
}


void SqueezerAudioProcessor::clearChangeFlag(
    int nIndex)
{
    pluginParameters_.clearChangeFlag(nIndex);
}


bool SqueezerAudioProcessor::hasChanged(
    int nIndex)
{
    return pluginParameters_.hasChanged(nIndex);
}


void SqueezerAudioProcessor::updateParameters(
    bool bIncludeHiddenParameters)
{
    int nNumParameters = pluginParameters_.getNumParameters(false);

    for (int nIndex = 0; nIndex < nNumParameters; ++nIndex)
    {
        if (pluginParameters_.hasChanged(nIndex))
        {
            float fValue = pluginParameters_.getFloat(nIndex);
            changeParameter(nIndex, fValue);
        }
    }

    if (bIncludeHiddenParameters)
    {
        // handle hidden parameters here!

        // the following parameters need no updating:
        //
        // * selSkinName
    }
}


String SqueezerAudioProcessor::getParameterSkinName()
{
    // This method will be called by the host, probably on the audio
    // thread, so it's absolutely time-critical. Don't use critical
    // sections or anything GUI-related, or anything at all that may
    // block in any way!

    return pluginParameters_.getSkinName();
}


void SqueezerAudioProcessor::setParameterSkinName(
    const String &strSkinName)
{
    // This method will be called by the host, probably on the audio
    // thread, so it's absolutely time-critical. Don't use critical
    // sections or anything GUI-related, or anything at all that may
    // block in any way!

    pluginParameters_.setSkinName(strSkinName);
}


void SqueezerAudioProcessor::resetMeters()
{
    if (compressor_)
    {
        compressor_->resetMeters();
    }

    ++numberOfMeterResets_;
}


int SqueezerAudioProcessor::getNumberOfMeterResets() const
{
    return numberOfMeterResets_;
}


void SqueezerAudioProcessor::setMeterLevels(
    int nChannel,
    float gainReduction,
    float peakInput,
    float peakOutput,
    float averageInput,
    float averageOutput)
{
    if (compressor_)
    {
        compressor_->setMeterLevels(nChannel, gainReduction,
                                    peakInput, peakOutput,
                                    averageInput, averageOutput);
    }
}


float SqueezerAudioProcessor::getGainReduction(
    int nChannel)
{
    if (compressor_)
    {
        return (float) compressor_->getGainReduction(nChannel);
    }
    else
    {
        return -1.0f;
    }
}


float SqueezerAudioProcessor::getPeakMeterInputLevel(
    int nChannel)
{
    if (compressor_)
    {
        return (float) compressor_->getPeakMeterInputLevel(nChannel);
    }
    else
    {
        return -1.0f;
    }
}


float SqueezerAudioProcessor::getPeakMeterOutputLevel(
    int nChannel)
{
    if (compressor_)
    {
        return (float) compressor_->getPeakMeterOutputLevel(nChannel);
    }
    else
    {
        return -1.0f;
    }
}


float SqueezerAudioProcessor::getAverageMeterInputLevel(
    int nChannel)
{
    if (compressor_)
    {
        return (float) compressor_->getAverageMeterInputLevel(nChannel);
    }
    else
    {
        return -1.0f;
    }
}


float SqueezerAudioProcessor::getAverageMeterOutputLevel(
    int nChannel)
{
    if (compressor_)
    {
        return (float) compressor_->getAverageMeterOutputLevel(nChannel);
    }
    else
    {
        return -1.0f;
    }
}


bool SqueezerAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}


bool SqueezerAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}


double SqueezerAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}


int SqueezerAudioProcessor::getNumPrograms()
{
    return 0;
}


int SqueezerAudioProcessor::getCurrentProgram()
{
    return 0;
}


void SqueezerAudioProcessor::setCurrentProgram(
    int nIndex)
{
    ignoreUnused(nIndex);
}


const String SqueezerAudioProcessor::getProgramName(
    int nIndex)
{
    ignoreUnused(nIndex);

    return String();
}


void SqueezerAudioProcessor::changeProgramName(
    int nIndex,
    const String &newName)
{
    ignoreUnused(nIndex, newName);
}


void SqueezerAudioProcessor::prepareToPlay(
    double sampleRate,
    int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..

    Logger::outputDebugString("[Squeezer] preparing to play");

    if ((sampleRate < 44100) || (sampleRate > 192000))
    {
        Logger::outputDebugString("[Squeezer] WARNING: sample rate of " +
                                  String(sampleRate) + " Hz not supported");
        sampleRateIsValid_ = false;
        return;
    }
    else
    {
        sampleRateIsValid_ = true;
    }

    Logger::outputDebugString("[Squeezer] number of main/aux input channels:  " + String(getMainBusNumInputChannels()) + "/" + String(getTotalNumInputChannels() - getMainBusNumInputChannels()));
    Logger::outputDebugString("[Squeezer] number of main/aux output channels: " + String(getMainBusNumOutputChannels()) + "/" + String(getTotalNumOutputChannels() - getMainBusNumOutputChannels()));

    bool bBypassCompressor = pluginParameters_.getBoolean(
                                 SqueezerPluginParameters::selBypass);
    float fRmsWindowSizeMilliSeconds = pluginParameters_.getRealFloat(
                                           SqueezerPluginParameters::selRmsWindowSize);
    int nDesign = pluginParameters_.getRealInteger(
                      SqueezerPluginParameters::selDesign);
    int nCurveType = pluginParameters_.getRealInteger(
                         SqueezerPluginParameters::selCurveType);
    int nGainStage = pluginParameters_.getRealInteger(
                         SqueezerPluginParameters::selGainStage);

    float fThreshold = pluginParameters_.getRealFloat(
                           SqueezerPluginParameters::selThreshold);
    float fRatio = pluginParameters_.getRealFloat(
                       SqueezerPluginParameters::selRatio);
    float fKneeWidth = pluginParameters_.getRealFloat(
                           SqueezerPluginParameters::selKneeWidth);

    float fAttackRate = pluginParameters_.getRealFloat(
                            SqueezerPluginParameters::selAttackRate);
    int nReleaseRate = pluginParameters_.getRealInteger(
                           SqueezerPluginParameters::selReleaseRate);

    float fInputTrim = pluginParameters_.getRealFloat(
                           SqueezerPluginParameters::selInputTrim);
    bool bAutoMakeupGain = pluginParameters_.getBoolean(
                               SqueezerPluginParameters::selAutoMakeupGain);
    float fMakeupGain = pluginParameters_.getRealFloat(
                            SqueezerPluginParameters::selMakeupGain);
    int nStereoLink = pluginParameters_.getRealInteger(
                          SqueezerPluginParameters::selStereoLink);
    int nWetMix = pluginParameters_.getRealInteger(
                      SqueezerPluginParameters::selWetMix);

    bool bSidechainInput = pluginParameters_.getBoolean(
                               SqueezerPluginParameters::selSidechainInput);
    int nSidechainHPFCutoff = pluginParameters_.getRealInteger(
                                  SqueezerPluginParameters::selSidechainHPFCutoff);
    int nSidechainLPFCutoff = pluginParameters_.getRealInteger(
                                  SqueezerPluginParameters::selSidechainLPFCutoff);
    bool bSidechainListen = pluginParameters_.getBoolean(
                                SqueezerPluginParameters::selSidechainListen);

#ifdef SQUEEZER_MONO
    int numberOfChannels = 1;
#else
    int numberOfChannels = 2;
#endif

    dither_.initialise(jmax(getMainBusNumInputChannels(),
                            getMainBusNumOutputChannels()),
                       24);

    // no memory is allocated while processing
    processBuffer_.setSize(jmax(getTotalNumInputChannels(), getTotalNumOutputChannels()),
                           samplesPerBlock);
    mainInput_.setSize(numberOfChannels, samplesPerBlock);
    sideChainInput_.setSize(numberOfChannels, samplesPerBlock);

    compressor_ = std::make_unique<Compressor>(numberOfChannels, (int) sampleRate);

    compressor_->setBypass(bBypassCompressor);
    compressor_->setRmsWindowSize(fRmsWindowSizeMilliSeconds);
    compressor_->setDesign(nDesign);
    compressor_->setCurve(nCurveType);
    compressor_->setGainStage(nGainStage);

    compressor_->setThreshold(fThreshold);
    compressor_->setRatio(fRatio);
    compressor_->setKneeWidth(fKneeWidth);

    compressor_->setAttackRate(fAttackRate);
    compressor_->setReleaseRate(nReleaseRate);

    compressor_->setInputTrim(fInputTrim);
    compressor_->setAutoMakeupGain(bAutoMakeupGain);
    compressor_->setMakeupGain(fMakeupGain);
    compressor_->setStereoLink(nStereoLink);
    compressor_->setWetMix(nWetMix);

    compressor_->setSidechainInput(bSidechainInput);
    compressor_->setSidechainHPFCutoff(nSidechainHPFCutoff);
    compressor_->setSidechainLPFCutoff(nSidechainLPFCutoff);
    compressor_->setSidechainListen(bSidechainListen);
}


void SqueezerAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free
    // up any spare memory, etc.

    Logger::outputDebugString("[Squeezer] releasing resources");
    Logger::outputDebugString("");
}


void SqueezerAudioProcessor::reset()
{
    // Use this method as the place to clear any delay lines, buffers,
    // etc, as it means there's been a break in the audio's
    // continuity.
}


void SqueezerAudioProcessor::processBlock(
    AudioBuffer<float> &buffer,
    MidiBuffer &midiMessages)
{
    jassert(!isUsingDoublePrecision());
    ignoreUnused(midiMessages);

    // temporarily disable denormals
    ScopedNoDenormals noDenormals;

    int numberOfChannels = buffer.getNumChannels();
    int numberOfSamples = buffer.getNumSamples();

    // create temporary buffer
    processBuffer_.setSize(numberOfChannels, numberOfSamples, false, false, true);

    // copy input to temporary buffer and convert to double;
    // de-normalize samples
    dither_.convertToDouble(buffer, processBuffer_);

    // process input samples
    process(processBuffer_);

    // copy temporary buffer to output and dither to float
    dither_.ditherToFloat(processBuffer_, buffer);
}


void SqueezerAudioProcessor::processBlock(
    AudioBuffer<double> &buffer,
    MidiBuffer &midiMessages)
{
    jassert(isUsingDoublePrecision());
    ignoreUnused(midiMessages);

    // process input samples
    process(buffer);
}


static void copyChannels(
    const AudioBuffer<double> &source,
    AudioBuffer<double> &destination)
{
    for (int nChannel = 0; nChannel < destination.getNumChannels(); ++nChannel)
    {
        destination.copyFrom(nChannel, 0, source, nChannel, 0, destination.getNumSamples());
    }
}


void SqueezerAudioProcessor::process(
    AudioBuffer<double> &buffer)
{
    int nNumSamples = buffer.getNumSamples();

    if (!sampleRateIsValid_)
    {
        buffer.clear();
        return;
    }

    // In case we have more main outputs than inputs, we'll clear any
    // output channels that didn't contain input data, because these
    // aren't guaranteed to be empty -- they may contain garbage.

    for (int nChannel = getMainBusNumInputChannels();
            nChannel < getMainBusNumOutputChannels();
            ++nChannel)
    {
        buffer.clear(nChannel, 0, nNumSamples);
    }

    if (getMainBusNumInputChannels() < 1)
    {
        Logger::outputDebugString("[Squeezer] no input channels!");
        return;
    }

#ifdef SQUEEZER_MONO

    mainInput_.setSize(1, nNumSamples, false, false, true);
    sideChainInput_.setSize(1, nNumSamples, false, false, true);

    if (getChannelLayoutOfBus(true, 0) == AudioChannelSet::mono())
    {
        copyChannels(getBusBuffer(buffer, true, 0), mainInput_);

        if (getChannelLayoutOfBus(true, 1) == AudioChannelSet::mono())
        {
            hasSideChain_ = true;
            copyChannels(getBusBuffer(buffer, true, 1), sideChainInput_);
        }
        else
        {
            hasSideChain_ = false;
            copyChannels(getBusBuffer(buffer, true, 0), sideChainInput_);
        }
    }
    else if (getChannelLayoutOfBus(true, 0).size() == 2)
    {
        hasSideChain_ = true;
        mainInput_.copyFrom(0, 0, buffer,
                            0, 0, nNumSamples);

        sideChainInput_.copyFrom(0, 0, buffer,
                                 1, 0, nNumSamples);
    }
    else
    {
        DBG("clearing main input and side chain");

        hasSideChain_ = false;
        mainInput_.clear();
        sideChainInput_.clear();
    }

#else

    mainInput_.setSize(2, nNumSamples, false, false, true);
    sideChainInput_.setSize(2, nNumSamples, false, false, true);

    if (getChannelLayoutOfBus(true, 0) == AudioChannelSet::stereo())
    {
        copyChannels(getBusBuffer(buffer, true, 0), mainInput_);

        if (getChannelLayoutOfBus(true, 1) == AudioChannelSet::stereo())
        {
            hasSideChain_ = true;
            copyChannels(getBusBuffer(buffer, true, 1), sideChainInput_);
        }
        else
        {
            hasSideChain_ = false;
            copyChannels(getBusBuffer(buffer, true, 0), sideChainInput_);
        }
    }
    else if (getChannelLayoutOfBus(true, 0).size() == 4)
    {
        hasSideChain_ = true;
        mainInput_.copyFrom(0, 0, buffer,
                            0, 0, nNumSamples);
        mainInput_.copyFrom(1, 0, buffer,
                            1, 0, nNumSamples);

        sideChainInput_.copyFrom(0, 0, buffer,
                                 2, 0, nNumSamples);
        sideChainInput_.copyFrom(1, 0, buffer,
                                 3, 0, nNumSamples);
    }
    else
    {
        DBG("clearing main input and side chain");

        hasSideChain_ = false;
        mainInput_.clear();
        sideChainInput_.clear();
    }

#endif

    compressor_->process(mainInput_, sideChainInput_);

#ifdef SQUEEZER_MONO

    buffer.copyFrom(0, 0, mainInput_,
                    0, 0, nNumSamples);

#else

    buffer.copyFrom(0, 0, mainInput_,
                    0, 0, nNumSamples);
    buffer.copyFrom(1, 0, mainInput_,
                    1, 0, nNumSamples);

#endif
}


AudioProcessorEditor *SqueezerAudioProcessor::createEditor()
{
#if SQUEEZER_HEADLESS
    return nullptr;
#elif defined(SQUEEZER_MONO)
    return new SqueezerAudioProcessorEditor(this, &pluginParameters_, 1);
#else
    return new SqueezerAudioProcessorEditor(this, &pluginParameters_, 2);
#endif
}


bool SqueezerAudioProcessor::hasEditor() const
{
    return true;
}


void SqueezerAudioProcessor::getStateInformation(
    MemoryBlock &destData)
{
    XmlElement xmlParameters = pluginParameters_.storeAsXml();

    DBG("[Squeezer]");
    DBG("[Squeezer] storing plug-in parameters:");
    DBG("[Squeezer]");
    DBG(String("[Squeezer]   ") + xmlParameters.toString().replace(
            "\n", "\n[Squeezer]   "));

    copyXmlToBinary(xmlParameters, destData);
}


void SqueezerAudioProcessor::setStateInformation(
    const void *data,
    int sizeInBytes)
{
    std::unique_ptr<XmlElement> xmlParameters(getXmlFromBinary(data, sizeInBytes));

    DBG("[Squeezer] loading plug-in parameters:");
    DBG("[Squeezer]");
    DBG(String("[Squeezer]   ") + xmlParameters->toString().replace(
            "\n", "\n[Squeezer]   "));

    pluginParameters_.loadFromXml(xmlParameters.get());
    updateParameters(true);
}


// This creates new instances of the plug-in.
AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new SqueezerAudioProcessor();
}
