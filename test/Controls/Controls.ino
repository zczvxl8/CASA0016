const byte ENCODER_A = 7;
const byte ENCODER_B = 8;
const byte BUTTON = 9;
const byte VOLUME = A3;

// Index by the previous and current A/B bits. Back-and-forth edges cancel.
const int8_t edgeChange[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};
byte previousAB;
long encoderEdges = 0;
bool lastButton, stableButton;
unsigned int presses = 0;
unsigned long buttonChangedAt = 0, lastReport = 0;

byte readEncoder() {
  return (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
}

void setup() {
  Serial.begin(115200);
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  pinMode(BUTTON, INPUT_PULLUP);
  previousAB = readEncoder();
  lastButton = stableButton = digitalRead(BUTTON);
  Serial.println(F("Turn the encoder, press it, then turn the volume knob."));
}

void loop() {
  byte currentAB = readEncoder();
  encoderEdges += edgeChange[(previousAB << 2) | currentAB];
  previousAB = currentAB;

  unsigned long now = millis();
  bool button = digitalRead(BUTTON);
  if (button != lastButton) {
    lastButton = button;
    buttonChangedAt = now;
  }
  if (button != stableButton && now - buttonChangedAt >= 25) {
    stableButton = button;
    if (button == LOW) ++presses;
  }

  if (now - lastReport < 250) return;
  lastReport = now;
  int sum = 0;
  for (byte i = 0; i < 4; ++i) sum += analogRead(VOLUME);
  Serial.print(F("edges="));
  Serial.print(encoderEdges);
  Serial.print(F("  presses="));
  Serial.print(presses);
  Serial.print(F("  button="));
  Serial.print(stableButton == LOW ? F("down") : F("up"));
  Serial.print(F("  A3="));
  Serial.println(sum / 4);
}
