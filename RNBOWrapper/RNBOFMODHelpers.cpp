//
//  RNBOFMODHelpers.cpp
//  RNBO_FMOD
//

#include "RNBOFMODHelpers.hpp"

#ifdef RNBO_SIMPLEENGINE
#include "src/RNBO_EngineCore.h"
#endif

#include <cmath>
#include <cstring>

namespace {

inline void SendVector3Message(RNBO::CoreObject* obj, RNBO::MessageTag tag, const FMOD_VECTOR& vec)
{
    auto payload = RNBO::make_unique<RNBO::list>(
        static_cast<RNBO::number>(vec.x),
        static_cast<RNBO::number>(vec.y),
        static_cast<RNBO::number>(vec.z));
    obj->sendMessage(tag, std::move(payload), RNBO::TAG(""));
}

#ifdef RNBO_SIMPLEENGINE
struct SimpleEngineAccessor : public RNBO::CoreObject
{
    static RNBO::EngineCore* GetEngine(RNBO::CoreObject& obj)
    {
        auto memberPtr = &SimpleEngineAccessor::_engine;
        return (obj.*memberPtr).get();
    }

    static const RNBO::EngineCore* GetEngine(const RNBO::CoreObject& obj)
    {
        auto memberPtr = &SimpleEngineAccessor::_engine;
        return (obj.*memberPtr).get();
    }
};

RNBO::DataRefIndex FindNthExternalDataRef(RNBO::PatcherInterface& patcher, size_t externalIndex, RNBO::DataRef** outDataRef)
{
    const RNBO::DataRefIndex totalRefs = patcher.getNumDataRefs();
    size_t currentExternalIndex = 0;
    for (RNBO::DataRefIndex internalIndex = 0; internalIndex < totalRefs; ++internalIndex) {
        RNBO::DataRef* ref = patcher.getDataRef(internalIndex);
        if (ref && !ref->isInternal() && ref->getName()) {
            if (currentExternalIndex == externalIndex) {
                if (outDataRef) {
                    *outDataRef = ref;
                }
                return internalIndex;
            }
            ++currentExternalIndex;
        }
    }
    if (outDataRef) {
        *outDataRef = nullptr;
    }
    return -1;
}
#endif

} // namespace

namespace RNBOFMODHelpers
{
    bool CheckRNBOTag(const RNBO::CoreObject& obj, const char* tag)
    {
        return std::strcmp(obj.resolveTag(RNBO::TAG(tag)), tag) == 0;
    }

    uint32_t GetRNBOSystemAttributeBitmap(const RNBO::CoreObject& obj)
    {
        uint32_t bitmap = 0;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("rel_pos")), "rel_pos") == 0)
            bitmap |= RNBOAttribute_RelPos;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("rel_vel")), "rel_vel") == 0)
            bitmap |= RNBOAttribute_RelVel;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("rel_forw")), "rel_forw") == 0)
            bitmap |= RNBOAttribute_RelForw;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("rel_up")), "rel_up") == 0)
            bitmap |= RNBOAttribute_RelUp;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("abs_pos")), "abs_pos") == 0)
            bitmap |= RNBOAttribute_AbsPos;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("abs_vel")), "abs_vel") == 0)
            bitmap |= RNBOAttribute_AbsVel;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("abs_forw")), "abs_forw") == 0)
            bitmap |= RNBOAttribute_AbsForw;
        if (std::strcmp(obj.resolveTag(RNBO::TAG("abs_up")), "abs_up") == 0)
            bitmap |= RNBOAttribute_AbsUp;
        return bitmap;
    }

    bool CheckAnyRNBOSystemTag(const RNBO::CoreObject& obj)
    {
        return GetRNBOSystemAttributeBitmap(obj) != 0;
    }

    void DispatchRNBOMessagesFiltered(RNBO::CoreObject* obj, const FMOD_DSP_PARAMETER_3DATTRIBUTES* attributes, uint32_t changedMask)
    {
        if (changedMask & RNBOAttribute_RelPos)
            SendVector3Message(obj, RNBO::TAG("rel_pos"), attributes->relative.position);
        if (changedMask & RNBOAttribute_RelVel)
            SendVector3Message(obj, RNBO::TAG("rel_vel"), attributes->relative.velocity);
        if (changedMask & RNBOAttribute_RelForw)
            SendVector3Message(obj, RNBO::TAG("rel_forw"), attributes->relative.forward);
        if (changedMask & RNBOAttribute_RelUp)
            SendVector3Message(obj, RNBO::TAG("rel_up"), attributes->relative.up);
        if (changedMask & RNBOAttribute_AbsPos)
            SendVector3Message(obj, RNBO::TAG("abs_pos"), attributes->absolute.position);
        if (changedMask & RNBOAttribute_AbsVel)
            SendVector3Message(obj, RNBO::TAG("abs_vel"), attributes->absolute.velocity);
        if (changedMask & RNBOAttribute_AbsForw)
            SendVector3Message(obj, RNBO::TAG("abs_forw"), attributes->absolute.forward);
        if (changedMask & RNBOAttribute_AbsUp)
            SendVector3Message(obj, RNBO::TAG("abs_up"), attributes->absolute.up);
    }

    void DispatchRNBOMessages(RNBO::CoreObject* obj, void* rawData)
    {
        const auto* attributes = static_cast<const FMOD_DSP_PARAMETER_3DATTRIBUTES*>(rawData);
        const uint32_t bitmap = GetRNBOSystemAttributeBitmap(*obj);
        DispatchRNBOMessagesFiltered(obj, attributes, bitmap);
    }

    size_t GetNumExternalDataRefs(const RNBO::CoreObject& obj)
    {
#ifdef RNBO_SIMPLEENGINE
        const RNBO::EngineCore* engine = SimpleEngineAccessor::GetEngine(obj);
        if (!engine) {
            return 0;
        }
        RNBO::PatcherInterface& patcher = engine->getPatcher();
        const RNBO::DataRefIndex totalRefs = patcher.getNumDataRefs();
        size_t externalCount = 0;
        for (RNBO::DataRefIndex index = 0; index < totalRefs; ++index) {
            RNBO::DataRef* ref = patcher.getDataRef(index);
            if (ref && !ref->isInternal() && ref->getName()) {
                ++externalCount;
            }
        }
        return externalCount;
#else
        return static_cast<size_t>(obj.getNumExternalDataRefs());
#endif
    }

    const char* GetExternalDataId(const RNBO::CoreObject& obj, size_t externalIndex)
    {
#ifdef RNBO_SIMPLEENGINE
        const RNBO::EngineCore* engine = SimpleEngineAccessor::GetEngine(obj);
        if (!engine) {
            return nullptr;
        }
        RNBO::DataRef* ref = nullptr;
        FindNthExternalDataRef(engine->getPatcher(), externalIndex, &ref);
        return ref ? ref->getName() : nullptr;
#else
        return obj.getExternalDataId(static_cast<RNBO::ExternalDataIndex>(externalIndex));
#endif
    }

    void BindExternalDataToObject(RNBO::CoreObject& obj, size_t externalIndex, const char* dataRefId, char* data, size_t sizeInBytes, unsigned int channels, unsigned int sampleRate)
    {
        RNBO::Float32AudioBuffer bufferType(channels, static_cast<RNBO::number>(sampleRate));
#ifdef RNBO_SIMPLEENGINE
        (void)dataRefId;
        RNBO::EngineCore* engine = SimpleEngineAccessor::GetEngine(obj);
        if (!engine) {
            return;
        }
        RNBO::DataRef* ref = nullptr;
        const RNBO::DataRefIndex internalIndex = FindNthExternalDataRef(engine->getPatcher(), externalIndex, &ref);
        if (ref && internalIndex >= 0 && ref->getType().matches(bufferType)) {
            ref->setData(data, sizeInBytes);
            ref->setType(bufferType);
            engine->sendDataRefUpdated(internalIndex);
        }
#else
        (void)externalIndex;
        obj.setExternalData(dataRefId, data, sizeInBytes, bufferType, nullptr);
#endif
    }

    FMOD_SPEAKERMODE GetSpeakermode(const RNBO::Index& channels)
    {
        switch (channels)
        {
            case 1:
                return FMOD_SPEAKERMODE_MONO;
            case 2:
                return FMOD_SPEAKERMODE_STEREO;
            case 4:
                return FMOD_SPEAKERMODE_QUAD;
            case 5:
                return FMOD_SPEAKERMODE_SURROUND;
            case 6:
                return FMOD_SPEAKERMODE_5POINT1;
            case 8:
                return FMOD_SPEAKERMODE_7POINT1;
            case 12:
                return FMOD_SPEAKERMODE_7POINT1POINT4;
            default:
                return FMOD_SPEAKERMODE_DEFAULT;
        }
    }

    bool CheckIfOutputQuiet(const float* outarray, size_t buffsize, size_t numchans)
    {
        const size_t sampleCount = buffsize * numchans;
        float maxAmplitude = 0.0f;
        for (size_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex) {
            const float amplitude = std::fabs(outarray[sampleIndex]);
            if (amplitude > maxAmplitude) {
                maxAmplitude = amplitude;
            }
        }
        return !(maxAmplitude > 1e-9f);
    }

    void DeinterleaveToPlanar(const float* RNBO_FMOD_RESTRICT interleavedInput, RNBO::SampleValue* RNBO_FMOD_RESTRICT planarOutput, size_t inputStrideChannels, size_t channelsToCopy, unsigned int frameCount)
    {
        if (inputStrideChannels == 2 && channelsToCopy == 2) {
            RNBO::SampleValue* RNBO_FMOD_RESTRICT leftChannel = planarOutput;
            RNBO::SampleValue* RNBO_FMOD_RESTRICT rightChannel = planarOutput + frameCount;
            for (unsigned int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
                leftChannel[frameIndex] = static_cast<RNBO::SampleValue>(interleavedInput[frameIndex * 2]);
                rightChannel[frameIndex] = static_cast<RNBO::SampleValue>(interleavedInput[frameIndex * 2 + 1]);
            }
            return;
        }

        for (unsigned int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            const float* frameInput = interleavedInput + static_cast<size_t>(frameIndex) * inputStrideChannels;
            for (size_t channelIndex = 0; channelIndex < channelsToCopy; ++channelIndex) {
                planarOutput[channelIndex * frameCount + frameIndex] = static_cast<RNBO::SampleValue>(frameInput[channelIndex]);
            }
        }
    }

    void InterleaveFromPlanar(const RNBO::SampleValue* RNBO_FMOD_RESTRICT planarInput, float* RNBO_FMOD_RESTRICT interleavedOutput, size_t processedChannels, size_t outputStrideChannels, unsigned int frameCount)
    {
        if (outputStrideChannels == 2 && processedChannels == 2) {
            const RNBO::SampleValue* RNBO_FMOD_RESTRICT leftChannel = planarInput;
            const RNBO::SampleValue* RNBO_FMOD_RESTRICT rightChannel = planarInput + frameCount;
            for (unsigned int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
                interleavedOutput[frameIndex * 2] = static_cast<float>(leftChannel[frameIndex]);
                interleavedOutput[frameIndex * 2 + 1] = static_cast<float>(rightChannel[frameIndex]);
            }
            return;
        }

        for (unsigned int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            float* frameOutput = interleavedOutput + static_cast<size_t>(frameIndex) * outputStrideChannels;
            for (size_t channelIndex = 0; channelIndex < processedChannels; ++channelIndex) {
                frameOutput[channelIndex] = static_cast<float>(planarInput[channelIndex * frameCount + frameIndex]);
            }
            for (size_t channelIndex = processedChannels; channelIndex < outputStrideChannels; ++channelIndex) {
                frameOutput[channelIndex] = 0.0f;
            }
        }
    }
}
