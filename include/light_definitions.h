#pragma once

#include <stdint.h>

#define MAX_DALI_COLOUR_CHANNELS 6

enum MatterLightType : uint8_t {
    MATTER_LIGHT_NONE = 0,
    MATTER_LIGHT_DIMMABLE,
    MATTER_LIGHT_EXTENDED_COLOR
};

struct DaliLightInfo {
    uint8_t deviceType;

    bool dt8Supported;
    bool supportsDT6;

    bool supportsXY;
    bool supportsTc;

    uint8_t primaryCount;
    uint8_t rgbwafChannelCount;

    uint8_t rgbwafControl;
    uint8_t linkedChannels;
    uint8_t controlType;

    int16_t assignedColour[MAX_DALI_COLOUR_CHANNELS];

    bool deviceTypeQueryValid;
    bool colourFeaturesValid;
    bool rgbwafControlValid;
    bool colourAssignmentsValid;

    MatterLightType matterType;
};


extern DaliLightInfo daliLightInfo[];

extern DaliLightInfo daliLightInfo[];
extern const char *lightNames[];
extern const bool lightIsGroup[];
extern const uint8_t lightSetIds[];
extern const uint8_t lightStatusIds[];
extern const uint8_t lightCount;