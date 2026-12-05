//
//  RNBOWrapper.hpp
//  RNBO_FMOD
//
//  Created by Jonas Füllemann on 19.01.24.
//

#ifndef RNBOWrapper_hpp
#define RNBOWrapper_hpp

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "RNBO.h"
#include "fmod.hpp"

#include "RNBOAudioCache.hpp"
#include "RNBOFMODHelpers.hpp"

#ifdef RNBO_LEGACY_PATCHER_FACTORY
namespace RNBO {
class PlatformInterface;
}
#endif

#define MAX_CHANS 12

class RNBOWrapper
{
public:
#ifdef RNBO_LEGACY_PATCHER_FACTORY
    using FactoryProviderPtr = RNBO::PatcherFactoryFunctionPtr (*)(RNBO::PlatformInterface*);
#else
    using FactoryProviderPtr = RNBO::PatcherFactoryFunctionPtr (*)();
#endif

    std::vector<std::unique_ptr<RNBO::CoreObject>> rnboObj;
    FactoryProviderPtr factoryProvider = nullptr;

    bool isInstrument = true;
    FMOD_BOOL inputsIdle = 0;
    FMOD_BOOL lastIdleState = 0;
    bool shouldGoIdle = false;
    RNBO::MillisecondTime timeStore = 0.0;
    float tailLength = 0.0f;
    int sampleRate = 48000;
    unsigned int allocatedBlockSize = 0;
    bool isPrepared = false;

    bool multiChannelExpandable = false;
    RNBO::SampleValue* planarInputBuffer = nullptr;
    RNBO::SampleValue* planarOutputBuffer = nullptr;
    size_t allocatedInputSamples = 0;
    size_t allocatedOutputSamples = 0;

    FMOD_DSP_PARAMETER_3DATTRIBUTES last3DAttributes = {};
    bool has3DAttributes = false;

    std::vector<std::shared_ptr<const DecodedAudioBuffer>> dataRefBuffers;

    ~RNBOWrapper()
    {
        CleanupBuffers();
    }

    void Init(FactoryProviderPtr provider, unsigned int initialBlockSize = 1024);
    void EnsureChannelInstances(size_t requiredChannels, uint32_t attributeBitmap);
    void EnsureProcessBuffers(size_t inputChannels, size_t outputChannels, unsigned int blockFrames);
    void PrepareInstances(int targetSampleRate, unsigned int blockFrames);
    void ResetState();
    void Reset();
    void CleanupBuffers();

    bool DecodeAudio(const void* data, size_t dataLength, char*& decodedData, size_t& decodedLengthInBytes, unsigned int& channels, unsigned int& sampleRate);
    static std::shared_ptr<const DecodedAudioBuffer> GetOrDecodeAudio(const void* data, size_t dataLength);
    static void RegisterPluginSystem();
    static void DeregisterPluginSystem();

    void SetExternalData(size_t dataRefIndex, const std::shared_ptr<const DecodedAudioBuffer>& audioBuffer);
    void SetExternalData(size_t dataRefIndex, char* data, size_t sizeInBytes, unsigned int channels, unsigned int sampleRate);
    void Update3DAttributes(const FMOD_DSP_PARAMETER_3DATTRIBUTES* attributes, uint32_t attributeBitmap);

private:
    std::unique_ptr<RNBO::CoreObject> CreateCoreObject();
};

#endif /* RNBOWrapper_hpp */
