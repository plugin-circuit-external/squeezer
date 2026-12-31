/* ----------------------------------------------------------------------------

   FrutJUCE
   ========
   Common classes for use with the JUCE library

   Copyright (c) 2010-2020 Martin Zuther (http://www.mzuther.de/)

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

namespace frut
{
namespace dsp
{

Dither::Dither() :
    antiDenormalFloat_(FLT_MIN),
    antiDenormalDouble_(DBL_MIN)
{
    numberOfChannels_ = -1;
    isInitialized_ = false;
}


void Dither::initialise(
    const int numberOfChannels,
    const int numberOfBits,
    const double noiseShaping)
{
    jassert(numberOfChannels >= 1);
    jassert(numberOfBits <= 24);

    numberOfChannels_ = numberOfChannels;

    errorFeedback_.clear();

    for (int currentChannel = 0; currentChannel < numberOfChannels_; ++currentChannel)
    {
        errorFeedback_.add(squeezer::ErrorFeedback(numberOfBits, noiseShaping));
    }

    isInitialized_ = true;
}



void Dither::convertToDouble(
    const AudioBuffer<float> &sourceBufferFloat,
    AudioBuffer<double> &destinationBufferDouble)
{
    int numberOfChannels = sourceBufferFloat.getNumChannels();
    int numberOfSamples = sourceBufferFloat.getNumSamples();

    jassert(destinationBufferDouble.getNumChannels() == numberOfChannels);
    jassert(numberOfChannels <= numberOfChannels_);

    jassert(destinationBufferDouble.getNumSamples() == numberOfSamples);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            float sourceValueFloat = sourceBufferFloat.getSample(
                                         currentChannel, currentSample);

            // convert sample
            double destinationValueDouble = static_cast<double>(
                                                sourceValueFloat);

            // store sample
            destinationBufferDouble.setSample(
                currentChannel, currentSample, destinationValueDouble);
        }
    }
}


void Dither::truncateToFloat(
    const AudioBuffer<double> &sourceBufferDouble,
    AudioBuffer<float> &destinationBufferFloat)
{
    int numberOfChannels = sourceBufferDouble.getNumChannels();
    int numberOfSamples = sourceBufferDouble.getNumSamples();

    jassert(destinationBufferFloat.getNumChannels() == numberOfChannels);
    jassert(numberOfChannels <= numberOfChannels_);

    jassert(destinationBufferFloat.getNumSamples() == numberOfSamples);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            double sourceValueDouble = sourceBufferDouble.getSample(
                                           currentChannel, currentSample);

            // truncate sample
            float destinationValueFloat = static_cast<float>(
                                              sourceValueDouble);

            // store sample
            destinationBufferFloat.setSample(
                currentChannel, currentSample, destinationValueFloat);
        }
    }
}


void Dither::denormalize(
    AudioBuffer<float> &buffer)
{
    int numberOfChannels = buffer.getNumChannels();
    int numberOfSamples = buffer.getNumSamples();

    jassert(numberOfChannels <= numberOfChannels_);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            float sampleValue = buffer.getSample(
                                    currentChannel, currentSample);

            // de-normalise sample
            sampleValue += antiDenormalFloat_;

            // store sample
            buffer.setSample(
                currentChannel, currentSample, sampleValue);
        }
    }
}


void Dither::denormalize(
    AudioBuffer<double> &buffer)
{
    int numberOfChannels = buffer.getNumChannels();
    int numberOfSamples = buffer.getNumSamples();

    jassert(numberOfChannels <= numberOfChannels_);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            double sampleValue = buffer.getSample(
                                     currentChannel, currentSample);

            // de-normalise sample
            sampleValue += antiDenormalDouble_;

            // store sample
            buffer.setSample(
                currentChannel, currentSample, sampleValue);
        }
    }
}


void Dither::denormalizeToDouble(
    const AudioBuffer<float> &sourceBufferFloat,
    AudioBuffer<double> &destinationBufferDouble)
{
    int numberOfChannels = sourceBufferFloat.getNumChannels();
    int numberOfSamples = sourceBufferFloat.getNumSamples();

    jassert(destinationBufferDouble.getNumChannels() == numberOfChannels);
    jassert(numberOfChannels <= numberOfChannels_);

    jassert(destinationBufferDouble.getNumSamples() == numberOfSamples);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            float sourceValueFloat = sourceBufferFloat.getSample(
                                         currentChannel, currentSample);

            // convert sample
            double destinationValueDouble = static_cast<double>(
                                                sourceValueFloat);

            // de-normalise sample
            destinationValueDouble += antiDenormalDouble_;

            // store sample
            destinationBufferDouble.setSample(
                currentChannel, currentSample, destinationValueDouble);
        }
    }
}


float Dither::ditherSample(
    const int currentChannel,
    const double &sourceValueDouble)
{
    jassert(isInitialized_);

    return errorFeedback_.getReference(currentChannel).process(sourceValueDouble, rand());
}


void Dither::ditherToFloat(
    const AudioBuffer<double> &sourceBufferDouble,
    AudioBuffer<float> &destinationBufferFloat)
{
    int numberOfChannels = sourceBufferDouble.getNumChannels();
    int numberOfSamples = sourceBufferDouble.getNumSamples();

    jassert(destinationBufferFloat.getNumChannels() == numberOfChannels);
    jassert(numberOfChannels <= numberOfChannels_);

    jassert(destinationBufferFloat.getNumSamples() == numberOfSamples);

    for (int currentChannel = 0; currentChannel < numberOfChannels; ++currentChannel)
    {
        for (int currentSample = 0; currentSample < numberOfSamples; ++currentSample)
        {
            // load sample
            double sourceValueDouble = sourceBufferDouble.getSample(
                                           currentChannel, currentSample);

            // dither sample
            float destinationValueFloat = ditherSample(currentChannel,
                                          sourceValueDouble);

            // store sample
            destinationBufferFloat.setSample(
                currentChannel, currentSample, destinationValueFloat);
        }
    }
}

}
}
