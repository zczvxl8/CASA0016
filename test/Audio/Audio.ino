#include <SoftwareSerial.h>

// UNO RX on A0, TX on A1. The module uses 9600 baud.
SoftwareSerial player(A0, A1);
const byte TEST_VOLUME = 15;  // 0 to 30

void sendCommand(byte command, byte value) {
  // Each command used here fits in the low parameter byte.
  byte packet[] = {0x7E, 0xFF, 0x06, command, 0, 0, value, 0, 0, 0xEF};
  uint16_t checksum = 0;
  for (byte i = 1; i <= 6; ++i) checksum -= packet[i];
  packet[7] = highByte(checksum);
  packet[8] = lowByte(checksum);
  player.write(packet, sizeof(packet));
}

void setup() {
  Serial.begin(115200);
  player.begin(9600);
  delay(2500);  // Allow the card to mount after power-up.
  sendCommand(0x09, 2);  // Select microSD.
  delay(300);
  sendCommand(0x06, TEST_VOLUME);
  delay(150);
  Serial.println(F("Audio test: send 1, 2, 3 or 4, one at a time."));
}

void loop() {
  if (!Serial.available()) return;
  char key = Serial.read();
  if (key < '1' || key > '4') return;

  sendCommand(0x12, key - '0');  // /mp3/0001.mp3 through /mp3/0004.mp3
  Serial.print(F("Requested /mp3/000"));
  Serial.print(key);
  Serial.println(F(".mp3"));
}
