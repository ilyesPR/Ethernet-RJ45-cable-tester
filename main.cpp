#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- Configuration ----------------
#define I2C_SDA       26
#define I2C_SCL       25
#define PCF_ADDR      0x27      // A0-A2 grounded
#define OLED_ADDR     0x3C
#define SCREEN_W      128
#define SCREEN_H      64

// Port A: wires 1..8 on ESP32 GPIOs
const uint8_t PORT_A[8] = {4, 5, 13, 14, 16, 17, 18, 19};

// Port B: wires 1..8, either on PCF8574 (P0..P7) or an ESP32 GPIO
struct BPin { bool onPcf; uint8_t pin; };
const BPin PORT_B[8] = {
  {true, 0}, {true, 1}, {true, 2}, {true, 6},
  {true, 7}, {true, 4}, {true, 5}, {false, 27}
};

// Known good cable types: A wire -> B wire (0-indexed)
// Expected mapping A wire -> B wire (0-indexed).
// Straight-through:
const uint8_t EXPECTED[8] = {0, 1, 2, 3, 4, 5, 6, 7};
// Crossover (uncomment to use):
// const uint8_t EXPECTED[8] = {2, 5, 0, 3, 4, 1, 6, 7};

enum WireState : uint8_t { WS_OK, WS_OPEN, WS_SHORT, WS_MISWIRED };

struct WireResult {
  WireState state;
  uint8_t   dest;     // for MISWIRED: the B wire actually reached
};

Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);
WireResult results[8];
bool pcfOk = false;

// ---------------- PCF8574 ----------------
bool pcfWrite(uint8_t v) {
  Wire.beginTransmission(PCF_ADDR);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

bool pcfRead(uint8_t &v) {
  if (Wire.requestFrom((uint8_t)PCF_ADDR, (uint8_t)1) != 1) return false;
  v = Wire.read();
  return true;
}

// ---------------- Cable test ----------------
// Returns bitmask of B wires currently reading LOW
uint8_t readPortBLow(bool &ok) {
  uint8_t pcfVal = 0xFF;
  ok = pcfRead(pcfVal);
  uint8_t mask = 0;
  for (uint8_t j = 0; j < 8; j++) {
    bool level = PORT_B[j].onPcf ? ((pcfVal >> PORT_B[j].pin) & 1)
                                 : digitalRead(PORT_B[j].pin);
    if (!level) mask |= (1 << j);
  }
  return mask;
}

uint8_t readPortALow() {
  uint8_t mask = 0;
  for (uint8_t i = 0; i < 8; i++)
    if (!digitalRead(PORT_A[i])) mask |= (1 << i);
  return mask;
}

void releaseAll() {
  for (uint8_t i = 0; i < 8; i++) pinMode(PORT_A[i], INPUT_PULLUP);
  for (uint8_t j = 0; j < 8; j++)
    if (!PORT_B[j].onPcf) pinMode(PORT_B[j].pin, INPUT_PULLUP);
  pcfWrite(0xFF);  // all PCF pins high = input with weak pull-up
}

// Returns number of faulty wires
uint8_t runTest() {
  uint8_t faults = 0;
  releaseAll();
  delayMicroseconds(300);

  for (uint8_t i = 0; i < 8; i++) {
    pinMode(PORT_A[i], OUTPUT);
    digitalWrite(PORT_A[i], LOW);
    delayMicroseconds(300);

    bool ok;
    uint8_t bLow = readPortBLow(ok);
    pcfOk = ok;
    uint8_t aLow = readPortALow() & ~(1 << i);   // other A wires pulled low = shorted on A side

    pinMode(PORT_A[i], INPUT_PULLUP);

    WireResult &r = results[i];
    r.dest = i;
    uint8_t expectBit = 1 << EXPECTED[i];

    if (aLow || __builtin_popcount(bLow) > 1) {
      r.state = WS_SHORT;
    } else if (bLow == 0) {
      r.state = WS_OPEN;
    } else if (bLow == expectBit) {
      r.state = WS_OK;
    } else {
      r.state = WS_MISWIRED;
      r.dest = __builtin_ctz(bLow);
    }
    if (r.state != WS_OK) faults++;
  }
  releaseAll();
  return faults;
}

// ---------------- Display ----------------
void drawResults(uint8_t faults) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 10); display.print('A');
  display.setCursor(0, 42); display.print('B');

  const int yTop = 12, yBot = 48;
  auto colX = [](uint8_t i) { return 18 + i * 14; };

  for (uint8_t i = 0; i < 8; i++) {
    int x = colX(i);
    display.setCursor(x - 2, 0);
    display.print(i + 1);

    int xb = colX(results[i].dest);
    switch (results[i].state) {
      case WS_OK:
        display.drawLine(x, yTop + 2, xb, yBot, SSD1306_WHITE);
        display.fillCircle(x, yTop + 2, 2, SSD1306_WHITE);
        display.fillCircle(x, yBot, 2, SSD1306_WHITE);
        break;
      case WS_OPEN:   // broken line with a gap
        display.drawLine(x, yTop + 2, x, yTop + 12, SSD1306_WHITE);
        display.drawLine(x, yBot - 10, x, yBot, SSD1306_WHITE);
        break;
      case WS_SHORT:  // line with an X in the middle
        display.drawLine(x, yTop + 2, x, yBot, SSD1306_WHITE);
        display.drawLine(x - 3, 27, x + 3, 33, SSD1306_WHITE);
        display.drawLine(x - 3, 33, x + 3, 27, SSD1306_WHITE);
        break;
      case WS_MISWIRED: // diagonal to the wrong destination
        display.drawLine(x, yTop + 2, xb, yBot, SSD1306_WHITE);
        display.drawRect(xb - 2, yBot - 2, 5, 5, SSD1306_WHITE);
        break;
    }
  }

  display.setCursor(0, 56);
  if (!pcfOk)          display.print("PCF8574 ERROR");
  else if (faults == 0) display.print("PASS - cable OK");
  else {
    uint8_t o = 0, s = 0, m = 0;
    for (auto &r : results) {
      if (r.state == WS_OPEN) o++;
      else if (r.state == WS_SHORT) s++;
      else if (r.state == WS_MISWIRED) m++;
    }
    display.printf("FAIL O:%u S:%u M:%u", o, s, m);
  }
  display.display();
}

// ---------------- Main ----------------
void printSerial(uint8_t faults) {
  static const char *names[] = {"OK", "OPEN", "SHORT", "MISWIRED"};
  Serial.println(faults ? "---- FAIL ----" : "---- PASS ----");
  for (uint8_t i = 0; i < 8; i++) {
    Serial.printf("Wire %u: %s", i + 1, names[results[i].state]);
    if (results[i].state == WS_MISWIRED) Serial.printf(" -> %u", results[i].dest + 1);
    Serial.println();
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("SSD1306 init failed");
  }
  display.clearDisplay();
  display.display();

  pcfOk = pcfWrite(0xFF);
  releaseAll();
}

void loop() {
  static uint32_t lastSig = 0xFFFFFFFF;

  uint8_t faults = runTest();
  drawResults(faults);

  // Only print to serial when the result changes
  uint32_t sig = 0;
  for (uint8_t i = 0; i < 8; i++)
    sig = sig * 31 + results[i].state * 8 + results[i].dest;
  if (sig != lastSig) { printSerial(faults); lastSig = sig; }

  delay(300);
}