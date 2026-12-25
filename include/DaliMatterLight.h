#pragma once

#include <Matter.h>
#include <light_definitions.h>
#include <memory>

// Provide one interface for the dimmable and color Matter endpoint variants.
class DaliMatterLight {
public:
  // Create the selected endpoint; initialColor applies only to color lights.
  bool begin(
    MatterLightType type,
    espHsvColor_t initialColor = {0, 0, 64}
  ) {
    if (isInitialized()) {
      return false;
    }

    if (type == MATTER_LIGHT_DIMMABLE) {
      dimmableLight.reset(new MatterDimmableLight());
      if (!dimmableLight->begin()) {
        dimmableLight.reset();
        return false;
      }
      lightType = type;
      return true;
    }

    if (type == MATTER_LIGHT_EXTENDED_COLOR) {
      colorLight.reset(new MatterColorLight());
      if (!colorLight->begin(false, initialColor)) {
        colorLight.reset();
        return false;
      }
      lightType = type;
      return true;
    }

    return false;
  }

  // Report whether an underlying Matter endpoint was created successfully.
  bool isInitialized() const {
    return dimmableLight != nullptr || colorLight != nullptr;
  }

  // Return the Matter endpoint type selected during initialization.
  MatterLightType type() const {
    return lightType;
  }

  // Return the common Matter endpoint interface, if initialized.
  MatterEndPoint *endpoint() const {
    if (dimmableLight != nullptr) {
      return dimmableLight.get();
    }
    if (colorLight != nullptr) {
      return colorLight.get();
    }
    return nullptr;
  }

  // Return the dimmable endpoint, or null for other endpoint types.
  MatterDimmableLight *dimmable() const {
    return dimmableLight.get();
  }

  // Return the color endpoint, or null for other endpoint types.
  MatterColorLight *color() const {
    return colorLight.get();
  }

  // Read the current on/off state from the active endpoint.
  bool isOn() const {
    if (dimmableLight != nullptr) {
      return dimmableLight->getOnOff();
    }
    if (colorLight != nullptr) {
      return colorLight->getOnOff();
    }
    return false;
  }

  // Read brightness, using the HSV value for color endpoints.
  uint8_t brightness() const {
    if (dimmableLight != nullptr) {
      return dimmableLight->getBrightness();
    }
    if (colorLight != nullptr) {
      return colorLight->getColorHSV().v;
    }
    return 0;
  }

  // Update the on/off attribute on the active endpoint.
  bool setOnOff(bool state) {
    if (dimmableLight != nullptr) {
      return dimmableLight->setOnOff(state);
    }
    if (colorLight != nullptr) {
      return colorLight->setOnOff(state);
    }
    return false;
  }

  // Set brightness while preserving hue and saturation on color endpoints.
  bool setBrightness(uint8_t level) {
    if (dimmableLight != nullptr) {
      return dimmableLight->setBrightness(level);
    }
    if (colorLight != nullptr) {
      espHsvColor_t hsv = colorLight->getColorHSV();
      hsv.v = level;
      return colorLight->setColorHSV(hsv);
    }
    return false;
  }

  // Invoke the endpoint's accessory callback with its current state.
  void updateAccessory() {
    if (dimmableLight != nullptr) {
      dimmableLight->updateAccessory();
    } else if (colorLight != nullptr) {
      colorLight->updateAccessory();
    }
  }

private:
  MatterLightType lightType = MATTER_LIGHT_NONE;
  std::unique_ptr<MatterDimmableLight> dimmableLight;
  std::unique_ptr<MatterColorLight> colorLight;
};
