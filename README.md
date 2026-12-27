# ESP32 Smart Parking System

An ESP32 parking prototype with four bays. It uses IR sensors, status LEDs, a 128×64 OLED, an RC522 RFID reader, a servo gate, a buzzer, and a website hosted by the ESP32 itself.

The ESP32 does **not** join your home Wi-Fi. It creates its own access point. You connect a phone or laptop to that network, then open the parking website to see bay status and make or cancel reservations.

## What each part does

| Part | What you use it for |
| --- | --- |
| Wi-Fi access point | Connect a phone or computer to the ESP32. No internet is required. |
| Website | See which bays are free, occupied, or reserved. Reserve a bay for one of four RFID users, or cancel that reservation. |
| RFID reader | A reserved user scans their card at the entrance. A valid reservation opens the gate. |
| Entrance IR (GPIO 13) | A vehicle without an RFID reservation can enter only when a free, unreserved bay exists. |
| Exit IR (GPIO 14) | A vehicle leaving always opens the gate. |
| Servo | Moves the gate. Closed is 0°, open is 90°. It stays open for 3 seconds, then closes. |
| Buzzer (GPIO 0) | One beep means the RFID reservation is valid. Two beeps means the scan was denied. |
| Green / red LEDs | Green means that bay can be used right now. Red means it is occupied or held for someone. |
| OLED | Shows occupied, protected (reserved), and free bay counts. |

## How a visit works

There are two ways in and one way out.

**Reserved user (RFID)**

1. On the website, pick a free bay and one of User 1–User 4, then press **Reserve slot**.
2. That bay turns reserved. Its green LED goes off and the red LED comes on. The website and OLED count it as protected, not free.
3. The matching RFID card is scanned at the entrance.
4. One beep sounds and the gate opens for 3 seconds.
5. The car parks in that bay. The bay IR sees the car and the website shows **OCCUPIED**.

**Walk-up / unreserved vehicle (entrance sensor)**

1. No card is required.
2. The entrance IR must see the vehicle (sensor output goes LOW).
3. The gate opens only if at least one bay is free **and** not reserved.
4. Reserved bays are skipped. If every free bay is already reserved, the gate stays closed and the Serial Monitor prints that access was denied.

**Leaving (exit sensor)**

1. The exit IR sees the vehicle.
2. The gate opens for 3 seconds whether or not any bay is free.
3. When the car leaves its bay, that bay’s IR goes HIGH again. If nobody still holds a reservation on it, the bay returns to free and the green LED turns on.

Reservations live in RAM. A reset or power loss clears every reservation. Create them again after the board restarts.

## Connect to the Wi-Fi and website

The ESP32 creates its own access point. Set its name and a unique password near the top of `sketch_oct6a.ino` before uploading:

| Setting | Default |
| --- | --- |
| Network name (SSID) | `SmartParking` |
| Password | `CHANGE_ME_TO_A_UNIQUE_PASSWORD` (replace this before uploading) |
| Website address | `http://192.168.4.1` |

Use at least 8 characters. The sketch will not start if the password placeholder is unchanged. The ESP32 prints the name and IP on the Serial Monitor at **115200 baud** after upload:

```text
SMART PARKING READY
Website Wi-Fi: SmartParking
Website IP: 192.168.4.1
```

Steps:

1. Power the ESP32 and wait until the OLED shows **PARKING** with the bay counts. The first second shows **SMART PARKING**.
2. On a phone or computer, open Wi-Fi settings and join **SmartParking**.
3. Enter the password you configured in `WIFI_PASSWORD`.
4. Stay on that network. Traffic to the parking page does not go through the internet, so “connected, no internet” is normal.
5. Open a browser and go to **http://192.168.4.1**. If Serial Monitor shows a different IP, use that IP instead.
6. You should see **Smart Parking System**, a summary line, and four slot cards. The page reloads status every 2 seconds.

If the page says **Website connection error**:

- Confirm the phone is still on `SmartParking`, not your home Wi-Fi.
- Reload `http://192.168.4.1`.
- Check Serial Monitor for the IP the board actually printed.
- Only one ESP32 with this sketch should be using the name `SmartParking` nearby.

Choose your own access point name and password in the sketch, then upload again. Do not reuse a password from another network or publish your configured password:

```cpp
const char* WIFI_NAME = "SmartParking";
const char* WIFI_PASSWORD = "CHANGE_ME_TO_A_UNIQUE_PASSWORD";
```

The placeholder password is intentionally not a usable shared credential. Replace it with a unique password of at least 8 characters before uploading. Anyone who knows that password and connects to the ESP32 access point can open the site and reserve or cancel bays; the website itself has no login.

## Use the website

Each card is one bay (Slot 1–Slot 4).

| Status on the card | Meaning |
| --- | --- |
| **FREE** | Empty and not reserved. You can reserve it. |
| **RESERVED/ASSIGNED** | Held for an RFID user. The card shows the configured user name, not the card UID. Ordinary entrance-sensor entry will not take this bay. |
| **OCCUPIED** | The bay IR sensor reads LOW (a vehicle is there). |

The line at the top matches the OLED:

`Occupied: N | Reserved/Assigned: N | Available: N`

**Reserve a bay**

1. On a **FREE** card, open **RFID user** and choose User 1, User 2, User 3, or User 4.
2. Press **Reserve slot**.
3. A message should say `Reservation created for User N`.
4. The card changes to **RESERVED/ASSIGNED** and shows the selected user name.
5. **Reserve slot** is disabled until the bay is free again. The dropdown selection is kept when the page refreshes.

A user can hold only one bay. If that user already has a reservation, the site responds `User already has a reservation or assignment`. If the bay was taken between refreshes, it responds `Slot is not available`.

**Cancel a reservation**

1. On the reserved card, press **Cancel reservation**.
2. The site responds `Reservation cancelled successfully`.
3. If the bay is empty, it returns to **FREE**.

Cancel only removes a reservation made on the website. If there is nothing pending, the site says there is no pending reservation. Occupied and free cards keep **Cancel reservation** disabled.

The page talks to these addresses on the ESP32:

| Address | What it does |
| --- | --- |
| `http://192.168.4.1/` | Parking page |
| `http://192.168.4.1/status` | JSON bay status (the page fetches this every 2 seconds) |
| `http://192.168.4.1/reserve?slot=0&user=0` | Reserve slot 1 for User 1. Slots and users are numbered 0–3. |
| `http://192.168.4.1/cancel?slot=0` | Cancel the reservation on slot 1 |

Use the buttons on the page for normal operation. The extra addresses are there so you can see what the page is calling.

## Use the RFID cards

Configure up to four cards in `userUID`. Each row is one user, in the same order as the website dropdown. The public sketch has zero-filled, unconfigured rows rather than real card IDs:

| Website name | UID row |
| --- | --- |
| User 1 | First row of `userUID` |
| User 2 | Second row of `userUID` |
| User 3 | Third row of `userUID` |
| User 4 | Fourth row of `userUID` |

Replace each row with the UID of your own card before use (see [Configure and upload](#configure-and-upload)). An all-zero row is ignored and cannot authorize a card.

**Scan rules**

| What you scan | Buzzer | Gate |
| --- | --- | --- |
| Registered card, and that user has a reservation, and the reserved bay is empty | 1 beep | Opens |
| Card that is not one of the four users | 2 beeps | Stays closed |
| Registered card, but that user has no reservation | 2 beeps | Stays closed. Use the entrance IR if a free unreserved bay exists. |
| Registered card with a reservation, but that bay already reads occupied | 2 beeps | Stays closed |

Hold the card on the RC522 until Serial Monitor prints `Scanned UID:`. A successful scan looks like:

```text
Scanned UID: XX XX XX XX
RESERVATION VERIFIED: User 1 has slot 1
GATE OPEN: RFID - VALID RESERVATION
GATE CLOSED
```

RFID does not create a reservation. Create it on the website first, then scan. RFID also does not open the gate for a user who only wants any free bay; that path is the entrance IR sensor.

To read a card for your own setup, open Serial Monitor at 115200 and tap the card. Copy the four bytes printed after `Scanned UID:` into that user's row in `userUID`. Do not commit real card UIDs if you want to keep them private.

## Sensors, lights, display, and gate

**Bay sensors (GPIO 34, 35, 36, 39)**

LOW means occupied. HIGH means empty. These pins are input-only on the ESP32, which matches IR modules that only report a level.

**Entrance and exit sensors**

Both use the internal pull-up. LOW means a vehicle is present. The sketch reacts once when the sensor becomes LOW, then waits until it goes HIGH before it can trigger again. A second trigger is also ignored for 1 second. While the gate is already open, another trigger does not extend the 3 seconds.

**LEDs**

For each bay, green is on only when the bay is empty and not reserved. Red is on when the bay is occupied or reserved. Green and red are never on together.

**OLED (128×64, I²C address `0x3C`)**

| Line | Meaning |
| --- | --- |
| Occupied | Bays whose IR sensor reads LOW |
| Protected | Empty bays that are reserved |
| Free | Empty bays with no reservation |

If the display stays blank, Serial Monitor prints `OLED NOT FOUND`. Check SDA/SCL, power, and address `0x3C`.

**Gate**

- Closed: servo angle `0`
- Open: servo angle `90`
- Open time: 3 seconds (`GATE_OPEN_TIME`)
- The servo is attached on GPIO 4 at 50 Hz, pulse range 500–2400 µs

If your mechanism needs different angles, change `GATE_CLOSED` and `GATE_OPEN`, then upload again.

**Buzzer**

GPIO 0, about 2000 Hz. One short beep for a valid RFID reservation. Two short beeps for a denied scan. The entrance and exit sensors do not beep; they only move the gate. GPIO 0 is also a boot pin — if the board will not start, disconnect the buzzer and try again.

## Hardware requirements

- ESP32 development board (the sketch uses the ESP32 `WiFi.h` and `WebServer.h` APIs)
- 4 IR bay sensors with digital outputs
- 2 IR gate sensors: entrance and exit
- 4 green LEDs and 4 red LEDs, each with a current-limiting resistor
- 128×64 SSD1306 I²C OLED (address `0x3C`)
- MFRC522 / RC522 RFID reader and four compatible cards or tags
- Servo motor for the gate
- Buzzer that can be driven from GPIO 0 (the sketch uses `tone()`)
- Breadboard, jumper wires, and a suitable power supply

Power the servo from a supply that can handle its stall current, and tie that supply’s ground to ESP32 ground. Do not power the servo from the ESP32 3.3 V pin. Do not feed 5 V logic into ESP32 GPIO pins. Level-shift 5 V sensor or RFID signals, or use 3.3 V modules.

## Pin connections

| Component | ESP32 GPIO |
| --- | --- |
| OLED SDA | 21 |
| OLED SCL | 22 |
| Bay 1 IR sensor | 34 |
| Bay 2 IR sensor | 35 |
| Bay 3 IR sensor | 36 |
| Bay 4 IR sensor | 39 |
| Bay 1 green LED | 25 |
| Bay 2 green LED | 27 |
| Bay 3 green LED | 33 |
| Bay 4 green LED | 17 |
| Bay 1 red LED | 26 |
| Bay 2 red LED | 32 |
| Bay 3 red LED | 16 |
| Bay 4 red LED | 18 |
| Entrance IR sensor | 13 |
| Exit IR sensor | 14 |
| Servo signal | 4 |
| Buzzer signal | 0 |
| RC522 SDA / SS | 5 |
| RC522 RST | 15 |
| RC522 SCK | 23 |
| RC522 MISO | 19 |
| RC522 MOSI | 12 |
| RC522 3.3 V and GND | 3.3 V and common ground |

RC522 must be powered at 3.3 V. Bay sensors are plain `INPUT` and are treated as **LOW = occupied**. Entrance and exit sensors are `INPUT_PULLUP` and **LOW = vehicle present**. If your modules idle LOW, the gate or bay state will be inverted until the wiring or the comparisons in the sketch are changed.

## Software requirements

- Arduino IDE 2.x (or Arduino CLI)
- ESP32 Arduino board support
- Libraries:
  - Adafruit GFX Library
  - Adafruit SSD1306
  - MFRC522
  - ESP32Servo

`WiFi.h`, `WebServer.h`, `Wire.h`, and `SPI.h` come with the ESP32 core. Install the board package in Boards Manager and the four libraries in Library Manager. Select your ESP32 board and its serial port before uploading.

## Configure and upload

1. Open `sketch_oct6a.ino`.
2. Set `WIFI_NAME` and replace `WIFI_PASSWORD` with a unique password of at least 8 characters. Do not reuse a password from another network.
3. Put your card UIDs into `userUID`, one 4-byte row per user. Scan each card and read `Scanned UID:` at 115200 baud, then type those bytes into the array. User 1 is the first row and the first website option. Keep real UIDs out of public commits if they identify cards you use.
4. Match the pin table and the LOW-means-detected assumption to your wiring.
5. Upload the sketch.
6. Open Serial Monitor at **115200 baud** and note the access point name and IP.
7. Join that Wi-Fi network and open the printed IP in a browser.

## Quick demo sequence

1. Upload and join `SmartParking`.
2. Open `http://192.168.4.1`. All four bays should be **FREE**, four green LEDs on, OLED `Free: 4`.
3. Cover bay 1’s IR sensor. Slot 1 becomes **OCCUPIED**, its red LED turns on, OLED `Occupied: 1`.
4. Uncover it. The bay returns to **FREE**.
5. On Slot 2, choose User 1 and press **Reserve slot**. Slot 2 shows **RESERVED/ASSIGNED** and User 1’s name. OLED `Protected: 1`.
6. Scan User 1’s card. One beep, gate opens, then closes after 3 seconds.
7. Scan User 1 again before cancelling. One beep again, because the reservation is still there.
8. Scan a card that has no reservation. Two beeps, gate stays closed.
9. Trigger the entrance IR while Slot 2 is still reserved and another bay is free. The gate opens (unreserved space exists).
10. Reserve the other three bays too, leave them empty, and trigger the entrance IR again. The gate stays closed.
11. Trigger the exit IR. The gate opens even though no unreserved bay is free.
12. Cancel Slot 2 on the website. It returns to **FREE** and its green LED turns on.
13. Press the ESP32 reset button. Every reservation is gone. Rejoin Wi-Fi if the phone dropped the access point while the board rebooted.

## Notes and limitations

- This is a demonstration prototype. The site is plain HTTP with no login. Anyone connected to the ESP32 access point can reserve and cancel, so use a unique access-point password and do not use this design for sensitive or safety-critical access control.
- The public sketch contains only a password placeholder and unconfigured, zero-filled RFID rows. Set your own values locally before uploading; do not commit your configured password or real card IDs.
- GPIO 0 (buzzer), GPIO 12 (RFID MOSI), and GPIO 15 (RFID RST) are boot strapping pins on many ESP32 boards. If the board will not boot or will not flash, disconnect those wires, upload, then reconnect them. GPIO 34–39 are input-only, which is why the bay sensors use them.
- The servo angle, pulse width, and 3 second open time are starting values. Adjust them to the gate you built.
- `assignedUserForSlot` is reserved in the sketch for a held bay, but the current website only writes `reservedBySlot`. Cancelling clears that reservation. Nothing in this sketch writes a separate long-term assignment.

## Repository contents

```text
.
├── README.md
└── sketch_oct6a.ino
```
