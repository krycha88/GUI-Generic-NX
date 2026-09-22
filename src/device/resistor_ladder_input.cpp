#include "resistor_ladder_input.h"

#include <Arduino.h>

int ResistorLadderInput::customDigitalRead(int, uint8_t) {
  const int adcValue = analogRead(adcPin);
  return abs(adcValue - value) <= tolerance ? LOW : HIGH;
}
