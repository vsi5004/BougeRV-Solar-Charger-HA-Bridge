#pragma once
#include <stdint.h>

// Precomputed NeoPixel-compatible uint32_t color constants (RGB packed as 0x00RRGGBB).
// These are valid regardless of whether a NeoPixel is present.
constexpr uint32_t COL_OFF    = 0x000000;
constexpr uint32_t COL_YELLOW = 0x503C00;
constexpr uint32_t COL_BLUE   = 0x000050;
constexpr uint32_t COL_GREEN  = 0x005000;
constexpr uint32_t COL_RED    = 0x500000;

// Initialise the LED hardware. No-op on boards without PIN_NEOPIXEL.
void pixelInit();

// Set the NeoPixel to a solid color. No-op on boards without PIN_NEOPIXEL.
void setPixel(uint32_t color);

// Flash a color briefly then return to returnColor. No-op on boards without PIN_NEOPIXEL.
void flashPixel(uint32_t color, uint32_t returnColor, int ms = 80);
