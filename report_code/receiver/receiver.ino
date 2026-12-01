#include <Wire.h>

#define SLAVE_ADDR 0x42

struct __attribute__((packed)) Packet {
  uint8_t start, seq, spo2, hr;
  uint16_t dist_mm;
  int16_t speed_mms;
  uint8_t checksum;
};

volatile bool gotPacket = false;
volatile int rxLen = 0;
uint8_t rxBuf[sizeof(Packet)];

uint8_t xorSum(const uint8_t *p, size_t n) {
  uint8_t c = 0;
  while (n--) c ^= *p++;
  return c;
}

void onReceive(int n) {
  for (int i = 0; i < n; i++) {
    uint8_t b = Wire.read();
    if (i < (int)sizeof(Packet)) rxBuf[i] = b;
  }
  rxLen = n;
  gotPacket = true;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  Wire.setSDA(0);
  Wire.setSCL(1);
  Wire.onReceive(onReceive);
  Wire.begin(SLAVE_ADDR);
}

void loop() {
  static int lastSeq = -1;
  if (!gotPacket) return;

  Packet p;
  noInterrupts();
  memcpy(&p, rxBuf, sizeof(p));
  int len = rxLen;
  gotPacket = false;
  interrupts();

  if (len != sizeof(p) || p.start != 0xA5 || p.checksum != xorSum((uint8_t *)&p, sizeof(p) - 1)) {
    Serial.println("RX invalid packet");
    return;
  }
  if (lastSeq >= 0 && p.seq != (uint8_t)(lastSeq + 1)) Serial.println("RX packet(s) lost");
  lastSeq = p.seq;

  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  Serial.printf("RX seq=%u SpO2=%u%% HR=%u Dist=%umm Speed=%dmm/s checksum OK\n",
                p.seq, p.spo2, p.hr, p.dist_mm, p.speed_mms);
}
