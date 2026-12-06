#include <HX711.h>

const byte DOUT_PIN = 2;
const byte SCK_PIN = 3;
const byte SAMPLES = 8;
const float CAL_MASS_G = 35.0;

HX711 scale;
long zeroRaw, zeroSpread;
float countsPerGram = 0;
bool tared = false;

bool readBatch(long &average, long &spread) {
  long sum = 0, low = 8388607L, high = -8388608L;
  for (byte i = 0; i < SAMPLES; ++i) {
    if (!scale.wait_ready_timeout(1000, 1)) {
      Serial.println(F("HX711 timeout. Check power and D2/D3."));
      return false;
    }
    long raw = scale.read();
    if (raw == -8388608L || raw == 8388607L) {
      Serial.println(F("HX711 at limit. Check load and wiring."));
      return false;
    }
    sum += raw;
    if (raw < low) low = raw;
    if (raw > high) high = raw;
  }
  average = sum / SAMPLES;
  spread = high - low;
  return true;
}

void setup() {
  Serial.begin(115200);
  scale.begin(DOUT_PIN, SCK_PIN);
  Serial.println(F("Empty the platform and send t."));
  Serial.print(F("Then place the reference mass and send c. Reference (g): "));
  Serial.println(CAL_MASS_G, 1);
}

void loop() {
  char action = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 't' || ch == 'c') {
      action = ch;
      break;
    }
  }

  long raw, spread;
  if (!readBatch(raw, spread)) return;
  if (action == 't') {
    zeroRaw = raw;
    zeroSpread = spread;
    tared = true;
    Serial.println(F("Tare OK."));
  } else if (action == 'c') {
    if (!tared) {
      Serial.println(F("Empty the platform and send t first."));
      return;
    }
    long change = raw - zeroRaw;
    // A change smaller than the noise cannot give a useful calibration.
    if (labs(change) <= 4 * max(1L, max(zeroSpread, spread))) {
      Serial.println(F("Small or noisy change. Check mounting and try again."));
      return;
    }
    countsPerGram = change / CAL_MASS_G;
    Serial.println(F("Calibration OK. Try a different known mass."));
  }

  Serial.print(F("raw="));
  Serial.print(raw);
  if (countsPerGram != 0) {
    Serial.print(F("  mass="));
    Serial.print((raw - zeroRaw) / countsPerGram, 1);
    Serial.print(F(" g"));
  }
  Serial.println();
}
