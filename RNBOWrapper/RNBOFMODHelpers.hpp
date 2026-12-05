//
//  RNBOFMODHelpers.hpp
//  RNBO_FMOD
//

#ifndef RNBOFMODHelpers_hpp
#define RNBOFMODHelpers_hpp

#include <cstddef>
#include <cstdint>

#include "RNBO.h"
#include "fmod.hpp"

#if defined(__GNUC__) || defined(__clang__)
#define RNBO_FMOD_RESTRICT __restrict__
#elif defined(_MSC_VER)
#define RNBO_FMOD_RESTRICT __restrict
#else
#define RNBO_FMOD_RESTRICT
#endif

enum RNBOSystemAttributeBit : uint32_t
{
    RNBOAttribute_RelPos  = 1u << 0,
    RNBOAttribute_RelVel  = 1u << 1,
    RNBOAttribute_RelForw = 1u << 2,
    RNBOAttribute_RelUp   = 1u << 3,
    RNBOAttribute_AbsPos  = 1u << 4,
    RNBOAttribute_AbsVel  = 1u << 5,
    RNBOAttribute_AbsForw = 1u << 6,
    RNBOAttribute_AbsUp   = 1u << 7
};

namespace RNBOFMODHelpers {

bool CheckRNBOTag(const RNBO::CoreObject& obj, const char* tag);
uint32_t GetRNBOSystemAttributeBitmap(const RNBO::CoreObject& obj);
bool CheckAnyRNBOSystemTag(const RNBO::CoreObject& obj);

void DispatchRNBOMessages(RNBO::CoreObject* obj, void* rawData);
void DispatchRNBOMessagesFiltered(RNBO::CoreObject* obj, const FMOD_DSP_PARAMETER_3DATTRIBUTES* attributes, uint32_t changedMask);

size_t GetNumExternalDataRefs(const RNBO::CoreObject& obj);
const char* GetExternalDataId(const RNBO::CoreObject& obj, size_t externalIndex);
void BindExternalDataToObject(RNBO::CoreObject& obj, size_t externalIndex, const char* dataRefId, char* data, size_t sizeInBytes, unsigned int channels, unsigned int sampleRate);

FMOD_SPEAKERMODE GetSpeakermode(const RNBO::Index& channels);
bool CheckIfOutputQuiet(const float* outarray, size_t buffsize, size_t numchans);

void DeinterleaveToPlanar(const float* RNBO_FMOD_RESTRICT interleavedInput, RNBO::SampleValue* RNBO_FMOD_RESTRICT planarOutput, size_t inputStrideChannels, size_t channelsToCopy, unsigned int frameCount);
void InterleaveFromPlanar(const RNBO::SampleValue* RNBO_FMOD_RESTRICT planarInput, float* RNBO_FMOD_RESTRICT interleavedOutput, size_t processedChannels, size_t outputStrideChannels, unsigned int frameCount);

}

#endif /* RNBOFMODHelpers_hpp */
