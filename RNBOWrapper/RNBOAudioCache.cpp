//
//  RNBOAudioCache.cpp
//  RNBO_FMOD
//

#ifndef DR_WAV_NO_STDIO
#define DR_WAV_NO_STDIO
#endif
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"

#ifndef DR_MP3_NO_STDIO
#define DR_MP3_NO_STDIO
#endif
#ifndef DR_MP3_FLOAT_OUTPUT
#define DR_MP3_FLOAT_OUTPUT
#endif
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

#include "RNBOAudioCache.hpp"

#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace {

void FreeDrWavSamples(float* samples)
{
    drwav_free(samples, nullptr);
}

void FreeDrMp3Samples(float* samples)
{
    drmp3_free(samples, nullptr);
}

void FreeNewArraySamples(float* samples)
{
    delete[] samples;
}

struct AudioCacheKey
{
    size_t byteLength = 0;
    uint64_t hashLow = 0;
    uint64_t hashHigh = 0;

    bool operator==(const AudioCacheKey& other) const
    {
        return byteLength == other.byteLength &&
               hashLow == other.hashLow &&
               hashHigh == other.hashHigh;
    }
};

struct AudioCacheKeyHasher
{
    size_t operator()(const AudioCacheKey& key) const
    {
        return static_cast<size_t>(key.hashLow ^ (key.hashHigh * 0x9e3779b97f4a7c15ULL));
    }
};

inline uint64_t MixHash64(uint64_t value)
{
    value ^= value >> 30;
    value *= 0xbf58476d1ce4e5b9ULL;
    value ^= value >> 27;
    value *= 0x94d049bb133111ebULL;
    value ^= value >> 31;
    return value;
}

AudioCacheKey ComputeAudioCacheKey(const void* data, size_t dataLength)
{
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    uint64_t stateLow = 0xcbf29ce484222325ULL ^ static_cast<uint64_t>(dataLength);
    uint64_t stateHigh = 0x84222325cbf29ce4ULL + static_cast<uint64_t>(dataLength) * 0x9e3779b97f4a7c15ULL;

    size_t offset = 0;
    while (offset + sizeof(uint64_t) <= dataLength) {
        uint64_t word = 0;
        std::memcpy(&word, bytes + offset, sizeof(uint64_t));
        stateLow = MixHash64(stateLow ^ word);
        stateHigh = MixHash64(stateHigh + word + 0x9e3779b97f4a7c15ULL);
        offset += sizeof(uint64_t);
    }

    if (offset < dataLength) {
        uint64_t tailWord = 0;
        std::memcpy(&tailWord, bytes + offset, dataLength - offset);
        stateLow = MixHash64(stateLow ^ tailWord);
        stateHigh = MixHash64(stateHigh ^ (tailWord * 0x517cc1b727220a95ULL));
    }

    AudioCacheKey key;
    key.byteLength = dataLength;
    key.hashLow = stateLow;
    key.hashHigh = stateHigh;
    return key;
}

struct GlobalAudioCache
{
    std::mutex mutex;
    std::unordered_map<AudioCacheKey, std::shared_ptr<const DecodedAudioBuffer>, AudioCacheKeyHasher> entries;
    size_t activePluginSystems = 0;
};

GlobalAudioCache& GetGlobalAudioCache()
{
    static GlobalAudioCache cache;
    return cache;
}

std::shared_ptr<DecodedAudioBuffer> DecodeAudioFromMemory(const void* data, size_t dataLength)
{
    if (!data || dataLength == 0) {
        return nullptr;
    }

    unsigned int wavChannels = 0;
    unsigned int wavSampleRate = 0;
    drwav_uint64 wavFrameCount = 0;
    float* wavSamples = drwav_open_memory_and_read_pcm_frames_f32(
        data, dataLength, &wavChannels, &wavSampleRate, &wavFrameCount, nullptr);
    if (wavSamples) {
        const size_t totalSampleCount = static_cast<size_t>(wavFrameCount) * static_cast<size_t>(wavChannels);
        if (totalSampleCount == 0) {
            drwav_free(wavSamples, nullptr);
            return nullptr;
        }
        auto buffer = std::make_shared<DecodedAudioBuffer>();
        buffer->samples = wavSamples;
        buffer->releaseSamples = &FreeDrWavSamples;
        buffer->sizeInBytes = totalSampleCount * sizeof(float);
        buffer->channels = wavChannels;
        buffer->sampleRate = wavSampleRate;
        return buffer;
    }

    drmp3_config mp3Config = {0, 0};
    drmp3_uint64 mp3FrameCount = 0;
    float* mp3Samples = drmp3_open_memory_and_read_pcm_frames_f32(
        data, dataLength, &mp3Config, &mp3FrameCount, nullptr);
    if (mp3Samples) {
        const size_t totalSampleCount = static_cast<size_t>(mp3FrameCount) * static_cast<size_t>(mp3Config.channels);
        if (totalSampleCount == 0) {
            drmp3_free(mp3Samples, nullptr);
            return nullptr;
        }
        auto buffer = std::make_shared<DecodedAudioBuffer>();
        buffer->samples = mp3Samples;
        buffer->releaseSamples = &FreeDrMp3Samples;
        buffer->sizeInBytes = totalSampleCount * sizeof(float);
        buffer->channels = mp3Config.channels;
        buffer->sampleRate = mp3Config.sampleRate;
        return buffer;
    }

    return nullptr;
}

} // namespace

namespace RNBOAudioCache {

std::shared_ptr<const DecodedAudioBuffer> GetOrDecode(const void* data, size_t dataLength)
{
    if (!data || dataLength == 0) {
        return nullptr;
    }

    const AudioCacheKey cacheKey = ComputeAudioCacheKey(data, dataLength);
    GlobalAudioCache& cache = GetGlobalAudioCache();

    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        auto found = cache.entries.find(cacheKey);
        if (found != cache.entries.end()) {
            return found->second;
        }
    }

    std::shared_ptr<DecodedAudioBuffer> decoded = DecodeAudioFromMemory(data, dataLength);
    if (!decoded) {
        return nullptr;
    }

    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        auto inserted = cache.entries.emplace(cacheKey, decoded);
        return inserted.first->second;
    }
}

bool DecodeCopy(const void* data, size_t dataLength, char*& decodedData, size_t& decodedLengthInBytes, unsigned int& channels, unsigned int& sampleRateOut)
{
    std::shared_ptr<DecodedAudioBuffer> decoded = DecodeAudioFromMemory(data, dataLength);
    if (!decoded || !decoded->samples || decoded->sizeInBytes == 0) {
        return false;
    }

    const size_t sampleCount = decoded->sizeInBytes / sizeof(float);
    float* callerBuffer = new float[sampleCount];
    std::memcpy(callerBuffer, decoded->samples, decoded->sizeInBytes);

    decodedData = reinterpret_cast<char*>(callerBuffer);
    decodedLengthInBytes = decoded->sizeInBytes;
    channels = decoded->channels;
    sampleRateOut = decoded->sampleRate;
    return true;
}

std::shared_ptr<const DecodedAudioBuffer> WrapOwnedArray(float* samples, size_t sizeInBytes, unsigned int channels, unsigned int sampleRate)
{
    auto ownedBuffer = std::make_shared<DecodedAudioBuffer>();
    ownedBuffer->samples = samples;
    ownedBuffer->releaseSamples = &FreeNewArraySamples;
    ownedBuffer->sizeInBytes = sizeInBytes;
    ownedBuffer->channels = channels;
    ownedBuffer->sampleRate = sampleRate;
    return ownedBuffer;
}

void RegisterPluginSystem()
{
    GlobalAudioCache& cache = GetGlobalAudioCache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    ++cache.activePluginSystems;
}

void DeregisterPluginSystem()
{
    GlobalAudioCache& cache = GetGlobalAudioCache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    if (cache.activePluginSystems > 0) {
        --cache.activePluginSystems;
        if (cache.activePluginSystems == 0) {
            cache.entries.clear();
        }
    }
}

}
