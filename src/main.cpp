// DALI-Matter-Gateway
//
// Copyright (C) 2026 Malte Rudolf
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the GNU General Public License for more details.


#include <Arduino.h>
#include <Matter.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <time.h>
#include <DALI_lib.h>
#include <DaliMatterLight.h>
#include <secrets.h>
#include <light_definitions.h>
#include <timezone.h>
#include <utils.h>
#include <http.h>

// Matter variables
DaliMatterLight *lights;
uint32_t lastMatterMessageMillis = 0;
bool MatterCommissionedMessageShown = false;
bool updateDaliValues = false;

// WIFI variables
WebServer server(80);

String webLog;

// DALI variables
#define TX_PIN 17
#define RX_PIN 14
Dali dali;
hw_timer_t *timer = NULL;
bool updateCloudValues=false;
unsigned long previousMillis = 0;

// DALI DT8 Part 209 command opcodes and RGBWAF control bits.
constexpr uint8_t DALI_DT8_QUERY_COLOR_STATUS = 0xF8;       // Query active color type.
constexpr uint8_t DALI_DT8_QUERY_COLOR_TYPE_FEATURES = 0xF9;
constexpr uint8_t DALI_DT8_QUERY_COLOR_VALUE = 0xFA;        // Query selected color value.
constexpr uint8_t DALI_DT8_QUERY_RGBWAF_CONTROL = 0xFB;     // Query channel links and control type.
constexpr uint8_t DALI_DT8_RGBWAF_CONTROL_TYPE_MASK = 0xC0; // Control type occupies bits 7-6.
constexpr uint8_t DALI_DT8_RGBWAF_NORMALISED_CONTROL = 0x80; // Control type 2.
constexpr uint8_t DALI_DT8_RGBWAF_ACTIVE_MASK = 0x80;       // Color Status bit 7 means RGBWAF active.
// DT8 setters stage temporary values; ACTIVATE applies them to the gear.
constexpr uint8_t DALI_DT8_SET_TEMPORARY_X_COORDINATE = 0xE0;
constexpr uint8_t DALI_DT8_SET_TEMPORARY_Y_COORDINATE = 0xE1;
constexpr uint8_t DALI_DT8_ACTIVATE = 0xE2;
constexpr uint8_t DALI_DT8_SET_TEMPORARY_RGB_DIM_LEVEL = 0xEB;
constexpr uint8_t DALI_DT8_SET_TEMPORARY_WAF_DIM_LEVEL = 0xEC;
constexpr uint8_t DALI_DT8_SET_TEMPORARY_RGBWAF_CONTROL = 0xED;
constexpr uint8_t DALI_COMMAND_OFF = 0x00;

// DALI code

// Read the current logic level on the DALI receive pin.
// @return The digital input level.

uint8_t bus_is_high() {
  return digitalRead(RX_PIN); 
}

// Pull the DALI transmit pin low.

void bus_set_low() {
  digitalWrite(TX_PIN,LOW); 
}

// Drive the DALI transmit pin high.

void bus_set_high() {
  digitalWrite(TX_PIN,HIGH); 
}

// Service the DALI library from the hardware timer interrupt.

void ARDUINO_ISR_ATTR onTimer() {
  dali.timer();
}

// Configure the DALI pins, timer, and bus interface.

void init_dali() {
  addLogLine(webLog, "Setting up DALI ...");

  pinMode(RX_PIN, INPUT);
  pinMode(TX_PIN, OUTPUT);
  
  timer = timerBegin(9600000);
  timerAttachInterrupt(timer, &onTimer);
  timerAlarm(timer, 1000, true, 0);

  dali.begin(bus_is_high, bus_set_high, bus_set_low);
  addLogLine(webLog, "DALI setup completed.");
}


// Discover the supported DALI device types and DT8 color features.
void query_dali_light_types() {
    for (uint8_t i = 0; i < lightCount; ++i) {

        DaliLightInfo &light = daliLightInfo[i];
        const uint8_t address = lightStatusIds[i];

        // Reset detected capabilities before querying this configured device.
        memset(&light, 0, sizeof(DaliLightInfo));

        addLogLine(webLog,
            "----------------------------------------");

        addLogLine(webLog,
            "Detecting DALI capabilities for light " +
            String(i + 1));

        // -------------------------------------------------
        // 1. Query supported device types
        // -------------------------------------------------

        int16_t type = dali.cmd(
            DALI_QUERY_DEVICE_TYPE,
            address
        );

        addLogLine(webLog,
            "DALI device type for light " +
            String(i + 1) + ": " + String(type));

        if (type < 0) {
            addLogLine(webLog,
                "Device type query failed for light " +
                String(i + 1));
            continue;
        }

        // Detect multiple supported device types
        if (type == 0xFF) {

            uint8_t queryCount = 0;

            while (queryCount < 16) {

                type = dali.cmd(
                    DALI_QUERY_NEXT_DEVICE_TYPE,
                    address
                );

                if (type < 0) {
                    addLogLine(webLog,
                        "Next device type query failed for light " +
                        String(i + 1));
                    break;
                }

                // Stop when no further device types are available
                if (type == 0xFE) {
                    break;
                }

                addLogLine(webLog,
                    "DALI next device type for light " +
                    String(i + 1) + ": " + String(type));

                if (type == 6) {
                    light.supportsDT6 = true;
                }

                if (type == 8) {
                    light.dt8Supported = true;
                }

                ++queryCount;
            }

        } else {

            // Only one device type is supported
            if (type == 6) {
                light.supportsDT6 = true;
            }

            if (type == 8) {
                light.dt8Supported = true;
            }
        }

        addLogLine(webLog,
            "  DT6 supported: " +
            String(light.supportsDT6 ? "Yes" : "No"));

        addLogLine(webLog,
            "  DT8 supported: " +
            String(light.dt8Supported ? "Yes" : "No"));

        // -------------------------------------------------
        // 2. Handle devices without DT8
        // -------------------------------------------------

        if (!light.dt8Supported) {

            if (light.supportsDT6) {
                light.matterType = MATTER_LIGHT_DIMMABLE;
            }

            addLogLine(webLog,
                "  Matter device: " +
                String((uint8_t)light.matterType));

            continue;
        }

        // -------------------------------------------------
        // 3. Query DT8 colour type features
        // -------------------------------------------------

        // Enable DT8 before the application extended command
        dali.cmd(DALI_ENABLE_DEVICE_TYPE_X | 0x0200, 8);

        int16_t features = dali.cmd(
            DALI_DT8_QUERY_COLOR_TYPE_FEATURES,
            address
        );

        if (features < 0 || features > 255) {

            addLogLine(webLog,
                "Colour features query failed for light " +
                String(i + 1) + ": " + String(features));

            // Fall back to a dimmable light if DT6 is available
            if (light.supportsDT6) {
                light.matterType = MATTER_LIGHT_DIMMABLE;
            }

            addLogLine(webLog,
                "  Matter device: " +
                String((uint8_t)light.matterType));

            continue;
        }

        // Decode colour type feature bits
        const uint8_t featureByte = static_cast<uint8_t>(features);

        light.supportsXY =
            (featureByte & 0x01) != 0;

        light.supportsTc =
            (featureByte & 0x02) != 0;

        const uint8_t primaryCount =
            (featureByte >> 2) & 0x07;

        light.rgbwafChannelCount =
            (featureByte >> 5) & 0x07;

        addLogLine(webLog,
            "DALI colour features for light " +
            String(i + 1) + ": " + String(featureByte));

        addLogLine(webLog,
            "  XY: " +
            String(light.supportsXY ? "Yes" : "No"));

        addLogLine(webLog,
            "  Tc: " +
            String(light.supportsTc ? "Yes" : "No"));

        addLogLine(webLog,
            "  Primary colours: " +
            String(primaryCount));

        addLogLine(webLog,
            "  RGBWAF channels: " +
            String(light.rgbwafChannelCount));

        if (light.rgbwafChannelCount > 0) {
            dali.cmd(DALI_ENABLE_DEVICE_TYPE_X, 8);
            const int16_t rgbwafControl =
                dali.cmd(DALI_DT8_QUERY_RGBWAF_CONTROL, address);
            if (rgbwafControl >= 0 && rgbwafControl <= 255) {
                light.rgbwafControl = static_cast<uint8_t>(rgbwafControl);
                light.rgbwafControlValid = true;
                addLogLine(webLog,
                    "  RGBWAF control: 0x" +
                    byteToHex(light.rgbwafControl));
            } else {
                addLogLine(webLog,
                    "  RGBWAF control query failed: " +
                    String(rgbwafControl));
            }
        }

        // -------------------------------------------------
        // 4. Determine Matter device type
        // -------------------------------------------------

        if (light.rgbwafChannelCount == 4) {

            // Assume RGBW configuration for four colour channels
            light.matterType = MATTER_LIGHT_EXTENDED_COLOR;

            addLogLine(webLog,
                "  Colour configuration: RGBW");

        } else if (light.rgbwafChannelCount > 0 ||
                   light.supportsXY) {

            // Other colour configurations use extended colour
            light.matterType = MATTER_LIGHT_EXTENDED_COLOR;

        } else if (light.supportsDT6) {

            // DT6 and Tc-only devices use a dimmable Matter device
            light.matterType = MATTER_LIGHT_DIMMABLE;

        } else {

            light.matterType = MATTER_LIGHT_NONE;
        }

        addLogLine(webLog,
            "  Matter device: " +
            String((uint8_t)light.matterType));
    }
}


// Handle a requested Matter light state change.
// Accept the generic Matter callback; DALI updates use the specialized callbacks.
bool setLightState(bool, uint8_t) {
  return true;
}

// Send a direct arc-power level to the configured short address or group.
void setDaliLightLevel(uint8_t index, uint8_t level) {
  uint8_t address = lightSetIds[index];
  if (lightIsGroup[index]) {
    address += 64;
  }

  addLogLine(webLog,
    String("Setting DALI ") +
    (lightIsGroup[index] ? "group " : "device ") +
    String(lightSetIds[index]) +
    " to brightness " + String(level));
  dali.set_level(level, address);
}

// Return the 7-bit DALI target address, including the group-address flag.
uint8_t getDaliLightAddress(uint8_t index) {
  return lightIsGroup[index] ? lightSetIds[index] + 64 : lightSetIds[index];
}

// Read the active RGBWAF channel values and convert the white contribution to RGB.
// @param index The configured light index.
// @param rgb Receives the resulting RGB color when the query succeeds.
// @return Whether the gear reported an active RGBWAF color and all channels.
bool queryDaliRgbwColor(uint8_t index, espRgbColor_t &rgb) {
  // Part 209 Query Colour Value selectors for R, G, B, and W.
  constexpr uint8_t rgbwafSelectors[] = {9, 10, 11, 12};

  const uint8_t address = lightStatusIds[index];
  // Querying actual level refreshes the gear's reported color before reading it.
  const int16_t actualLevel = dali.cmd(DALI_QUERY_ACTUAL_LEVEL, address);
  if (actualLevel < 0 || actualLevel > 254) {
    addLogLine(webLog,
      "Could not query actual level before reading RGBW color for light " +
      String(index + 1) + ": " + String(actualLevel));
    return false;
  }

  dali.cmd(DALI_ENABLE_DEVICE_TYPE_X, 8);
  const int16_t colorStatus =
    dali.cmd(DALI_DT8_QUERY_COLOR_STATUS, address);
  if (colorStatus < 0 || colorStatus > 255) {
    addLogLine(webLog,
      "Could not query DT8 color status for light " + String(index + 1) +
      ": " + String(colorStatus));
    return false;
  }
  if ((colorStatus & DALI_DT8_RGBWAF_ACTIVE_MASK) == 0) {
    addLogLine(webLog,
      "RGBWAF color is not active for light " + String(index + 1));
    return false;
  }

  uint8_t channels[4];
  for (uint8_t channel = 0; channel < 4; ++channel) {
    dali.cmd(DALI_DATA_TRANSFER_REGISTER0, rgbwafSelectors[channel]);
    dali.cmd(DALI_ENABLE_DEVICE_TYPE_X, 8);
    const int16_t value =
      dali.cmd(DALI_DT8_QUERY_COLOR_VALUE, address);
    if (value < 0 || value > 254) {
      addLogLine(webLog,
        "Could not query RGBW channel " + String(channel) +
        " for light " + String(index + 1) + ": " + String(value));
      return false;
    }
    channels[channel] = static_cast<uint8_t>(value);
  }

  const uint16_t red = channels[0] + channels[3];
  const uint16_t green = channels[1] + channels[3];
  const uint16_t blue = channels[2] + channels[3];
  rgb.r = static_cast<uint8_t>(red > 254 ? 254 : red);
  rgb.g = static_cast<uint8_t>(green > 254 ? 254 : green);
  rgb.b = static_cast<uint8_t>(blue > 254 ? 254 : blue);

  addLogLine(webLog,
    "Startup RGB color for light " + String(index + 1) + ": R=" +
    String(rgb.r) + " G=" + String(rgb.g) + " B=" + String(rgb.b));
  return true;
}

// Transmit a 16-bit DALI forward frame and log transport errors.
// @param index The configured light index, used for diagnostics.
// @param firstByte The address or special-command byte.
// @param secondByte The command or data byte.
// @return Whether the frame was transmitted successfully.
bool sendDaliForwardFrame(uint8_t index, uint8_t firstByte, uint8_t secondByte) {
  uint8_t frame[] = {firstByte, secondByte};
  const uint8_t result = dali.tx_wait(frame, 16);
  if (result == DALI_OK) {
    return true;
  }

  addLogLine(webLog,
    String("Failed to send DALI frame for light ") +
    String(index + 1) + " (0x" + byteToHex(firstByte) + " 0x" +
    byteToHex(secondByte) + "), error " + String(result));
  return false;
}

// Enable DT8 and send one addressed Part 209 extended command.
// @param index The configured light index, used for diagnostics.
// @param address The 7-bit short or group address.
// @param command The DT8 extended-command opcode.
// @return Whether both forward frames were transmitted successfully.
bool sendDaliDt8Command(uint8_t index, uint8_t address, uint8_t command) {
  return sendDaliForwardFrame(
           index, static_cast<uint8_t>(DALI_ENABLE_DEVICE_TYPE_X), 8) &&
         sendDaliForwardFrame(
           index, static_cast<uint8_t>((address << 1) | 1), command);
}

// Stage and activate the RGBW channel levels for an HSV color.
// The master arc-power level remains independent of these channel values.
bool setDaliRgbwColor(uint8_t index, uint8_t address, espHsvColor_t hsv, bool state) {
  const DaliLightInfo &light = daliLightInfo[index];
  // Preserve the gear's control mode and link only the detected RGBW channels.
  const uint8_t controlType = light.rgbwafControlValid
    ? light.rgbwafControl & DALI_DT8_RGBWAF_CONTROL_TYPE_MASK
    : DALI_DT8_RGBWAF_NORMALISED_CONTROL;
  const uint8_t linkedChannels =
    static_cast<uint8_t>((1U << light.rgbwafChannelCount) - 1U);
  const uint8_t rgbwafControl = controlType | linkedChannels;

  // Keep the selected color in DT8; DALI OFF below controls output power.
  hsv.v = 254;

  espRgbColor_t rgb = espHsvColorToRgbColor(hsv);
  rgb.r = min(rgb.r, static_cast<uint8_t>(254));
  rgb.g = min(rgb.g, static_cast<uint8_t>(254));
  rgb.b = min(rgb.b, static_cast<uint8_t>(254));

  // Move the shared RGB component into W so the resulting color is preserved.
  const uint8_t white = min(rgb.r, min(rgb.g, rgb.b));
  const uint8_t red = rgb.r - white;
  const uint8_t green = rgb.g - white;
  const uint8_t blue = rgb.b - white;

  addLogLine(webLog,
    String("Setting DALI RGBW for light ") + String(index + 1) +
    ": R=" + String(red) + " G=" + String(green) +
    " B=" + String(blue) + " W=" + String(white) +
    " control=0x" + byteToHex(rgbwafControl));

  // DTR0 sets RGBWAF control; DTR0-2 then stage RGB and W channel levels.
  const bool colorSet =
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER0),
      rgbwafControl) &&
    sendDaliDt8Command(
      index, address, DALI_DT8_SET_TEMPORARY_RGBWAF_CONTROL) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER0), red) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER1), green) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER2), blue) &&
    sendDaliDt8Command(
      index, address, DALI_DT8_SET_TEMPORARY_RGB_DIM_LEVEL) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER0), white) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER1), 0xFF) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER2), 0xFF) &&
    sendDaliDt8Command(
      index, address, DALI_DT8_SET_TEMPORARY_WAF_DIM_LEVEL) &&
    sendDaliDt8Command(index, address, DALI_DT8_ACTIVATE);
  if (!colorSet) {
    return false;
  }

  if (!state) {
    return sendDaliForwardFrame(
      index, static_cast<uint8_t>((address << 1) | 1), DALI_COMMAND_OFF);
  }

  return true;
}

// Convert HSV to xy, activate the DT8 xy coordinates, and apply the requested level.
bool setDaliXyColor(uint8_t index, uint8_t address, espHsvColor_t hsv, bool state) {
  espHsvColor_t fullBrightnessHsv = hsv;
  fullBrightnessHsv.v = 254;
  const espXyColor_t xy = espRgbColorToXYColor(
    espHsvColorToRgbColor(fullBrightnessHsv));

  addLogLine(webLog,
    String("Setting DALI XY for light ") + String(index + 1) +
    ": X=" + String(xy.x) + " Y=" + String(xy.y));

  const bool colorSet =
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER0),
      static_cast<uint8_t>(xy.x & 0xFF)) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER1),
      static_cast<uint8_t>(xy.x >> 8)) &&
    sendDaliDt8Command(index, address, DALI_DT8_SET_TEMPORARY_X_COORDINATE) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER0),
      static_cast<uint8_t>(xy.y & 0xFF)) &&
    sendDaliForwardFrame(
      index, static_cast<uint8_t>(DALI_DATA_TRANSFER_REGISTER1),
      static_cast<uint8_t>(xy.y >> 8)) &&
    sendDaliDt8Command(index, address, DALI_DT8_SET_TEMPORARY_Y_COORDINATE) &&
    sendDaliDt8Command(index, address, DALI_DT8_ACTIVATE);
  if (!colorSet) {
    return false;
  }

  return sendDaliForwardFrame(
    index, static_cast<uint8_t>(address << 1), state ? hsv.v : 0);
}

// Select the supported DT8 color representation for this light.
bool setDaliColor(uint8_t index, espHsvColor_t hsv, bool state) {
  const uint8_t address = getDaliLightAddress(index);
  const DaliLightInfo &light = daliLightInfo[index];

  if (light.rgbwafChannelCount == 4) {
    return setDaliRgbwColor(index, address, hsv, state);
  }
  if (light.supportsXY) {
    return setDaliXyColor(index, address, hsv, state);
  }

  addLogLine(webLog,
    String("Cannot set DALI color for light ") + String(index + 1) +
    ": no supported RGBW or XY mode was detected.");
  return false;
}

// Apply Matter on/off requests to either the color or dimmable DALI target.
bool handleMatterLightOnOff(uint8_t index, bool state) {
  addLogLine(webLog,
    String("Received OnOff change for light ") +
    String(index + 1) + " changed to " + (state ? "ON" : "OFF"));

  if (updateDaliValues) {
    if (MatterColorLight *color = lights[index].color()) {
      if (state) {
        setDaliLightLevel(index, color->getColorHSV().v);
      }
      return setDaliColor(index, color->getColorHSV(), state);
    }
    setDaliLightLevel(index, state ? lights[index].brightness() : 0);
  }
  return true;
}

// Apply a Matter brightness request to an on DALI light.
bool handleMatterLightBrightness(uint8_t index, uint8_t level) {
  addLogLine(webLog,
    String("Received brightness change for light ") +
    String(index + 1) + " changed to " + String(level));

  if (lights[index].isOn() && updateDaliValues) {
    setDaliLightLevel(index, level);
  }
  return true;
}

// Turn off all Matter lights and decommission the device.

void handleDecommission() {
  for (uint8_t i = 0; i < lightCount; ++i) {
    if (lights[i].isInitialized()) {
      lights[i].setOnOff(false);
    }
  }
  Matter.decommission();
  server.send(200, "text/plain", "Decommissioning...\n");
}

// Connect to Wi-Fi and configure the system clock.

void init_wifi() {
  addLogLine(webLog, "Setting up WIFI ...");
  addLogLine(webLog, String("Connecting to ")+wifiSsid);
  WiFi.begin(wifiSsid, wifiPassword);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  configTzTime(APP_TIMEZONE, "pool.ntp.org", "time.nist.gov");
  addLogLine(webLog, "WIFI connected.");
  addLogLine(webLog, String("IP address: ")+WiFi.localIP().toString());
  addLogLine(webLog, "WIFI setup completed.");
}

// Configure and start Arduino OTA updates with progress logging.

void init_ota() {
  addLogLine(webLog, "Setting up OTA ...");
  ArduinoOTA.setHostname("esp32-matter");

  ArduinoOTA.onStart([]() {
    addLogLine(webLog, "OTA update started.");
  });

  ArduinoOTA.onEnd([]() {
      addLogLine(webLog, "OTA update finished.");
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
      addLogLine(webLog, String("Progress: ")+String((progress * 100) / total)+String("%"));
  });

  ArduinoOTA.onError([](ota_error_t error) {
      addLogLine(webLog, String("OTA error [")+String(error)+String("]"));
  });

  ArduinoOTA.begin();
  addLogLine(webLog, "OTA setup completed.");
}

// Register HTTP routes and start the web server.

void init_webserver() {
  addLogLine(webLog, "Setting up web server ...");
  server.on("/", []() {
    handleRoot(server, lights, lightCount, lightNames, lightIsGroup, lightSetIds, lightStatusIds, webLog);
  });
  server.on("/status", []() {
    handleStatus(server, lights, lightCount, lightNames, lightIsGroup, lightSetIds, lightStatusIds, webLog);
  });
  server.on("/decommission", HTTP_POST, handleDecommission);
  server.begin();
  addLogLine(webLog, "Web server setup completed.");
}

// Initialize Matter lights, callbacks, identity, and basic information.

void init_matter() {
  addLogLine(webLog, "Setting up Matter ...");
  uint8_t initializedLights = 0;
  for (uint8_t i = 0; i < lightCount; ++i) {
    const MatterLightType type = daliLightInfo[i].matterType;
    if (type == MATTER_LIGHT_NONE) {
      addLogLine(webLog,
        String("Skipping light ") + String(i + 1) +
        ": no supported Matter light type detected.");
      continue;
    }

    // Seed the Matter endpoint with the active DALI color before publishing it.
    espHsvColor_t initialColor = {0, 0, 64};
    if (daliLightInfo[i].rgbwafChannelCount == 4) {
      espRgbColor_t initialRgb;
      if (queryDaliRgbwColor(i, initialRgb)) {
        initialColor = espRgbColorToHsvColor(initialRgb);
      }
    }

    if (!lights[i].begin(type, initialColor)) {
      addLogLine(webLog,
        String("Failed to create Matter endpoint for light ") +
        String(i + 1));
      continue;
    }
    ++initializedLights;

    if (MatterDimmableLight *dimmable = lights[i].dimmable()) {
      dimmable->onChange(setLightState);
      dimmable->onChangeOnOff([i](bool state) {
        return handleMatterLightOnOff(i, state);
      });
      dimmable->onChangeBrightness([i](uint8_t level) {
        return handleMatterLightBrightness(i, level);
      });
      addLogLine(webLog,
        String("Created dimmable Matter endpoint for light ") +
        String(i + 1));
    } else if (MatterColorLight *color = lights[i].color()) {
      color->onChangeOnOff([i](bool state) {
        return handleMatterLightOnOff(i, state);
      });
      color->onChangeColorHSV([i](espHsvColor_t hsv) {
        if (updateDaliValues) {
          addLogLine(webLog,
            String("Received color change for light ") +
            String(i + 1) + " (HSV " + String(hsv.h) + ", " +
            String(hsv.s) + ", " + String(hsv.v) + ")");
          if (daliLightInfo[i].rgbwafChannelCount == 4) {
            const bool brightnessChanged =
              hsv.v != lights[i].brightness() && lights[i].isOn();
            if (!setDaliColor(i, hsv, lights[i].isOn())) {
              return false;
            }
            if (brightnessChanged) {
              return handleMatterLightBrightness(i, hsv.v);
            }
            return true;
          }
          if (hsv.v != lights[i].brightness() && lights[i].isOn()) {
            handleMatterLightBrightness(i, hsv.v);
          }
          return setDaliColor(i, hsv, lights[i].isOn());
        }
        return true;
      });
      addLogLine(webLog,
        String("Created RGBW Matter endpoint for light ") +
        String(i + 1));
    }
  } 

  if (initializedLights == 0) {
    addLogLine(webLog, "No Matter light endpoints could be created.");
    return;
  }

  Matter.setVendorName("toad.de");
  Matter.setDeviceName("DALI-Matter-Bridge");
  Matter.setProductName("DALI-Matter-Bridge");
  Matter.setHardwareVersion(1);
  Matter.setHardwareVersionString("1.0");
  Matter.setSerialNumber("00000001");

  // Matter beginning - Last step, after all EndPoints are initialized
  Matter.begin();
  // This may be a restart of a already commissioned Matter accessory
  if (Matter.isDeviceCommissioned()) {
    addLogLine(webLog, "Matter Node is commissioned and connected to the network. Ready for use.");
  } 

  addLogLine(webLog, "Updating Matter Identity...");

  // Attribute IDs for the Matter Basic Information cluster (0x0028).
  uint32_t cluster_id = chip::app::Clusters::BasicInformation::Id;

  auto update_attr = [&](uint32_t endpoint_id, uint32_t attr_id, const char* value) {
    esp_matter_attr_val_t val = esp_matter_char_str((char*)value, strlen(value));
    esp_err_t err = attribute::update(endpoint_id, cluster_id, attr_id, &val);
    addLogLine(webLog, String("Updating attr ")+String(attr_id)+String(" to ")+String(value));
    if (err != ESP_OK) {
      addLogLine(webLog, String("Failed to update attr ")+String(attr_id)+String(" error ") + String(err));
    }
  };

  // Update Node Label (The friendly name)
  update_attr(0, chip::app::Clusters::BasicInformation::Attributes::NodeLabel::Id, "DALI-Matter-Bridge");

  addLogLine(webLog, "Matter setup completed.");
}

// Initialize serial output, lights, network services, DALI, and Matter.

void setup() {
  Serial.begin(115200);

  lights = new DaliMatterLight[lightCount];

  addLogLine(webLog, "Starting up ...");

  init_wifi();
  init_ota();
  init_webserver();
  init_dali();
  query_dali_light_types();
  init_matter();
  updateCloudValues=true;
  previousMillis = millis();
}

// Process network and DALI events and synchronize light state with Matter.

void loop() {
  int16_t level;

  server.handleClient();
  ArduinoOTA.handle();

// DALI loop

  uint8_t data[100];
  uint8_t bitcnt = dali.rx(data);

  // Decode complete DALI frames and defer status polling to coalesce bus updates.
  if(bitcnt>=8) {
    updateCloudValues=false;
    for(uint8_t i=0;i<=(bitcnt-1)>>3;i+=2) {
      const uint8_t firstOctet = data[i];
      i++;
      if (i>(bitcnt-1)>>3) {
        break;
      }
      const uint8_t secondOctet = data[i];
      addLogLine(webLog, String("DALI data received: ")+byteToHex(firstOctet)+String(" ")+byteToHex(secondOctet));
      addLogLine(webLog, String("DALI command: ") + daliAddressToString(firstOctet, secondOctet));
      // Refresh light status after OFF (0), RECALL MAX LEVEL (5), DOWN (2), UP (1) or GO TO LAST ACTIVE LEVEL (10)
      if ((secondOctet==0) || (secondOctet==5) || (secondOctet==2) || (secondOctet==1) || (secondOctet==10)) {
        for (uint8_t i = 0; i < lightCount; ++i) {
          addLogLine(webLog, "Queuing light update ...");
          updateCloudValues=true;
          previousMillis = millis();
        }
      }
    }
  }

  // Suppress Matter callbacks while applying DALI state to avoid feedback writes.
  if (updateCloudValues && (millis() - previousMillis >= 5000)) {
    updateCloudValues=false;
    updateDaliValues=false;
    for (uint8_t i = 0; i < lightCount; ++i) {
      if (!lights[i].isInitialized()) {
        continue;
      }
      level = dali.cmd(DALI_QUERY_ACTUAL_LEVEL, lightStatusIds[i]);
      addLogLine(webLog, String("Current status of DALI light ")+String(i + 1)+String(": ")+lightNames[i]+String(" | DALI address: ")+String(lightStatusIds[i])+String(" | brightness: ")+String(level));
      if (level == 0) {
        addLogLine(webLog, String("Setting Matter light ")+String(i + 1)+String(" to OFF"));
        lights[i].setOnOff(false);
        addLogLine(webLog, String("Setting Matter light ")+String(i + 1)+String(" brightness to 254"));
        lights[i].setBrightness(254);
       } else {
        addLogLine(webLog, String("Setting Matter light ")+String(i + 1)+String(" to ON"));
        lights[i].setOnOff(true);
        addLogLine(webLog, String("Setting Matter light ")+String(i + 1)+String(" brightness to ")+String(level));
        lights[i].setBrightness(level);
      }
   //   lights[i].updateAccessory();
      updateDaliValues=true;
    }
  }

  // Periodically report pairing instructions until commissioning completes.
  if (!Matter.isDeviceCommissioned()) {
    if (millis() - lastMatterMessageMillis > 10000) {
      lastMatterMessageMillis = millis();
      addLogLine(webLog, "Matter Node is not commissioned yet. Waiting for commissioning.");
      addLogLine(webLog, "");
      addLogLine(webLog, "Matter Node is not commissioned yet.");
      addLogLine(webLog, "Initiate the device discovery in your Matter environment.");
      addLogLine(webLog, "Commission it to your Matter hub with the manual pairing code or QR code");
      addLogLine(webLog, String("Manual pairing code: ")+String(Matter.getManualPairingCode().c_str()));
      addLogLine(webLog, String("QR code URL: ")+String(Matter.getOnboardingQRCodeUrl().c_str()));
    }
  } else {
    if (MatterCommissionedMessageShown == false) {
      addLogLine(webLog, "Matter Node is commissioned and connected to the network. Ready for use.");
      for (uint8_t i = 0; i < lightCount; ++i) {
        if (!lights[i].isInitialized()) {
          continue;
        }
        addLogLine(webLog, String("Initial state ")+String(i + 1)+String(": ")+String(lights[i].isOn() ? "ON" : "OFF")+String(" | brightness: ")+String(lights[i].brightness()));
        lights[i].updateAccessory();
      }
      MatterCommissionedMessageShown = true;
    }
  }
}
