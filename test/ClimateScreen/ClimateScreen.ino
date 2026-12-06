// UNO R3: DHT22 data on D4, OLED SDA on A4, SCK/SCL on A5.
#include <Wire.h>
#include <DHT.h>
#include <U8g2lib.h>

DHT sensor(4, DHT22);
U8G2_SH1106_128X64_NONAME_1_HW_I2C screen(U8G2_R0, U8X8_PIN_NONE);
bool screenFound = false;

bool respondsAt(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  sensor.begin();
  Wire.begin();
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(25000, true);
#endif

  uint8_t address = 0;
  if (respondsAt(0x3C)) address = 0x3C;
  else if (respondsAt(0x3D)) address = 0x3D;
  screenFound = address != 0;
  if (screenFound) {
    screen.setI2CAddress(address << 1);  // U8g2 takes the shifted address.
    screen.begin();
    screen.setFont(u8g2_font_6x10_tf);
    Serial.print(F("OLED address: 0x"));
    Serial.println(address, HEX);
  } else {
    Serial.println(F("No OLED at 0x3C or 0x3D. Check A4/A5 and power."));
  }
}

void loop() {
  delay(2500);
  float temp = sensor.readTemperature();
  float rh = sensor.readHumidity();
  bool valid = !isnan(temp) && !isnan(rh) && temp >= -40 && temp <= 80 &&
               rh >= 0 && rh <= 100;

  if (valid) {
    Serial.print(temp, 1);
    Serial.print(F(" C   "));
    Serial.print(rh, 1);
    Serial.println(F(" %RH"));
  } else {
    Serial.println(F("DHT22 read error. Check D4, power and pull-up."));
  }

  if (!screenFound) return;
  screen.firstPage();
  do {
    screen.drawFrame(0, 0, 128, 64);  // The full outline should be visible.
    screen.drawStr(6, 14, "HydraSense");
    screen.setCursor(6, 33);
    if (valid) {
      screen.print(F("Temp: "));
      screen.print(temp, 1);
      screen.print(F(" C"));
      screen.setCursor(6, 51);
      screen.print(F("RH:   "));
      screen.print(rh, 1);
      screen.print(F(" %"));
    } else {
      screen.print(F("DHT22 read error"));
    }
  } while (screen.nextPage());
}
