// Wiring checker for two XIAO RP2350 boards.
// Same sketch on both boards. Controlled from the PC over serial (115200).
// All pins idle as INPUT_PULLUP. One board pulls a single pin LOW (weak 2 mA drive);
// the other board reports which of its pins went LOW -> those are wired together.
//
// Commands (end with newline):
//   U      -> release all pins (INPUT_PULLUP) and print the pin-state mask
//   L<n>   -> drive pin index n (0..10 = D0..D10) LOW, print own mask
//             (if the pin stays HIGH it is tied to 3V3/5V -> released immediately)

#include <Arduino.h>
#include "hardware/gpio.h"

// D0..D10 -> RP2350 GPIO numbers on the XIAO RP2350
const uint8_t PINS[11] = {26, 27, 28, 5, 6, 7, 0, 1, 2, 4, 3};
const int N = 11;

void releaseAll() {
  for (int i = 0; i < N; i++) pinMode(PINS[i], INPUT_PULLUP);
}

String mask() {
  // '1' = HIGH, '0' = LOW, printed D0..D10
  String s;
  for (int i = 0; i < N; i++) s += digitalRead(PINS[i]) ? '1' : '0';
  return s;
}

void setup() {
  Serial.begin(115200);
  releaseAll();
}

void loop() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.length() == 0) return;

  if (cmd[0] == 'U') {
    releaseAll();
    delay(5);
    Serial.println("U " + mask());
  } else if (cmd[0] == 'L') {
    int n = cmd.substring(1).toInt();
    if (n < 0 || n >= N) { Serial.println("ERR"); return; }
    releaseAll();
    uint8_t g = PINS[n];
    gpio_set_drive_strength(g, GPIO_DRIVE_STRENGTH_2MA);
    pinMode(g, OUTPUT);
    digitalWrite(g, LOW);
    delayMicroseconds(30);
    if (digitalRead(g)) {               // something strong is holding it HIGH
      pinMode(g, INPUT_PULLUP);
      Serial.println("L" + String(n) + " STRONG_HIGH");
      return;
    }
    delay(5);
    Serial.println("L" + String(n) + " " + mask());
  }
}
