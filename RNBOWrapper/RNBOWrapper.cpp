//
//  RNBOWrapper.cpp
//  RNBO_FMOD
//
//  Created by Jonas Füllemann on 19.01.24.
//

#include "RNBOWrapper.hpp"

#include <algorithm>

namespace {

inline bool VectorChanged(const FMOD_VECTOR& previous, const FMOD_VECTOR& current)
{
    return previous.x != current.x || previous.y != current.y || previous.z != current.z;
}

} // namespace

std::unique_ptr<RNBO::CoreObject> RNBOWrapper::CreateCoreObject()
{
#ifdef RNBO_LEGACY_PATCHER_FACTORY
    auto patcherInterface = factoryProvider(RNBO::Platform::get())();
#else
    auto patcherInterface = factoryProvider()();
#endif
    return std::unique_ptr<RNBO::CoreObject>(
        new RNBO::CoreObject(RNBO::UniquePtr<RNBO::PatcherInterface>(patcherInterface)));
}

void RNBOWrapper::Init(FactoryProviderPtr provider, unsigned int initialBlockSize)
{
    factoryProvider = provider;
    if (!factoryProvider) {
        return;
    }

    const unsigned int startBlockSize = initialBlockSize > 0 ? initialBlockSize : 1024u;
    rnboObj.reserve(multiChannelExpandable ? 2 : 1);
    rnboObj.push_back(CreateCoreObject());

    PrepareInstances(sampleRate, startBlockSize);

    const size_t numDataRefs = RNBOFMODHelpers::GetNumExternalDataRefs(*rnboObj[0]);
    dataRefBuffers.resize(numDataRefs);

    if (multiChannelExpandable) {
        EnsureProcessBuffers(2, 2, startBlockSize);
    } else {
        const size_t inputChannels = static_cast<size_t>(rnboObj[0]->getNumInputChannels());
        const size_t outputChannels = static_cast<size_t>(rnboObj[0]->getNumOutputChannels());
        EnsureProcessBuffers(inputChannels, outputChannels, startBlockSize);
    }
}

void RNBOWrapper::EnsureChannelInstances(size_t requiredChannels, uint32_t attributeBitmap)
{
    if (!multiChannelExpandable || !factoryProvider) {
        return;
    }

    const size_t targetInstances = std::min<size_t>(requiredChannels, MAX_CHANS);
    if (rnboObj.size() >= targetInstances || rnboObj.empty()) {
        return;
    }

    rnboObj.reserve(targetInstances);
    RNBO::CoreObject& primaryObj = *rnboObj[0];
    const RNBO::ParameterIndex parameterCount = primaryObj.getNumParameters();
    const unsigned int blockFrames = allocatedBlockSize > 0 ? allocatedBlockSize : 1024u;

    while (rnboObj.size() < targetInstances) {
        std::unique_ptr<RNBO::CoreObject> channelObj = CreateCoreObject();
        while (!channelObj->prepareToProcess(sampleRate, blockFrames)) {}

        for (RNBO::ParameterIndex paramIndex = 0; paramIndex < parameterCount; ++paramIndex) {
            channelObj->setParameterValue(paramIndex, primaryObj.getParameterValue(paramIndex));
        }

        for (size_t dataRefIndex = 0; dataRefIndex < dataRefBuffers.size(); ++dataRefIndex) {
            const auto& audioBuffer = dataRefBuffers[dataRefIndex];
            if (audioBuffer && audioBuffer->samples) {
                const char* dataRefId = RNBOFMODHelpers::GetExternalDataId(primaryObj, dataRefIndex);
                if (dataRefId) {
                    RNBOFMODHelpers::BindExternalDataToObject(
                        *channelObj,
                        dataRefIndex,
                        dataRefId,
                        reinterpret_cast<char*>(audioBuffer->samples),
                        audioBuffer->sizeInBytes,
                        audioBuffer->channels,
                        audioBuffer->sampleRate);
                }
            }
        }

        if (has3DAttributes && attributeBitmap != 0) {
            RNBOFMODHelpers::DispatchRNBOMessagesFiltered(channelObj.get(), &last3DAttributes, attributeBitmap);
        }

        rnboObj.push_back(std::move(channelObj));
    }
}

void RNBOWrapper::EnsureProcessBuffers(size_t inputChannels, size_t outputChannels, unsigned int blockFrames)
{
    const bool needsPlanarInput = inputChannels > 1 || (inputChannels == 1 && sizeof(RNBO::SampleValue) != sizeof(float));
    const bool needsPlanarOutput = outputChannels > 1 || (outputChannels == 1 && sizeof(RNBO::SampleValue) != sizeof(float));

    if (needsPlanarInput) {
        const size_t requiredInputSamples = inputChannels * static_cast<size_t>(blockFrames);
        if (requiredInputSamples > allocatedInputSamples) {
            delete[] planarInputBuffer;
            planarInputBuffer = new RNBO::SampleValue[requiredInputSamples];
            allocatedInputSamples = requiredInputSamples;
        }
    }

    if (needsPlanarOutput) {
        const size_t requiredOutputSamples = outputChannels * static_cast<size_t>(blockFrames);
        if (requiredOutputSamples > allocatedOutputSamples) {
            delete[] planarOutputBuffer;
            planarOutputBuffer = new RNBO::SampleValue[requiredOutputSamples];
            allocatedOutputSamples = requiredOutputSamples;
        }
    }
}

void RNBOWrapper::PrepareInstances(int targetSampleRate, unsigned int blockFrames)
{
    if (isPrepared && targetSampleRate == sampleRate && blockFrames <= allocatedBlockSize) {
        return;
    }

    sampleRate = targetSampleRate;
    if (blockFrames > allocatedBlockSize) {
        allocatedBlockSize = blockFrames;
    }

    for (size_t index = 0; index < rnboObj.size(); ++index) {
        while (!rnboObj[index]->prepareToProcess(sampleRate, allocatedBlockSize)) {}
    }

    isPrepared = true;
}

void RNBOWrapper::CleanupBuffers()
{
    delete[] planarInputBuffer;
    planarInputBuffer = nullptr;
    allocatedInputSamples = 0;

    delete[] planarOutputBuffer;
    planarOutputBuffer = nullptr;
    allocatedOutputSamples = 0;

    dataRefBuffers.clear();
}

void RNBOWrapper::ResetState()
{
    shouldGoIdle = false;
    inputsIdle = 0;
    lastIdleState = 0;
    timeStore = rnboObj.empty() ? 0.0 : rnboObj[0]->getCurrentTime();
}

void RNBOWrapper::Reset()
{
    shouldGoIdle = false;
    inputsIdle = 0;
    lastIdleState = 0;
    timeStore = 0.0;
    allocatedBlockSize = 0;
    isPrepared = false;
    has3DAttributes = false;

    rnboObj.clear();
    CleanupBuffers();
}

bool RNBOWrapper::DecodeAudio(const void* data, size_t dataLength, char*& decodedData, size_t& decodedLengthInBytes, unsigned int& channels, unsigned int& sampleRateOut)
{
    return RNBOAudioCache::DecodeCopy(data, dataLength, decodedData, decodedLengthInBytes, channels, sampleRateOut);
}

std::shared_ptr<const DecodedAudioBuffer> RNBOWrapper::GetOrDecodeAudio(const void* data, size_t dataLength)
{
    return RNBOAudioCache::GetOrDecode(data, dataLength);
}

void RNBOWrapper::RegisterPluginSystem()
{
    RNBOAudioCache::RegisterPluginSystem();
}

void RNBOWrapper::DeregisterPluginSystem()
{
    RNBOAudioCache::DeregisterPluginSystem();
}

void RNBOWrapper::SetExternalData(size_t dataRefIndex, const std::shared_ptr<const DecodedAudioBuffer>& audioBuffer)
{
    if (!audioBuffer || !audioBuffer->samples || rnboObj.empty()) {
        return;
    }

    if (dataRefIndex >= dataRefBuffers.size()) {
        dataRefBuffers.resize(dataRefIndex + 1);
    }
    dataRefBuffers[dataRefIndex] = audioBuffer;

    const char* dataRefId = RNBOFMODHelpers::GetExternalDataId(*rnboObj[0], dataRefIndex);
    if (!dataRefId) {
        return;
    }

    for (size_t instanceIndex = 0; instanceIndex < rnboObj.size(); ++instanceIndex) {
        RNBOFMODHelpers::BindExternalDataToObject(
            *rnboObj[instanceIndex],
            dataRefIndex,
            dataRefId,
            reinterpret_cast<char*>(audioBuffer->samples),
            audioBuffer->sizeInBytes,
            audioBuffer->channels,
            audioBuffer->sampleRate);
    }
}

void RNBOWrapper::SetExternalData(size_t dataRefIndex, char* data, size_t sizeInBytes, unsigned int channels, unsigned int sampleRateIn)
{
    auto ownedBuffer = RNBOAudioCache::WrapOwnedArray(
        reinterpret_cast<float*>(data),
        sizeInBytes,
        channels,
        sampleRateIn);
    SetExternalData(dataRefIndex, ownedBuffer);
}

void RNBOWrapper::Update3DAttributes(const FMOD_DSP_PARAMETER_3DATTRIBUTES* attributes, uint32_t attributeBitmap)
{
    if (!attributes || attributeBitmap == 0 || rnboObj.empty()) {
        return;
    }

    uint32_t changedMask = 0;
    if (!has3DAttributes) {
        changedMask = attributeBitmap;
    } else {
        if ((attributeBitmap & RNBOAttribute_RelPos) && VectorChanged(last3DAttributes.relative.position, attributes->relative.position))
            changedMask |= RNBOAttribute_RelPos;
        if ((attributeBitmap & RNBOAttribute_RelVel) && VectorChanged(last3DAttributes.relative.velocity, attributes->relative.velocity))
            changedMask |= RNBOAttribute_RelVel;
        if ((attributeBitmap & RNBOAttribute_RelForw) && VectorChanged(last3DAttributes.relative.forward, attributes->relative.forward))
            changedMask |= RNBOAttribute_RelForw;
        if ((attributeBitmap & RNBOAttribute_RelUp) && VectorChanged(last3DAttributes.relative.up, attributes->relative.up))
            changedMask |= RNBOAttribute_RelUp;
        if ((attributeBitmap & RNBOAttribute_AbsPos) && VectorChanged(last3DAttributes.absolute.position, attributes->absolute.position))
            changedMask |= RNBOAttribute_AbsPos;
        if ((attributeBitmap & RNBOAttribute_AbsVel) && VectorChanged(last3DAttributes.absolute.velocity, attributes->absolute.velocity))
            changedMask |= RNBOAttribute_AbsVel;
        if ((attributeBitmap & RNBOAttribute_AbsForw) && VectorChanged(last3DAttributes.absolute.forward, attributes->absolute.forward))
            changedMask |= RNBOAttribute_AbsForw;
        if ((attributeBitmap & RNBOAttribute_AbsUp) && VectorChanged(last3DAttributes.absolute.up, attributes->absolute.up))
            changedMask |= RNBOAttribute_AbsUp;
    }

    last3DAttributes = *attributes;
    has3DAttributes = true;

    if (changedMask == 0) {
        return;
    }

    if (multiChannelExpandable) {
        for (size_t instanceIndex = 0; instanceIndex < rnboObj.size(); ++instanceIndex) {
            RNBOFMODHelpers::DispatchRNBOMessagesFiltered(rnboObj[instanceIndex].get(), attributes, changedMask);
        }
    } else {
        RNBOFMODHelpers::DispatchRNBOMessagesFiltered(rnboObj[0].get(), attributes, changedMask);
    }
}
