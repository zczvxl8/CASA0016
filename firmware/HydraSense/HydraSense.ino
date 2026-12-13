#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>
#include <math.h>
#include <stdint.h>
#include <Wire.h>
#include <SoftwareSerial.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>
#include <stdio.h>

struct __attribute__((packed)) User {
  uint16_t cup10;
  uint8_t age, sex, kg, activity;
  uint16_t goal, intake;
  uint8_t hours;
};

struct ScaleCal {
  int32_t zero;
  float factor;
};

enum Page : uint8_t {
  ZERO, MASS, LOAD, SAMPLE, CLEAR_PAN, PEOPLE, CUP, AGE, SEX, WEIGHT, ACTIVITY,
  SAVE_AS, SAVED_ID, SELECT_REPLACE, CONFIRM_REPLACE, RETURNING, PLACE, HOURS,
  TARGET, MONITOR, MENU, SWITCH, NEW_VISIT, SCALE_MENU, AUDIO_TEST, SCALE_INFO, HANDOFF
};

uint16_t storageCrcByte(uint16_t crc, uint8_t value);
uint16_t storageCrcAt(uint16_t addr, uint8_t tag, uint8_t bytes);
int8_t storageNewest(uint16_t base, uint8_t pages, uint8_t tag, uint8_t bytes, uint8_t &seq);
bool storageRead(uint16_t base, uint8_t pages, uint8_t tag, void *dest, uint8_t bytes);
void storageWrite(uint16_t base, uint8_t pages, uint8_t tag, const void *src, uint8_t bytes);
bool storageValidUser(const User &u);
bool storageValidScale(const ScaleCal &s);
bool readUser(uint8_t slot, User &user);
void writeUser(uint8_t slot, const User &user);
void saveScale(const ScaleCal &s);
bool storageLegacyTag(int addr, uint32_t expected);
void storageImportLegacyUser();
bool loadScale(ScaleCal &s);
void storageReadSettings(uint8_t data[2]);
int8_t lastUser();
void setLastUser(int8_t slot);
uint8_t readOptions();
void writeOptions(uint8_t options);
uint8_t readAB();
void initControls();
int8_t takeSteps();
uint8_t takePress();
bool readRaw(long &value);
uint16_t dhtPulse(bool high);
bool readClimate(float &t, float &rh);
void initDisplay();
bool selectPage(uint8_t row);
bool renderPage(uint8_t row, const char *line, uint8_t percent);
void screenBegin();
void screenText(uint8_t row, const char *text);
void screenBar(uint8_t row, uint8_t percent);
void screenEnd();
void dfCommand(uint8_t command, uint16_t data);
void voice(uint8_t track);
uint16_t readVolumePot();
uint8_t potLevel(uint16_t raw);
void hwPoll();
void hwBegin();
void go(Page next);
void message(const __FlashStringHelper *msg);
void clearWindow();
bool presentScale();
int32_t sampleSpan();
bool stillWeight(float &grams);
void forgetBaseline();
void savePerson();
void refreshUsers();
uint8_t peopleCount();
int8_t listedSlot(uint8_t index);
void choosePerson();
void requestCup(bool askGoal);
void newPerson();
void makeProfile(int8_t newSlot);
bool climateForGoal();
float turnover(uint8_t age, uint8_t sex, uint8_t kg, uint8_t activity, float t, float h);
float planningRatio();
uint16_t suggestGoal(uint8_t hours);
void updateClimate();
void startMonitoring(float gross);
void recordReading(int32_t raw);
void beginSampling(bool withMass);
void captureFailed(const __FlashStringHelper *reason);
void captureRaw(int32_t raw);
void sampleArrived(int32_t raw);
void pollWeight();
unsigned long reminderStep();
uint8_t currentStage();
void initLights();
void setLight(uint8_t level);
bool feedbackReady();
void updateLights();
uint32_t roundDurationMs();
uint32_t roundRemainingMs();
void checkRound();
void checkReminder();
void openActions();
uint8_t cycleValue(uint8_t old, int8_t delta, uint8_t count);
void turn(int8_t delta);
void selectListed();
void captureCup();
void pickReturn();
void actionSelected();
void click();
void cancel();
void lineF(uint8_t row, const __FlashStringHelper *s);
void numberLine(uint8_t row, const __FlashStringHelper *format, unsigned int value);
void userLine(uint8_t row, int8_t id);
const __FlashStringHelper *menuName();
void showMonitor();
void drawPage();
void setup();
void loop();

static_assert(sizeof(User) == 11 && sizeof(ScaleCal) == 8, "EEPROM record size");

const uint16_t storeScaleBase = 96, storeSettingsBase = 128, storeUserBase = 160;
const uint8_t storePageSize = 16, storeUserPages = 13, storeUsers = 4;
const uint8_t storeScaleTag = 0xB1, storeSettingsTag = 0xB2, storeFirstUserTag = 0xB4;
static_assert(storeUserBase + storeUsers * storeUserPages * storePageSize <= 1024, "UNO EEPROM capacity");

uint16_t storageCrcByte(uint16_t crc, uint8_t value) {
  crc ^= (uint16_t)value << 8;
  for (uint8_t bit = 0; bit < 8; ++bit)
    crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  return crc;
}

uint16_t storageCrcAt(uint16_t addr, uint8_t tag, uint8_t bytes) {
  uint16_t crc = storageCrcByte(0xffff, tag);
  for (uint8_t i = 1; i < bytes + 2; ++i) crc = storageCrcByte(crc, EEPROM.read(addr + i));
  return crc;
}

int8_t storageNewest(uint16_t base, uint8_t pages, uint8_t tag, uint8_t bytes, uint8_t &seq) {
  int8_t best = -1;
  seq = 0;
  for (uint8_t i = 0; i < pages; ++i) {
    uint16_t addr = base + i * storePageSize;
    if (EEPROM.read(addr) != tag) continue;
    uint16_t expected = EEPROM.read(addr + 14) | ((uint16_t)EEPROM.read(addr + 15) << 8);
    if (storageCrcAt(addr, tag, bytes) != expected) continue;
    uint8_t candidate = EEPROM.read(addr + 1);
    if (best < 0 || (uint8_t)(candidate - seq) < 128) {
      best = i;
      seq = candidate;
    }
  }
  return best;
}

bool storageRead(uint16_t base, uint8_t pages, uint8_t tag, void *dest, uint8_t bytes) {
  uint8_t seq;
  int8_t index = storageNewest(base, pages, tag, bytes, seq);
  if (index < 0) return false;
  uint16_t addr = base + index * storePageSize + 2;
  uint8_t *out = (uint8_t *)dest;
  for (uint8_t i = 0; i < bytes; ++i) out[i] = EEPROM.read(addr + i);
  return true;
}

void storageWrite(uint16_t base, uint8_t pages, uint8_t tag, const void *src, uint8_t bytes) {
  uint8_t seq;
  int8_t index = storageNewest(base, pages, tag, bytes, seq);
  const uint8_t *payload = (const uint8_t *)src;
  if (index >= 0) {
    uint16_t prev = base + index * storePageSize + 2;
    uint8_t i = 0;
    while (i < bytes && payload[i] == EEPROM.read(prev + i)) ++i;
    if (i == bytes) return;
  }
  uint8_t next = index + 1;
  if (next == pages) next = 0;
  uint16_t addr = base + next * storePageSize;
  EEPROM.update(addr, 0);
  ++seq;
  EEPROM.update(addr + 1, seq);
  uint16_t crc = storageCrcByte(storageCrcByte(0xffff, tag), seq);
  for (uint8_t i = 0; i < bytes; ++i) {
    EEPROM.update(addr + 2 + i, payload[i]);
    crc = storageCrcByte(crc, payload[i]);
  }
  EEPROM.update(addr + 14, (uint8_t)crc);
  EEPROM.update(addr + 15, (uint8_t)(crc >> 8));
  EEPROM.update(addr, tag);
}

bool storageValidUser(const User &u) {
  return u.cup10 >= 150 && u.cup10 <= 7000 && u.age >= 18 && u.age <= 90 &&
         u.sex <= 1 && u.kg >= 35 && u.kg <= 200 && u.activity <= 2 &&
         (u.hours ? u.hours <= 8 && u.goal >= 50 && u.goal <= 2000 : u.goal == 0 && u.intake == 0);
}

bool storageValidScale(const ScaleCal &s) {
  return s.zero > -8388608L && s.zero < 8388607L && isfinite(s.factor) && fabs(s.factor) > 0.000001f;
}

bool readUser(uint8_t slot, User &user) {
  if (slot >= storeUsers) return false;
  return storageRead(storeUserBase + slot * storeUserPages * storePageSize, storeUserPages,
                     storeFirstUserTag + slot, &user, sizeof(user)) && storageValidUser(user);
}

void writeUser(uint8_t slot, const User &user) {
  if (slot >= storeUsers || !storageValidUser(user)) return;
  storageWrite(storeUserBase + slot * storeUserPages * storePageSize, storeUserPages,
               storeFirstUserTag + slot, &user, sizeof(user));
}

void saveScale(const ScaleCal &s) {
  if (storageValidScale(s)) storageWrite(storeScaleBase, 2, storeScaleTag, &s, sizeof(s));
}

bool storageLegacyTag(int addr, uint32_t expected) {
  uint32_t value;
  EEPROM.get(addr, value);
  return value == expected;
}

void storageImportLegacyUser() {
  User u = {};
  if (readUser(0, u) || !storageLegacyTag(16, 0x48535032UL) || !storageLegacyTag(64, 0x48534332UL)) return;
  float old[5], cup;
  EEPROM.get(20, old);
  EEPROM.get(68, cup);
  if (!(old[0] >= 18 && old[0] <= 90 && (old[1] == 0 || old[1] == 1) &&
        old[2] >= 35 && old[2] <= 200 && old[3] >= 1.2f && old[3] <= 2.2f &&
        old[4] >= 50 && old[4] <= 3000 && cup >= 15 && cup <= 700)) return;
  u.cup10 = (uint16_t)(cup * 10.0f + 0.5f);
  u.age = (uint8_t)(old[0] + 0.5f);
  u.sex = (uint8_t)old[1];
  u.kg = (uint8_t)(old[2] + 0.5f);
  u.activity = old[3] < 1.625f ? 0 : (old[3] < 1.875f ? 1 : 2);
  writeUser(0, u);
}

bool loadScale(ScaleCal &s) {
  if (storageRead(storeScaleBase, 2, storeScaleTag, &s, sizeof(s)) && storageValidScale(s)) return true;
  if (!storageLegacyTag(0, 0x48434132UL) || !storageLegacyTag(48, 0x48535A32UL)) return false;
  EEPROM.get(4, s.factor);
  EEPROM.get(52, s.zero);
  if (!storageValidScale(s)) return false;
  storageImportLegacyUser();
  saveScale(s);
  return true;
}

void storageReadSettings(uint8_t data[2]) {
  if (storageRead(storeSettingsBase, 2, storeSettingsTag, data, 2) &&
      (data[0] < storeUsers || data[0] == 255) && data[1] <= 3) return;
  data[0] = 255;
  data[1] = 1;
  if (storageLegacyTag(80, 0x48534F31UL)) {
    uint8_t demo = EEPROM.read(84), voice = EEPROM.read(85);
    if (demo <= 1 && voice <= 1) data[1] = (uint8_t)((demo << 1) | voice);
  }
}

int8_t lastUser() {
  uint8_t data[2];
  storageReadSettings(data);
  return data[0] < storeUsers ? (int8_t)data[0] : -1;
}

void setLastUser(int8_t slot) {
  if (slot < -1 || slot >= storeUsers) return;
  uint8_t data[2];
  storageReadSettings(data);
  data[0] = (uint8_t)slot;
  storageWrite(storeSettingsBase, 2, storeSettingsTag, data, 2);
}

uint8_t readOptions() {
  uint8_t data[2];
  storageReadSettings(data);
  return data[1];
}

void writeOptions(uint8_t options) {
  uint8_t data[2];
  storageReadSettings(data);
  data[1] = options & 3;
  storageWrite(storeSettingsBase, 2, storeSettingsTag, data, 2);
}

#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000UL
#error Select Arduino Uno with ATmega328P running at 16 MHz.
#endif

const bool OLED_IS_SH1106 = true;
const uint8_t ENCODER_EDGES_PER_CLICK = 4;
const bool REVERSE_ENCODER = false;
const bool REVERSE_VOLUME = false;

static const uint8_t tinyFont[95][5] PROGMEM = {
  {0,0,0,0,0},
  {0,0,95,0,0},
  {0,7,0,7,0},
  {20,127,20,127,20},
  {36,42,127,42,18},
  {35,19,8,100,98},
  {54,73,86,32,80},
  {0,5,3,0,0},
  {0,28,34,65,0},
  {0,65,34,28,0},
  {20,8,62,8,20},
  {8,8,62,8,8},
  {0,80,48,0,0},
  {8,8,8,8,8},
  {0,96,96,0,0},
  {32,16,8,4,2},
  {62,81,73,69,62},
  {0,66,127,64,0},
  {66,97,81,73,70},
  {33,65,69,75,49},
  {24,20,18,127,16},
  {39,69,69,69,57},
  {60,74,73,73,48},
  {1,113,9,5,3},
  {54,73,73,73,54},
  {6,73,73,41,30},
  {0,54,54,0,0},
  {0,86,54,0,0},
  {8,20,34,65,0},
  {20,20,20,20,20},
  {0,65,34,20,8},
  {2,1,81,9,6},
  {62,65,93,85,94},
  {126,17,17,17,126},
  {127,73,73,73,54},
  {62,65,65,65,34},
  {127,65,65,34,28},
  {127,73,73,73,65},
  {127,9,9,9,1},
  {62,65,73,73,122},
  {127,8,8,8,127},
  {0,65,127,65,0},
  {32,64,65,63,1},
  {127,8,20,34,65},
  {127,64,64,64,64},
  {127,2,12,2,127},
  {127,4,8,16,127},
  {62,65,65,65,62},
  {127,9,9,9,6},
  {62,65,81,33,94},
  {127,9,25,41,70},
  {38,73,73,73,50},
  {1,1,127,1,1},
  {63,64,64,64,63},
  {31,32,64,32,31},
  {127,32,24,32,127},
  {99,20,8,20,99},
  {3,4,120,4,3},
  {97,81,73,69,67},
  {0,127,65,65,0},
  {2,1,81,9,6},
  {0,65,65,127,0},
  {4,2,1,2,4},
  {64,64,64,64,64},
  {0,1,2,4,0},
  {32,84,84,84,120},
  {127,72,68,68,56},
  {56,68,68,68,32},
  {56,68,68,72,127},
  {56,84,84,84,24},
  {8,126,9,1,2},
  {12,82,82,82,62},
  {127,8,4,4,120},
  {0,68,125,64,0},
  {32,64,68,61,0},
  {127,16,40,68,0},
  {0,65,127,64,0},
  {124,4,24,4,120},
  {124,8,4,4,120},
  {56,68,68,68,56},
  {124,20,20,20,8},
  {8,20,20,24,124},
  {124,8,4,4,8},
  {72,84,84,84,36},
  {4,63,68,64,32},
  {60,64,64,32,124},
  {28,32,64,32,28},
  {60,64,48,64,60},
  {68,40,16,40,68},
  {12,80,80,80,60},
  {68,100,84,76,68},
  {0,8,54,65,0},
  {0,0,127,0,0},
  {0,65,54,8,0},
  {8,4,8,16,8},
};

static const int8_t transitions[16] PROGMEM = {
   0,-1, 1, 0, 1, 0, 0,-1, -1, 0, 0, 1, 0, 1,-1, 0
};
volatile int8_t knobSteps = 0;
volatile uint8_t switchEvents = 0;
uint8_t encPrev = 0;
int8_t encPartial = 0;
bool swStable = HIGH, swLong = false;
uint8_t swDebounce = 0;
uint16_t swHold = 0;
uint8_t readAB() { return ((PIND & _BV(PD7)) ? 2 : 0) | ((PINB & _BV(PB0)) ? 1 : 0); }
ISR(TIMER2_COMPA_vect) {
  uint8_t ab = readAB();
  if (ab != encPrev) {
    if ((ab ^ encPrev) == 3) encPartial = 0;
    else {
      int8_t d = (int8_t)pgm_read_byte(&transitions[(encPrev << 2) | ab]);
      encPartial += REVERSE_ENCODER ? -d : d;
      if (encPartial >= ENCODER_EDGES_PER_CLICK) {
        if (knobSteps < 32) ++knobSteps;
        encPartial = 0;
      } else if (encPartial <= -(int8_t)ENCODER_EDGES_PER_CLICK) {
        if (knobSteps > -32) --knobSteps;
        encPartial = 0;
      }
    }
    encPrev = ab;
  }
  bool raw = (PINB & _BV(PB1)) != 0;
  if (raw == swStable) swDebounce = 0;
  else if (++swDebounce >= 30) {
    swStable = raw; swDebounce = 0;
    if (!raw) { swHold = 0; swLong = false; }
    else if (!swLong) switchEvents |= 1;
  }
  if (!swStable && !raw && !swLong) {
    if (++swHold >= 3000) { swLong = true; switchEvents |= 2; }
  }
}
void initControls() {
  pinMode(7, INPUT_PULLUP); pinMode(8, INPUT_PULLUP);
  pinMode(9, INPUT_PULLUP); pinMode(A3, INPUT);
  encPrev = readAB();
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    TCCR2A = _BV(WGM21); TCCR2B = 0; TCNT2 = 0;
    OCR2A = 249; TIFR2 = _BV(OCF2A); TIMSK2 = _BV(OCIE2A);
    TCCR2B = _BV(CS22);
  }
}

int8_t takeSteps() {
  int8_t value;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    value = knobSteps;
    knobSteps = 0;
  }
  return value;
}

uint8_t takePress() {
  uint8_t events;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    events = switchEvents;
    switchEvents = 0;
  }
  return events & 2 ? 2 : events & 1;
}

bool readRaw(long &value) {
  if (PIND & _BV(PD2)) return false;
  uint32_t raw = 0;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    for (uint8_t i = 0; i < 24; ++i) {
      PORTD |= _BV(PD3);
      delayMicroseconds(1);
      raw = (raw << 1) | ((PIND & _BV(PD2)) != 0);
      PORTD &= (uint8_t)~_BV(PD3);
      delayMicroseconds(1);
    }
    PORTD |= _BV(PD3);
    delayMicroseconds(1);
    PORTD &= (uint8_t)~_BV(PD3);
  }
  if (raw & 0x800000UL) raw |= 0xff000000UL;
  value = (int32_t)raw;
  return true;
}

uint16_t dhtPulse(bool high) {
  uint16_t start = TCNT1;
  while (((PIND & _BV(PD4)) != 0) == high) {
    if ((uint16_t)(TCNT1 - start) > 260) return 0xffff;
  }
  return (uint16_t)(TCNT1 - start);
}

bool readClimate(float &t, float &rh) {
  PORTD &= (uint8_t)~_BV(PD4);
  DDRD |= _BV(DDD4);
  delay(2);
  bool ack;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    DDRD &= (uint8_t)~_BV(DDD4);
    PORTD |= _BV(PD4);
    ack = dhtPulse(false) != 0xffff && dhtPulse(true) != 0xffff &&
          dhtPulse(false) != 0xffff && dhtPulse(true) != 0xffff;
  }
  if (!ack) return false;
  uint8_t bytes[5] = {};
  for (uint8_t i = 0; i < 40; ++i) {
    uint16_t low, high;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      low = dhtPulse(false);
      high = dhtPulse(true);
    }
    if (low == 0xffff || high == 0xffff) return false;
    bytes[i >> 3] = (uint8_t)((bytes[i >> 3] << 1) | (high > 100));
  }
  if ((uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]) != bytes[4]) return false;
  uint16_t humidity10 = ((uint16_t)bytes[0] << 8) | bytes[1];
  int16_t temperature10 = ((uint16_t)(bytes[2] & 0x7f) << 8) | bytes[3];
  if (bytes[2] & 0x80) temperature10 = -temperature10;
  if (humidity10 > 1000 || temperature10 < -400 || temperature10 > 800) return false;
  t = temperature10 * 0.1f;
  rh = humidity10 * 0.1f;
  return true;
}

uint8_t oledAddress = 0;
uint8_t writtenRows = 0, rowType[8] = {};
char textCache[8][21];

void initDisplay() {
  Wire.begin();
  Wire.setClock(400000);
#if defined(WIRE_HAS_TIMEOUT)
  Wire.setWireTimeout(5000, true);
#endif
  for (uint8_t a = 0x3c; a <= 0x3d; ++a) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { oledAddress = a; break; }
  }
  if (!oledAddress) return;
  static const uint8_t setupSH[] PROGMEM = {
    0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,0xad,0x8b,0xa1,0xc8,
    0xda,0x12,0x81,0x9f,0xd9,0x1f,0xdb,0x40,0x33,0xa4,0xa6
  };
  static const uint8_t setupSSD[] PROGMEM = {
    0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,0x8d,0x14,0x20,0x02,0xa1,
    0xc8,0xda,0x12,0x81,0xcf,0xd9,0xf1,0xdb,0x40,0x2e,0xa4,0xa6
  };
  const uint8_t *commands = OLED_IS_SH1106 ? setupSH : setupSSD;
  uint8_t count = OLED_IS_SH1106 ? sizeof setupSH : sizeof setupSSD;
  Wire.beginTransmission(oledAddress);
  Wire.write((uint8_t)0);
  for (uint8_t i = 0; i < count; ++i) Wire.write(pgm_read_byte(commands + i));
  if (Wire.endTransmission() != 0) { oledAddress = 0; return; }
}

bool selectPage(uint8_t row) {
  Wire.beginTransmission(oledAddress);
  Wire.write((uint8_t)0);
  Wire.write((uint8_t)(0xb0 | row));
  Wire.write((uint8_t)(OLED_IS_SH1106 ? 0x02 : 0x00));
  Wire.write((uint8_t)0x10);
  return Wire.endTransmission() == 0;
}

bool renderPage(uint8_t row, const char *line, uint8_t percent) {
  if (!oledAddress || !selectPage(row)) return false;
  uint8_t fill = (uint16_t)126 * percent / 100;
  for (uint8_t block = 0; block < 8; ++block) {
    Wire.beginTransmission(oledAddress);
    Wire.write((uint8_t)0x40);
    for (uint8_t i = 0; i < 16; ++i) {
      uint8_t x = block * 16 + i;
      uint8_t dots = 0;
      if (!line) {
        dots = (x == 0 || x == 127 || x <= fill) ? 0x7e : 0x42;
      } else if (x < 126 && x % 6 < 5) {
        uint8_t ch = line[x / 6];
        if (ch < 32 || ch > 126) ch = '?';
        dots = pgm_read_byte(&tinyFont[ch - 32][x % 6]);
      }
      Wire.write(dots);
    }
    if (Wire.endTransmission() != 0) return false;
  }
  return true;
}

void screenBegin() { writtenRows = 0; }

void screenText(uint8_t row, const char *text) {
  if (row >= 8 || !oledAddress) return;
  writtenRows |= _BV(row);
  char padded[21];
  uint8_t n = 0;
  while (n < sizeof padded && text[n]) { padded[n] = text[n]; ++n; }
  memset(padded + n, ' ', sizeof padded - n);
  if (rowType[row] == 1 && !memcmp(textCache[row], padded, sizeof padded)) return;
  if (renderPage(row, padded, 0)) {
    memcpy(textCache[row], padded, sizeof padded);
    rowType[row] = 1;
  } else {
    rowType[row] = 0;
  }
}

void screenBar(uint8_t row, uint8_t percent) {
  if (row >= 8 || !oledAddress) return;
  if (percent > 100) percent = 100;
  writtenRows |= _BV(row);
  if (rowType[row] == 2 && (uint8_t)textCache[row][0] == percent) return;
  if (renderPage(row, nullptr, percent)) {
    rowType[row] = 2;
    textCache[row][0] = percent;
  } else {
    rowType[row] = 0;
  }
}

void screenEnd() {
  for (uint8_t row = 0; row < 8; ++row) {
    if (!(writtenRows & _BV(row))) screenText(row, "");
  }
}

SoftwareSerial dfSerial(A0, A1);
uint8_t volumeLevel, volumeCandidate;
unsigned long lastDfCommand, lastPotRead, candidateSince;

void dfCommand(uint8_t command, uint16_t data) {
  unsigned long elapsed = millis() - lastDfCommand;
  if (elapsed < 120) delay(120 - elapsed);
  uint8_t high = (uint8_t)(data >> 8), low = (uint8_t)(data & 0xff);
  uint16_t checksum = (uint16_t)(0U - (0xffU + 0x06U + command + high + low));
  uint8_t packet[] = {0x7e,0xff,0x06,command,0,high,low,(uint8_t)(checksum >> 8),(uint8_t)checksum,0xef};
  for (uint8_t i = 0; i < sizeof packet; ++i) dfSerial.write(packet[i]);
  lastDfCommand = millis();
}

void voice(uint8_t track) {
  if (volumeLevel && track >= 1 && track <= 4) dfCommand(0x12, track);
}

uint16_t readVolumePot() {
  analogRead(A3);
  uint16_t sum = 0;
  for (uint8_t i = 0; i < 8; ++i) sum += analogRead(A3);
  uint16_t mean = (sum + 4) / 8;
  return REVERSE_VOLUME ? 1023 - mean : mean;
}

uint8_t potLevel(uint16_t raw) {
  return (uint8_t)((raw * 15U + 511U) / 1023U);
}

void hwPoll() {
  unsigned long now = millis();
  if (now - lastPotRead < 100) return;
  lastPotRead = now;
  uint16_t raw = readVolumePot();
  uint8_t level = potLevel(raw);
  int centre = ((int)volumeLevel * 1023 + 7) / 15;
  if (abs((int)raw - centre) < 42) level = volumeLevel;
  if (level != volumeCandidate) {
    volumeCandidate = level;
    candidateSince = now;
  } else if (level != volumeLevel && now - candidateSince >= 250) {
    volumeLevel = level;
    dfCommand(0x06, volumeLevel);
    if (!volumeLevel) dfCommand(0x16, 0);
  }
}

void hwBegin() {
  pinMode(2, INPUT_PULLUP);
  digitalWrite(3, LOW);
  pinMode(3, OUTPUT);
  pinMode(4, INPUT_PULLUP);
  TCCR1A = 0;
  TCCR1B = _BV(CS11);
  TCNT1 = 0;
  initDisplay();
  screenBegin();
  screenText(3, "     HydraSense");
  screenEnd();
  if (oledAddress) {
    delay(100);
    Wire.beginTransmission(oledAddress);
    Wire.write((uint8_t)0);
    Wire.write((uint8_t)0xaf);
    Wire.endTransmission();
  }
  dfSerial.begin(9600);
  dfSerial.stopListening();
  delay(2400);
  dfCommand(0x09, 2);
  delay(200);
  volumeLevel = volumeCandidate = potLevel(readVolumePot());
  dfCommand(0x06, volumeLevel);
  initControls();
}

const uint8_t nSamples = 32;
const int minSip = 8, maxCupLoad = 700;
const int planningMlPerHour = 150;
const uint8_t LED_PIN = 6, LED_COUNT = 7, LED_BRIGHTNESS = 20;
Adafruit_NeoPixel pixels(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
uint8_t shownLight = 255;
const uint32_t LIVE_HOUR_MS = 3600000UL;
const uint32_t DEMO_HOUR_MS = 60000UL;
uint32_t roundStartedAt = 0;
bool autoRoundPending = false;

Page page = PEOPLE;
User person = {}, draft = {};
ScaleCal cal = {};
bool calibrated = false, onlyZero = false, weighingMass = false;
int32_t pendingZero = 0, windowRaw[nSamples], rawSum = 0;
uint8_t windowCount = 0, windowIndex = 0, captureCount = 0;
int32_t captureLo, captureHi, captureSum;
unsigned long lastRawAt, captureAt;
bool sawRaw = false, badRange = false, overloaded = false;
uint16_t knownMass = 35;
uint8_t knownUsers = 0, options = 1, listIndex = 0, menuIndex = 0, choice = 0;
int8_t slot = -1, replaceSlot = -1;
bool editing = false, changingCup = false, waitingGoal = false, newGoal = false;
bool cupPending = false;
unsigned long cupPressedAt = 0;
bool pausedVisit = false, away = false, rebase = true;
uint8_t lowReads = 0, announced = 0, selectedHours = 2, track = 1;
uint16_t selectedGoal = 300;
float beforeWater = 0, tempC = NAN, humid = NAN, smoothT = NAN, smoothH = NAN;
unsigned long lastDrinkAt, pausedAt, lastClimateAt, lastDrawAt, lastNoticeAt;
const __FlashStringHelper *notice = nullptr;
bool redraw = true;
char displayText[24];

void go(Page next) {
  cupPending = false;
  page = next;
  notice = nullptr;
  redraw = true;
}

void message(const __FlashStringHelper *msg) {
  notice = msg;
  lastNoticeAt = millis();
  redraw = true;
}

void clearWindow() {
  rawSum = 0;
  windowCount = 0;
  windowIndex = 0;
}

bool presentScale() {
  return sawRaw && millis() - lastRawAt < 1500UL && !badRange;
}

int32_t sampleSpan() {
  if (!windowCount) return 0;
  int32_t lo = windowRaw[0], hi = lo;
  for (uint8_t i = 1; i < windowCount; ++i) {
    if (windowRaw[i] < lo) lo = windowRaw[i];
    if (windowRaw[i] > hi) hi = windowRaw[i];
  }
  return hi - lo;
}

bool stillWeight(float &grams) {
  if (!calibrated || !presentScale() || overloaded || windowCount < nSamples) return false;
  if ((float)sampleSpan() > 6.0f * fabs(cal.factor)) return false;
  grams = (float)((rawSum / nSamples) - cal.zero) / cal.factor;
  return true;
}

void forgetBaseline() {
  clearWindow();
  away = false;
  rebase = true;
  lowReads = 0;
}

void savePerson() {
  if (slot >= 0) writeUser((uint8_t)slot, person);
}

void refreshUsers() {
  knownUsers = 0;
  User record;
  for (uint8_t i = 0; i < storeUsers; ++i) {
    if (readUser(i, record)) knownUsers |= (1 << i);
  }
}

uint8_t peopleCount() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < storeUsers; ++i)
    if (knownUsers & (1 << i)) ++count;
  return count;
}

int8_t listedSlot(uint8_t index) {
  for (uint8_t i = 0; i < storeUsers; ++i) {
    if (!(knownUsers & (1 << i))) continue;
    if (index == 0) return i;
    --index;
  }
  return -1;
}

void choosePerson() {
  autoRoundPending = false;
  forgetBaseline();
  pausedVisit = false;
  editing = changingCup = false;
  slot = -1;
  person = {};
  draft = {};
  refreshUsers();
  listIndex = 0;
  int8_t mostRecent = lastUser();
  for (uint8_t i = 0; i < peopleCount(); ++i)
    if (listedSlot(i) == mostRecent) listIndex = i;
  go(PEOPLE);
}

void requestCup(bool askGoal) {
  waitingGoal = askGoal;
  forgetBaseline();
  go(PLACE);
}

void newPerson() {
  slot = -1;
  person = {};
  draft = {};
  draft.age = 23;
  draft.kg = 65;
  editing = changingCup = false;
  clearWindow();
  go(CUP);
}

void makeProfile(int8_t newSlot) {
  slot = newSlot;
  person = draft;
  if (slot >= 0) {
    savePerson();
    setLastUser(slot);
    go(SAVED_ID);
  } else {
    requestCup(true);
  }
}

bool climateForGoal() {
  return isfinite(tempC) && isfinite(smoothT) && smoothT >= 10 && smoothT <= 35 &&
         smoothH >= 10 && smoothH <= 90;
}

float turnover(uint8_t age, uint8_t sex, uint8_t kg, uint8_t activity, float t, float h) {
  float pal = 1.5f + 0.25f * activity;
  return 1076.0f * pal + 14.34f * kg + 374.9f * sex + 5.823f * h
       - 0.3529f * age * age + 24.78f * age + 1.865f * t * t - 19.66f * t - 713.1f;
}

float planningRatio() {
  if (!climateForGoal()) return 1.0f;
  float relative = turnover(person.age, person.sex, person.kg, person.activity, smoothT, smoothH)
                 / turnover(30, 1, 70, 0, 20.0f, 50.0f);
  return constrain(relative, 0.8f, 1.25f);
}

uint16_t suggestGoal(uint8_t hours) {
  return 25 * (uint16_t)(planningMlPerHour * hours * planningRatio() / 25.0f + 0.5f);
}

void updateClimate() {
  if (millis() - lastClimateAt < 2500UL) return;
  lastClimateAt = millis();
  float t, h;
  if (readClimate(t, h) && isfinite(t) && isfinite(h) &&
      t >= -40 && t <= 80 && h >= 0 && h <= 100) {
    tempC = t;
    humid = h;
    if (!isfinite(smoothT)) {
      smoothT = t;
      smoothH = h;
    } else {
      smoothT += 0.1f * (t - smoothT);
      smoothH += 0.1f * (h - smoothH);
    }
  } else {
    tempC = humid = smoothT = smoothH = NAN;
  }
}

void startMonitoring(float gross) {
  bool newRound = autoRoundPending;
  if (newRound) {
    person.goal = suggestGoal(person.hours);
    person.intake = 0;
    autoRoundPending = false;
    pausedVisit = false;
    savePerson();
  }
  beforeWater = max(0.0f, gross - person.cup10 / 10.0f);
  away = rebase = false;
  lowReads = 0;
  unsigned long now = millis();
  if (pausedVisit) {
    lastDrinkAt += now - pausedAt;
    roundStartedAt += (uint32_t)(now - pausedAt);
  } else {
    lastDrinkAt = now;
    roundStartedAt = (uint32_t)now;
    announced = person.intake >= person.goal ? 3 : 0;
  }
  pausedVisit = false;
  go(MONITOR);
  if (newRound && (options & 1)) voice(2);
}

void recordReading(int32_t raw) {
  float cup = person.cup10 / 10.0f;
  float instant = (float)(raw - cal.zero) / cal.factor;
  if (instant < cup * 0.35f) {
    if (lowReads < 3) ++lowReads;
    if (lowReads == 3 && !away) {
      away = true;
      clearWindow();
      redraw = true;
    }
    return;
  }
  lowReads = 0;
  float gross;
  if (!stillWeight(gross) || gross < cup - 5.0f) return;
  float water = max(0.0f, gross - cup);
  float difference = beforeWater - water;
  if (rebase || difference <= -minSip) {
    beforeWater = water;
  } else if (away && difference >= minSip) {
    uint32_t total = (uint32_t)person.intake + (uint16_t)(difference + 0.5f);
    person.intake = total > 65535UL ? 65535U : (uint16_t)total;
    beforeWater = water;
    lastDrinkAt = millis();
    if (announced < 3) announced = 0;
    savePerson();
    redraw = true;
  }
  if (away || rebase) redraw = true;
  rebase = away = false;
}

void beginSampling(bool withMass) {
  if (!presentScale()) { message(F("Check HX711")); return; }
  weighingMass = withMass;
  captureCount = 0;
  captureSum = 0;
  captureAt = millis();
  go(SAMPLE);
}

void captureFailed(const __FlashStringHelper *reason) {
  go(weighingMass ? LOAD : ZERO);
  message(reason);
}

void captureRaw(int32_t raw) {
  if (!captureCount) captureHi = captureLo = raw;
  if (raw < captureLo) captureLo = raw;
  if (raw > captureHi) captureHi = raw;
  captureSum += raw;
  if (++captureCount < 40) return;
  int32_t mean = captureSum / 40;
  float span = (float)(captureHi - captureLo);
  if (!weighingMass) {
    float limit = calibrated ? 6.0f * fabs(cal.factor) : 2000.0f;
    if (span > limit) { captureFailed(F("Unstable: try again")); return; }
    pendingZero = mean;
    if (!onlyZero) { go(MASS); return; }
    cal.zero = mean;
  } else {
    float delta = (float)(mean - pendingZero);
    float factor = delta / knownMass;
    if (fabs(delta) < 10 || span > fabs(delta) * 0.08f || span > fabs(factor) * 6.0f) {
      captureFailed(F("Check mass & retry")); return;
    }
    cal.zero = pendingZero;
    cal.factor = factor;
  }
  saveScale(cal);
  calibrated = true;
  forgetBaseline();
  go(CLEAR_PAN);
}

void sampleArrived(int32_t raw) {
  if (sawRaw && millis() - lastRawAt >= 1500UL) {
    forgetBaseline();
    if (page == SAMPLE) captureFailed(F("HX711 lost: retry"));
  }
  sawRaw = true;
  lastRawAt = millis();
  badRange = raw <= -8388608L || raw >= 8388607L;
  if (badRange) {
    forgetBaseline();
    if (page == SAMPLE) captureFailed(F("HX711 out of range"));
    return;
  }
  if (page == SAMPLE) { captureRaw(raw); return; }
  overloaded = calibrated && (float)(raw - cal.zero) / cal.factor > maxCupLoad;
  if (overloaded) { forgetBaseline(); return; }
  if (windowCount == nSamples) rawSum -= windowRaw[windowIndex];
  else ++windowCount;
  windowRaw[windowIndex] = raw;
  rawSum += raw;
  windowIndex = (windowIndex + 1) % nSamples;
  if (page == MONITOR) { recordReading(raw); return; }
  float gross;
  if (page != CLEAR_PAN && page != PLACE && page != HANDOFF) return;
  if (!stillWeight(gross)) return;
  if (page == CLEAR_PAN || page == HANDOFF) {
    if (fabs(gross) <= 5) choosePerson();
    return;
  }
  float minimumWater = !waitingGoal && (pausedVisit || autoRoundPending) ? -5.0f : (float)minSip;
  if (gross < person.cup10 / 10.0f + minimumWater) return;
  if (waitingGoal) {
    selectedHours = person.hours ? person.hours : 2;
    newGoal = true;
    go(HOURS);
  } else startMonitoring(gross);
}

void pollWeight() {
  if (page == SAMPLE && millis() - captureAt > 10000UL) captureFailed(F("HX711 timeout"));
  if (sawRaw && millis() - lastRawAt >= 1500UL && !rebase) forgetBaseline();
  long raw;
  if (readRaw(raw)) sampleArrived((int32_t)raw);
}

unsigned long reminderStep() {
  float correction = 1.0f / planningRatio();
  return (unsigned long)(((options & 2) ? 20000UL : 2700000UL) * correction);
}

uint8_t currentStage() {
  if (person.goal && person.intake >= person.goal) return 3;
  unsigned long elapsed = millis() - lastDrinkAt;
  unsigned long first = reminderStep();
  if (elapsed >= first * 2) return 2;
  if (elapsed >= first) return 1;
  return 0;
}

void setLight(uint8_t level) {
  if (shownLight == level) return;
  uint8_t red = 0, green = 0, blue = 0;
  switch (level) {
    case 1: red = 255; green = 255; break;
    case 2: red = 255; green = 64; break;
    case 3: green = 255; break;
    case 4: blue = 255; break;
  }
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    pixels.setPixelColor(i, red, green, blue);
  }
  pixels.show();
  shownLight = level;
}

void initLights() {
  pixels.begin();
  pixels.setBrightness(LED_BRIGHTNESS);
  setLight(0);
}

bool feedbackReady() {
  return page == MONITOR && presentScale() && !overloaded && !away && !rebase;
}

void updateLights() {
  if (page == MONITOR && presentScale() && !overloaded &&
      person.goal && person.intake >= person.goal) {
    setLight(3);
    return;
  }
  if (!feedbackReady()) {
    setLight(0);
    return;
  }
  setLight(announced == 0 ? 4 : announced);
}

uint32_t roundDurationMs() {
  return (options & 2 ? DEMO_HOUR_MS : LIVE_HOUR_MS) * person.hours;
}

uint32_t roundRemainingMs() {
  uint32_t elapsed = (uint32_t)((uint32_t)millis() - roundStartedAt);
  uint32_t duration = roundDurationMs();
  return elapsed >= duration ? 0 : duration - elapsed;
}

void checkRound() {
  if (page != MONITOR || !person.hours || !person.goal || roundRemainingMs()) return;
  autoRoundPending = true;
  pausedVisit = false;
  requestCup(false);
}

void checkReminder() {
  if (!feedbackReady()) return;
  uint8_t stage = currentStage();
  if (stage > announced) {
    announced = stage;
    if (options & 1) voice(stage + 1);
    redraw = true;
  }
}

void openActions() {
  pausedVisit = true;
  pausedAt = millis();
  menuIndex = 0;
  go(MENU);
}

uint8_t cycleValue(uint8_t old, int8_t delta, uint8_t count) {
  int n = ((int)old + delta) % count;
  return (uint8_t)(n < 0 ? n + count : n);
}

void turn(int8_t delta) {
  if (!delta) return;
  switch (page) {
    case PEOPLE: listIndex = cycleValue(listIndex, delta, peopleCount() + 2); break;
    case MENU: menuIndex = cycleValue(menuIndex, delta, 10); break;
    case SCALE_MENU: choice = cycleValue(choice, delta, 3); break;
    case RETURNING: choice = cycleValue(choice, delta, person.hours ? 3 : 2); break;
    case SWITCH: case NEW_VISIT: case SAVE_AS: case CONFIRM_REPLACE:
      choice = cycleValue(choice, delta, 2); break;
    case SELECT_REPLACE: replaceSlot = cycleValue(replaceSlot, delta, storeUsers); break;
    case AGE: draft.age = (uint8_t)constrain((int)draft.age + delta, 18, 90); break;
    case SEX: draft.sex = cycleValue(draft.sex, delta, 2); break;
    case WEIGHT: draft.kg = (uint8_t)constrain((int)draft.kg + delta, 35, 200); break;
    case ACTIVITY: draft.activity = cycleValue(draft.activity, delta, 3); break;
    case HOURS: selectedHours = (uint8_t)constrain((int)selectedHours + delta, 1, 8); break;
    case TARGET: selectedGoal = constrain((int)selectedGoal + (int)delta * 25, 50, 2000); break;
    case MASS: knownMass = constrain((int)knownMass + (int)delta * 5, 20, 500); break;
    case AUDIO_TEST: track = cycleValue(track - 1, delta, 4) + 1; break;
    default: return;
  }
  notice = nullptr;
  redraw = true;
}

void selectListed() {
  uint8_t count = peopleCount();
  if (listIndex == count) { newPerson(); return; }
  if (listIndex > count) { choice = 0; go(SCALE_MENU); return; }
  slot = listedSlot(listIndex);
  if (slot < 0 || !readUser(slot, person)) { choosePerson(); return; }
  setLastUser(slot);
  choice = 0;
  go(RETURNING);
}

void captureCup() {
  float grams;
  if (!presentScale() || overloaded) {
    cupPending = false;
    redraw = true;
    return;
  }
  if (!stillWeight(grams)) {
    if (!cupPending) {
      cupPending = true;
      cupPressedAt = millis();
      notice = nullptr;
      redraw = true;
    }
    return;
  }
  cupPending = false;
  if (grams < 15) { message(F("Check cup or zero")); return; }
  if (grams > maxCupLoad - minSip) { message(F("Cup too heavy")); return; }
  uint16_t cup10 = (uint16_t)(grams * 10.0f + 0.5f);
  if (changingCup) {
    person.cup10 = cup10;
    savePerson();
    changingCup = false;
    requestCup(person.hours == 0);
  } else {
    draft.cup10 = cup10;
    go(AGE);
  }
}

void pickReturn() {
  if (choice == (person.hours ? 2 : 1)) {
    changingCup = true;
    clearWindow();
    go(CUP);
    return;
  }
  requestCup(choice == 1 || person.hours == 0);
}

void actionSelected() {
  switch (menuIndex) {
    case 0: requestCup(false); break;
    case 1: choice = 0; go(SWITCH); break;
    case 2: choice = 0; go(NEW_VISIT); break;
    case 3: changingCup = true; clearWindow(); go(CUP); break;
    case 4: editing = true; draft = person; go(AGE); break;
    case 5: newGoal = false; selectedGoal = person.goal; go(TARGET); break;
    case 6: track = 1; go(AUDIO_TEST); break;
    case 7: options ^= 1; writeOptions(options); redraw = true; break;
    case 8:
      options ^= 2;
      writeOptions(options);
      roundStartedAt = (uint32_t)pausedAt;
      if (person.intake < person.goal) {
        announced = 0;
        lastDrinkAt = pausedAt;
      }
      redraw = true;
      break;
    case 9: go(SCALE_INFO); break;
  }
}

void click() {
  switch (page) {
    case ZERO: beginSampling(false); break;
    case MASS: go(LOAD); break;
    case LOAD: beginSampling(true); break;
    case CLEAR_PAN: message(F("Remove all objects")); break;
    case PEOPLE: selectListed(); break;
    case CUP: captureCup(); break;
    case AGE: go(SEX); break;
    case SEX: go(WEIGHT); break;
    case WEIGHT: go(ACTIVITY); break;
    case ACTIVITY:
      if (editing) {
        person.age = draft.age; person.sex = draft.sex;
        person.kg = draft.kg; person.activity = draft.activity;
        savePerson(); editing = false; requestCup(false);
      } else { choice = 0; go(SAVE_AS); }
      break;
    case SAVE_AS:
      if (choice == 1) { makeProfile(-1); break; }
      for (uint8_t i = 0; i < storeUsers; ++i) {
        if (!(knownUsers & (1 << i))) { makeProfile(i); return; }
      }
      replaceSlot = 0; go(SELECT_REPLACE); break;
    case SELECT_REPLACE: choice = 0; go(CONFIRM_REPLACE); break;
    case CONFIRM_REPLACE:
      if (choice) makeProfile(replaceSlot);
      else go(SELECT_REPLACE);
      break;
    case SAVED_ID: requestCup(true); break;
    case RETURNING: pickReturn(); break;
    case HOURS:
      selectedGoal = suggestGoal(selectedHours);
      go(TARGET); break;
    case TARGET:
      if (newGoal) {
        autoRoundPending = false;
        person.hours = selectedHours;
        person.intake = 0;
        pausedVisit = false;
      } else if (selectedGoal != person.goal && person.intake < selectedGoal) {
        announced = 0;
      }
      person.goal = selectedGoal;
      savePerson();
      requestCup(false);
      break;
    case MONITOR: openActions(); break;
    case MENU: actionSelected(); break;
    case SWITCH: {
      if (!choice) { go(MENU); break; }
      float gross;
      if (stillWeight(gross) && fabs(gross) <= 5) choosePerson();
      else { clearWindow(); go(HANDOFF); }
      break;
    }
    case NEW_VISIT: if (choice) requestCup(true); else go(MENU); break;
    case SCALE_MENU:
      if (!choice) choosePerson();
      else { onlyZero = choice == 1; go(ZERO); }
      break;
    case AUDIO_TEST:
      if (volumeLevel) { voice(track); message(F("Play requested")); }
      else message(F("Turn volume up"));
      break;
    case SCALE_INFO: go(MENU); break;
    default: break;
  }
}

void cancel() {
  switch (page) {
    case MONITOR: openActions(); break;
    case MENU: requestCup(false); break;
    case NEW_VISIT: case SWITCH: case AUDIO_TEST: case SCALE_INFO: case HANDOFF: go(MENU); break;
    case SELECT_REPLACE: case CONFIRM_REPLACE: choice = 1; go(SAVE_AS); break;
    case TARGET:
      if (newGoal) go(HOURS);
      else go(MENU);
      break;
    case AGE: case SEX: case WEIGHT: case ACTIVITY:
      if (editing) { editing = false; go(MENU); }
      else choosePerson();
      break;
    case CUP:
      if (changingCup && pausedVisit) { changingCup = false; go(MENU); }
      else choosePerson();
      break;
    case PLACE: case HOURS:
      if (pausedVisit) go(MENU); else choosePerson();
      break;
    case SAVED_ID: case RETURNING: case SAVE_AS: choosePerson(); break;
    case SCALE_MENU: choosePerson(); break;
    case ZERO: case MASS: case LOAD: case SAMPLE: case CLEAR_PAN:
      if (calibrated) choosePerson();
      else { onlyZero = false; go(ZERO); }
      break;
    default: break;
  }
}

void lineF(uint8_t row, const __FlashStringHelper *s) {
  strncpy_P(displayText, (PGM_P)s, sizeof(displayText) - 1);
  displayText[sizeof(displayText) - 1] = 0;
  screenText(row, displayText);
}

void numberLine(uint8_t row, const __FlashStringHelper *format, unsigned int value) {
  snprintf_P(displayText, sizeof(displayText), (PGM_P)format, value);
  screenText(row, displayText);
}

void userLine(uint8_t row, int8_t id) {
  if (id < 0) lineF(row, F("Guest"));
  else numberLine(row, F("User %02u"), id + 1);
}

const __FlashStringHelper *menuName() {
  switch (menuIndex) {
    case 0: return F("Back to cup");
    case 1: return F("Switch user");
    case 2: return F("New session");
    case 3: return F("Change empty cup");
    case 4: return F("Edit profile");
    case 5: return F("Adjust goal");
    case 6: return F("Test voice");
    case 7: return options & 1 ? F("Auto voice: ON") : F("Auto voice: OFF");
    case 8: return options & 2 ? F("Timing: DEMO") : F("Timing: LIVE");
    default: return F("Scale / reminder info");
  }
}

void showMonitor() {
  userLine(0, slot);
  if (isfinite(tempC)) {
    int tenths = (int)roundf(tempC * 10.0f);
    snprintf_P(displayText, sizeof(displayText), PSTR("%s%d.%d C   RH %u%%"),
               tenths < 0 ? "-" : "", abs(tenths) / 10, abs(tenths) % 10, (unsigned)(humid + 0.5f));
    screenText(1, displayText);
  } else lineF(1, F("Temp/RH unavailable"));
  unsigned int remaining = (unsigned int)((roundRemainingMs() + 999UL) / 1000UL);
  snprintf_P(displayText, sizeof(displayText), PSTR("Next in %u:%02u:%02u"),
             (unsigned)(remaining / 3600U), (unsigned)((remaining / 60U) % 60U), (unsigned)(remaining % 60U));
  screenText(2, displayText);
  snprintf_P(displayText, sizeof(displayText), PSTR("%u / %u mL"), (unsigned)person.intake, (unsigned)person.goal);
  screenText(3, displayText);
  uint8_t percent = person.goal ? (uint8_t)min(100UL, (uint32_t)person.intake * 100UL / person.goal) : 0;
  screenBar(4, percent);
  numberLine(5, F("%u%% of session goal"), percent);
  if (!presentScale()) lineF(6, F("Check HX711"));
  else if (overloaded) lineF(6, F("Over 700 g"));
  else if (away) lineF(6, F("Cup lifted"));
  else if (rebase) lineF(6, F("Waiting: steady cup"));
  else if (announced == 3) lineF(6, F("Goal reached"));
  else if (announced == 2) lineF(6, F("Reminder 2"));
  else if (announced == 1) lineF(6, F("Time to drink"));
  else lineF(6, F("Monitoring"));
  lineF(7, (options & 2) ? F("DEMO  Press for menu") : F("LIVE  Press for menu"));
}

void drawPage() {
  screenBegin();
  if (page == MONITOR) {
    showMonitor();
    screenEnd();
    return;
  }
  lineF(0, F("HydraSense"));
  lineF(7, F("Turn / press select"));
  switch (page) {
    case ZERO:
      lineF(2, F("Zero empty platform"));
      lineF(4, F("Remove cup & weights"));
      lineF(7, F("Press when empty"));
      break;
    case MASS:
      lineF(2, F("Calibration mass"));
      numberLine(4, F("%u g"), knownMass); break;
    case LOAD:
      numberLine(2, F("Place %u g"), knownMass);
      lineF(4, F("Keep platform still")); lineF(7, F("Press when ready")); break;
    case SAMPLE:
      lineF(2, F("Sampling: keep still")); numberLine(4, F("%u / 40"), captureCount);
      lineF(7, F("Hold 3s to cancel")); break;
    case CLEAR_PAN:
      lineF(2, F("Scale saved")); lineF(4, F("Remove weights"));
      lineF(7, F("Wait for empty scale")); break;
    case PEOPLE:
      lineF(2, F("Who is using it?"));
      if (listIndex < peopleCount()) userLine(4, listedSlot(listIndex));
      else lineF(4, listIndex == peopleCount() ? F("New user") : F("Scale setup"));
      break;
    case CUP: {
      lineF(1, F("Place EMPTY cup"));
      lineF(7, F("Hold 3s to go back"));
      if (!presentScale()) {
        lineF(4, badRange ? F("HX711 out of range") : F("Check HX711"));
        break;
      }
      if (overloaded) { lineF(4, F("Over 700 g")); break; }
      if (windowCount) {
        float g = (float)((rawSum / windowCount) - cal.zero) / cal.factor;
        if (g < -2000.0f || g > 2000.0f) {
          lineF(3, F("Check calibration"));
        } else {
          int v = (int)roundf(g * 10.0f);
          unsigned int m = (unsigned int)(v < 0 ? -v : v);
          snprintf_P(displayText, sizeof(displayText), PSTR("Avg %c%u.%u g"),
                     v < 0 ? '-' : ' ', (unsigned)(m / 10), (unsigned)(m % 10));
          screenText(3, displayText);
        }
      }
      if (windowCount < nSamples) {
        numberLine(4, F("Samples %u / 32"), windowCount);
        lineF(5, F("Keep still"));
      } else {
        float grams;
        float span = (float)sampleSpan() / fabsf(cal.factor);
        if (span > 2000.0f) lineF(4, F("Check calibration"));
        else {
          unsigned int d = (unsigned int)roundf(span * 10.0f);
          snprintf_P(displayText, sizeof(displayText), PSTR("Span %u.%u g"),
                     (unsigned)(d / 10), (unsigned)(d % 10));
          screenText(4, displayText);
        }
        if (!stillWeight(grams)) lineF(5, F("Unstable: keep still"));
        else if (grams < 15) lineF(5, F("Below 15 g"));
        else if (grams > maxCupLoad - minSip) lineF(5, F("Cup too heavy"));
        else lineF(5, F("Ready - press"));
      }
      if (cupPending) lineF(6, F("Waiting - hands off"));
      break;
    }
    case AGE: lineF(2, F("Age")); numberLine(4, F("%u years"), draft.age); break;
    case SEX: lineF(2, F("Sex for estimate")); lineF(4, draft.sex ? F("Male") : F("Female")); break;
    case WEIGHT: lineF(2, F("Body weight")); numberLine(4, F("%u kg"), draft.kg); break;
    case ACTIVITY:
      lineF(2, F("Usual activity"));
      lineF(4, draft.activity == 0 ? F("Low") : draft.activity == 1 ? F("Medium") : F("High"));
      break;
    case SAVE_AS:
      lineF(2, F("Save as regular?")); lineF(4, choice ? F("No: guest this visit") : F("Yes: save profile"));
      break;
    case SAVED_ID:
      lineF(2, F("Profile saved")); userLine(4, slot);
      lineF(7, F("Press to continue")); break;
    case SELECT_REPLACE:
      lineF(2, F("4 profiles are full")); userLine(4, replaceSlot);
      lineF(5, F("Select one to replace")); lineF(7, F("Hold 3s for guest")); break;
    case CONFIRM_REPLACE:
      numberLine(2, F("Erase User %02u?"), replaceSlot + 1);
      lineF(4, choice ? F("Yes: overwrite") : F("No: keep record")); break;
    case RETURNING:
      userLine(2, slot);
      if (!choice && person.hours) numberLine(4, F("Continue %u mL"), person.intake);
      else lineF(4, choice == (person.hours ? 2 : 1) ? F("Change cup") : F("Start new session"));
      if (person.hours) numberLine(5, F("Goal %u mL"), person.goal);
      break;
    case PLACE:
      userLine(1, slot);
      lineF(3, autoRoundPending ? F("Next round: put cup") :
               pausedVisit && !waitingGoal ? F("Return your cup") : F("Place filled cup"));
      lineF(5, !presentScale() ? F("Check HX711") : overloaded ? F("Over 700 g") : F("Wait until steady"));
      lineF(7, F("Hold 3s to go back")); break;
    case HANDOFF:
      lineF(2, F("Switch user")); lineF(4, F("Remove previous cup"));
      lineF(7, F("Wait for empty scale")); break;
    case HOURS:
      lineF(2, F("Session duration")); numberLine(4, F("%u hours"), selectedHours); break;
    case TARGET:
      lineF(2, newGoal && climateForGoal() ? F("Suggested goal") : F("Set session goal"));
      numberLine(4, F("%u mL"), selectedGoal);
      if (newGoal && !climateForGoal()) lineF(5, F("No climate estimate"));
      lineF(7, F("Turn / press to save")); break;
    case MENU:
      lineF(2, F("Session menu")); lineF(4, menuName()); break;
    case NEW_VISIT: case SWITCH:
      lineF(2, page == NEW_VISIT ? F("Start fresh session?") : slot < 0 ? F("End guest visit?") : F("Switch user?"));
      lineF(4, choice ? F("Yes") : F("No")); break;
    case SCALE_MENU:
      lineF(2, F("Scale setup"));
      lineF(4, choice == 0 ? F("Back") : choice == 1 ? F("Zero empty platform") : F("Full calibration"));
      break;
    case AUDIO_TEST:
      lineF(2, F("Voice test")); numberLine(4, F("Track %u"), track);
      numberLine(5, F("Volume %u/15"), volumeLevel);
      lineF(7, F("Press play, hold exit")); break;
    case SCALE_INFO: {
      lineF(2, F("Current load"));
      float g;
      if (stillWeight(g)) {
        snprintf_P(displayText, sizeof(displayText), PSTR("%d g"), (int)roundf(g));
        screenText(3, displayText);
      } else lineF(3, F("Waiting for stable"));
      unsigned long step = reminderStep();
      unsigned int first = (unsigned int)((step + 999UL) / 1000UL);
      unsigned int second = (unsigned int)((2UL * step + 999UL) / 1000UL);
      snprintf_P(displayText, sizeof(displayText), PSTR("L1 %us  L2 %us"), first, second);
      screenText(5, displayText);
      lineF(7, F("Press to return")); break;
    }
    default: break;
  }
  if (notice) lineF(6, notice);
  screenEnd();
}

void setup() {
  initLights();
  hwBegin();
  calibrated = loadScale(cal);
  options = readOptions();
  if (calibrated) choosePerson();
  else { onlyZero = false; go(ZERO); }
  lastClimateAt = millis() - 2500UL;
  drawPage();
  if (options & 1) voice(1);
}

void loop() {
  hwPoll();
  if (cupPending && millis() - cupPressedAt >= 10000UL) {
    cupPending = false;
    message(F("Timeout - press again"));
  }
  checkRound();
  uint8_t priorIndex = windowIndex;
  pollWeight();
  if (cupPending && (!presentScale() || overloaded)) {
    cupPending = false;
    redraw = true;
  } else if (cupPending && priorIndex != windowIndex && windowCount == nSamples) {
    captureCup();
  }
  updateClimate();
  turn(takeSteps());
  uint8_t event = takePress();
  if (event == 1) click();
  else if (event == 2) cancel();
  checkReminder();
  updateLights();
  unsigned long now = millis();
  if (notice && now - lastNoticeAt > 2400UL) { notice = nullptr; redraw = true; }
  if (now - lastDrawAt >= 500 || (redraw && now - lastDrawAt >= 80)) {
    drawPage(); lastDrawAt = now; redraw = false;
  }
}
