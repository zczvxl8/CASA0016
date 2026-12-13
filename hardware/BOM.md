# HydraSense – Bill of Materials

## Electronics and Pin Connections

| Component | Qty | Connections |
| --- | ---: | --- |
| Arduino Uno R3 | 1 | USB, common GND |
| DHT22 (4-pin) | 1 | Pin 1 → 5V; Pin 2 → D4; Pin 3 → NC; Pin 4 → GND; R1 |
| 1 kg load cell (4-wire) | 1 | HX711: E+/E−, A+/A− |
| HX711 module (5V) | 1 | DT → D2; SCK → D3; VCC → 5V; GND |
| SH1106 OLED (128 × 64, I²C) | 1 | SDA → A4; SCL → A5; rated VCC; GND |
| Rotary encoder (left knob) | 1 | A → D7; B → D8; S1 → D9; C and S2 → GND |
| Potentiometer (right knob) | 1 | Wiper → A3; outer pins → 5V and GND |
| 5V NeoPixel RGB strip (7 LEDs) | 1 | D6 → R3 → DIN; 5V; GND |
| DFPlayer Mini | 1 | A1 → R2 → RX; TX → A0 (optional); 5V; GND |
| Passive speaker | 1 | SPK1, SPK2 |
| microSD card (FAT32, ≤32 GB) | 1 | DFPlayer Mini; `/mp3/` |

## Resistors

| Ref. | Qty | Value | Connection |
| --- | ---: | --- | --- |
| R1 | 1 | 10 kΩ | DHT22 DATA to 5V |
| R2 | 1 | 1 kΩ | A1 to DFPlayer RX |
| R3 | 1 | 470 Ω | D6 to NeoPixel DIN |
