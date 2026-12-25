#pragma once

#include <stdint.h>

// Matter endpoint type selected from the capabilities detected on a DALI light.
enum MatterLightType : uint8_t {
    MATTER_LIGHT_NONE = 0,
    MATTER_LIGHT_DIMMABLE,
    MATTER_LIGHT_EXTENDED_COLOR
};

// DALI capabilities retained for each configured light after startup detection.
struct DaliLightInfo {
    bool dt8Supported; // Supports IEC 62386-209 color control.
    bool supportsDT6;  // Supports IEC 62386-207 dimming.

    bool supportsXY;   // Supports xy color coordinates.
    bool supportsTc;   // Supports color-temperature control.

    uint8_t rgbwafChannelCount; // Number of supported RGBWAF channels.

    // Raw QUERY RGBWAF CONTROL reply, including the gear's control mode.
    uint8_t rgbwafControl;
    bool rgbwafControlValid; // True only when the query returned a valid byte.

    MatterLightType matterType; // Matter endpoint selected from these capabilities.
};


extern DaliLightInfo daliLightInfo[];

extern const char *lightNames[];
extern const bool lightIsGroup[];
extern const uint8_t lightSetIds[];
extern const uint8_t lightStatusIds[];
extern const uint8_t lightCount;