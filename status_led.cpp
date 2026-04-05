#include <Arduino.h>
#include "status_led.h"

// All #ifdef logic is contained here. Call sites in the rest of the sketch
// see only the clean interface declared in status_led.h.

#if defined(PIN_NEOPIXEL)
  #include <Adafruit_NeoPixel.h>
  static Adafruit_NeoPixel pixel(1, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

  void pixelInit() {
      pinMode(NEOPIXEL_POWER, OUTPUT);
      digitalWrite(NEOPIXEL_POWER, HIGH);
      pixel.begin();
      pixel.setBrightness(40);
  }
  void setPixel(uint32_t color) {
      pixel.setPixelColor(0, color);
      pixel.show();
  }
  void flashPixel(uint32_t color, uint32_t returnColor, int ms) {
      setPixel(color);
      delay(ms);
      setPixel(returnColor);
  }
#else
  void pixelInit() {}
  void setPixel(uint32_t) {}
  void flashPixel(uint32_t, uint32_t, int) {}
#endif
