#pragma once

#include <Matter.h>
#include <light_definitions.h>
#include <memory>

class DaliMatterLight {
public:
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

  bool isInitialized() const {
    return dimmableLight != nullptr || colorLight != nullptr;
  }

  MatterLightType type() const {
    return lightType;
  }

  MatterEndPoint *endpoint() const {
    if (dimmableLight != nullptr) {
      return dimmableLight.get();
    }
    if (colorLight != nullptr) {
      return colorLight.get();
    }
    return nullptr;
  }

  MatterDimmableLight *dimmable() const {
    return dimmableLight.get();
  }

  MatterColorLight *color() const {
    return colorLight.get();
  }

  bool isOn() const {
    if (dimmableLight != nullptr) {
      return dimmableLight->getOnOff();
    }
    if (colorLight != nullptr) {
      return colorLight->getOnOff();
    }
    return false;
  }

  uint8_t brightness() const {
    if (dimmableLight != nullptr) {
      return dimmableLight->getBrightness();
    }
    if (colorLight != nullptr) {
      return colorLight->getColorHSV().v;
    }
    return 0;
  }

  bool setOnOff(bool state) {
    if (dimmableLight != nullptr) {
      return dimmableLight->setOnOff(state);
    }
    if (colorLight != nullptr) {
      return colorLight->setOnOff(state);
    }
    return false;
  }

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
