//
//  RNBOAudioCache.hpp
//  RNBO_FMOD
//

#ifndef RNBOAudioCache_hpp
#define RNBOAudioCache_hpp

#include <cstddef>
#include <memory>

struct DecodedAudioBuffer
{
    float* samples = nullptr;
    void (*releaseSamples)(float*) = nullptr;
    size_t sizeInBytes = 0;
    unsigned int channels = 0;
    unsigned int sampleRate = 0;

    DecodedAudioBuffer() = default;
    DecodedAudioBuffer(const DecodedAudioBuffer&) = delete;
    DecodedAudioBuffer& operator=(const DecodedAudioBuffer&) = delete;

    ~DecodedAudioBuffer()
    {
        if (samples && releaseSamples) {
            releaseSamples(samples);
        }
    }
};

namespace RNBOAudioCache {

std::shared_ptr<const DecodedAudioBuffer> GetOrDecode(const void* data, size_t dataLength);
bool DecodeCopy(const void* data, size_t dataLength, char*& decodedData, size_t& decodedLengthInBytes, unsigned int& channels, unsigned int& sampleRate);
std::shared_ptr<const DecodedAudioBuffer> WrapOwnedArray(float* samples, size_t sizeInBytes, unsigned int channels, unsigned int sampleRate);

void RegisterPluginSystem();
void DeregisterPluginSystem();

}

#endif /* RNBOAudioCache_hpp */
