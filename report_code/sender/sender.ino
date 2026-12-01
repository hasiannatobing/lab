#include <Wire.h>

#define SLAVE_ADDR 0x42

struct __attribute__((packed)) Packet {
  uint8_t start, seq, spo2, hr;
  uint16_t dist_mm;
  int16_t speed_mms;
  uint8_t checksum;
};

uint8_t xorSum(const uint8_t *p, size_t n) {
  uint8_t c = 0;
  while (n--) c ^= *p++;
  return c;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  Wire.setSDA(0);
  Wire.setSCL(1);
  Wire.begin();
  Wire.setClock(100000);
}

void loop() {
  static uint8_t seq = 0;
  Packet p = {0xA5, seq, (uint8_t)(95 + seq % 4), (uint8_t)(70 + seq % 10),
              (uint16_t)(1000 + seq), (int16_t)(-50 + seq % 100), 0};
  p.checksum = xorSum((uint8_t *)&p, sizeof(p) - 1);

  Wire.beginTransmission(SLAVE_ADDR);
  Wire.write((uint8_t *)&p, sizeof(p));
  uint8_t err = Wire.endTransmission();

  Serial.printf("TX seq=%u SpO2=%u%% HR=%u Dist=%umm Speed=%dmm/s -> %s\n",
                p.seq, p.spo2, p.hr, p.dist_mm, p.speed_mms, err ? "FAIL" : "OK");
  if (!err) digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  seq++;
  delay(500);
}
