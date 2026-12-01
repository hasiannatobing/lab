// I2C link test for two Seeed XIAO RP2350 boards
// Core: "Raspberry Pi Pico/RP2040/RP2350" by Earle Philhower (arduino-pico)
//
// Flash the SAME sketch on BOTH boards. Open a Serial Monitor (115200 baud)
// for each board (both need their own USB cable).
//
// Serial commands (type a letter + Enter):
//   S = become SLAVE (receiver)  -> do this on board B first
//   M = become MASTER (sender)   -> then do this on board A
//   I = stop (idle)
//   X = scan the link bus (only works in MASTER mode)
// The yellow user LED toggles on every packet sent (master) / received (slave).
//   ? = show current role
//
// If the master prints "OK" and the slave prints the values, your wiring works.

#include <Wire.h>

// ---------------- Link bus pin selection ----------------
// Option A          : D4 = GPIO6 (SDA), D5 = GPIO7 (SCL)  -> I2C1 -> Wire1
// Option B (default): D6 = GPIO0 (SDA), D7 = GPIO1 (SCL)  -> I2C0 -> Wire
//   Link on D6/D7 keeps D4/D5 free for each board's own MAX30102.
#define LINK_BUS   Wire
#define LINK_SDA   0
#define LINK_SCL   1
#define SLAVE_ADDR 0x42

TwoWire &link = LINK_BUS;

// ---------------- Test packet (same layout you can reuse in the lab) -------
struct __attribute__((packed)) Packet {
  uint8_t  start;      // always 0xA5
  uint8_t  seq;        // increments every packet -> detects lost packets
  uint8_t  spo2;       // %
  uint8_t  hr;         // bpm
  uint16_t dist_mm;    // distance in mm
  int16_t  speed_mms;  // speed in mm/s
  uint8_t  checksum;   // XOR of all previous bytes
};

enum Role { IDLE, MASTER, SLAVE };
Role role = IDLE;

volatile bool    gotPacket = false;
volatile int     rxLen = 0;
volatile uint8_t rxBuf[sizeof(Packet)];

uint8_t xorSum(const uint8_t *p, size_t n) {
  uint8_t c = 0;
  while (n--) c ^= *p++;
  return c;
}

// Runs in interrupt context: only copy bytes, no Serial prints here.
void onReceive(int) {
  int i = 0;
  while (link.available()) {
    uint8_t b = link.read();
    if (i < (int)sizeof(Packet)) rxBuf[i] = b;
    i++;
  }
  rxLen = i;
  gotPacket = true;
}

void stopLink() {
  if (role != IDLE) link.end();
  role = IDLE;
}

void becomeMaster() {
  stopLink();
  link.setSDA(LINK_SDA);
  link.setSCL(LINK_SCL);
  link.begin();
  link.setClock(100000);  // 100 kHz is the safest for breadboard wiring
  role = MASTER;
  Serial.println("Role: MASTER - sending a packet every 500 ms");
}

void becomeSlave() {
  stopLink();
  link.setSDA(LINK_SDA);
  link.setSCL(LINK_SCL);
  link.onReceive(onReceive);
  link.begin(SLAVE_ADDR);
  role = SLAVE;
  Serial.print("Role: SLAVE at address 0x");
  Serial.println(SLAVE_ADDR, HEX);
}

void scanBus() {
  if (role != MASTER) { Serial.println("Scan needs MASTER mode (type M first)"); return; }
  Serial.println("Scanning...");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    link.beginTransmission(a);
    if (link.endTransmission() == 0) {
      Serial.print("  device at 0x");
      Serial.println(a, HEX);
      found++;
    }
  }
  if (!found) Serial.println("  nothing found -> check SDA/SCL/GND wiring and pull-ups");
}

void sendTestPacket() {
  static uint8_t seq = 0;
  Packet p;
  p.start     = 0xA5;
  p.seq       = seq;
  p.spo2      = 95 + (seq % 4);
  p.hr        = 70 + (seq % 10);
  p.dist_mm   = 1000 + seq;
  p.speed_mms = -50 + (seq % 100);
  p.checksum  = xorSum((uint8_t *)&p, sizeof(Packet) - 1);

  link.beginTransmission(SLAVE_ADDR);
  link.write((uint8_t *)&p, sizeof(Packet));
  uint8_t err = link.endTransmission();

  Serial.print("TX seq=");
  Serial.print(seq);
  Serial.print("  SpO2="); Serial.print(p.spo2);
  Serial.print("%  HR=");  Serial.print(p.hr);
  Serial.print("  Dist="); Serial.print(p.dist_mm);
  Serial.print("mm  Speed="); Serial.print(p.speed_mms);
  Serial.print("mm/s");
  switch (err) {
    case 0:  Serial.println("  -> sent OK"); digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); break;
    case 2:  Serial.println("  FAIL: address NACK (slave not answering - wiring, GND, pull-ups, or other board not in S mode)"); break;
    case 3:  Serial.println("  FAIL: data NACK"); break;
    case 5:  Serial.println("  FAIL: timeout (SDA/SCL stuck low? check for shorts / swapped wires)"); break;
    default: Serial.print("  FAIL: error "); Serial.println(err); break;
  }
  seq++;
}

void handleSlave() {
  if (!gotPacket) return;
  noInterrupts();
  int len = rxLen;
  Packet p;
  memcpy(&p, (const void *)rxBuf, sizeof(Packet));
  gotPacket = false;
  interrupts();

  static int lastSeq = -1;
  if (len != (int)sizeof(Packet)) { Serial.print("RX bad length: "); Serial.println(len); return; }
  if (p.start != 0xA5)            { Serial.println("RX bad start byte"); return; }
  if (p.checksum != xorSum((uint8_t *)&p, sizeof(Packet) - 1)) { Serial.println("RX checksum ERROR"); return; }

  if (lastSeq >= 0 && p.seq != (uint8_t)(lastSeq + 1)) {
    Serial.print("  (lost packets before seq ");
    Serial.print(p.seq);
    Serial.println(")");
  }
  lastSeq = p.seq;
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));  // blink on every good packet

  Serial.print("RX seq="); Serial.print(p.seq);
  Serial.print("  SpO2=");  Serial.print(p.spo2);
  Serial.print("%  HR=");   Serial.print(p.hr);
  Serial.print("  Dist=");  Serial.print(p.dist_mm);
  Serial.print("mm  Speed="); Serial.print(p.speed_mms);
  Serial.println("mm/s  checksum OK");
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  delay(1500);
  Serial.println("I2C link test. Commands: S=slave, M=master, X=scan, ?=status");
}

void loop() {
  if (Serial.available()) {
    char c = toupper(Serial.read());
    if (c == 'M') becomeMaster();
    else if (c == 'S') becomeSlave();
    else if (c == 'I') { stopLink(); Serial.println("Role: IDLE (stopped)"); }
    else if (c == 'X') scanBus();
    else if (c == '?') Serial.println(role == MASTER ? "MASTER" : role == SLAVE ? "SLAVE" : "IDLE");
  }

  if (role == MASTER) {
    static unsigned long last = 0;
    if (millis() - last >= 500) { last = millis(); sendTestPacket(); }
  } else if (role == SLAVE) {
    handleSlave();
  }
}
