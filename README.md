# ESP32 Smart Parking System

An ESP32 based parking management prototype with four parking bays. It combines IR sensors, status LEDs, an OLED display, an RC522 RFID reader, a servo operated gate, a buzzer, and a web interface hosted by the ESP32.

## Features

- Shows each bay as free, occupied, or reserved/assigned on the website.
- Displays occupied, protected, and free bay counts on a 128×64 OLED.
- Uses green and red LEDs to indicate whether each bay is available.
- Lets a user reserve or cancel a reservation through the web page.
- Opens the entrance gate for a valid reservation, or for an unreserved vehicle when a free unreserved bay exists.
- Opens the exit gate when the exit IR sensor detects a vehicle.
- Gives one buzzer beep for a valid RFID reservation and two beeps when an RFID scan is denied.
- Closes the servo gate after three seconds.

## Hardware requirements

- ESP32 development board (the sketch uses the `WiFi.h` and `WebServer.h` ESP32 APIs)
- 4 IR bay sensors with digital outputs
- 2 IR gate sensors: entrance and exit
- 4 green LEDs and 4 red LEDs, with suitable current-limiting resistors
- 128×64 SSD1306 I²C OLED display (configured for address `0x3C`)
- MFRC522 / RC522 RFID reader and compatible RFID cards or tags
- Servo motor for the gate
- Active buzzer compatible with the selected GPIO output
- Breadboard, jumper wires, and a suitable power supply

Use a regulated supply appropriate for the ESP32 and peripherals. Servo motors can draw more current than an ESP32 board can supply; power the servo from an appropriate external supply and connect its ground to ESP32 ground. Check module logic voltage compatibility before wiring. Do not connect 5 V signals directly to ESP32 GPIO pins.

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
| RC522 power and ground | Connect to suitable supply and common ground |

The bay sensor inputs are configured as `INPUT` and the code treats **LOW as occupied**. The entrance and exit sensors use `INPUT_PULLUP` and are treated as active LOW (LOW means a vehicle is detected). Confirm that your sensor modules produce these levels; adjust the code or wiring if they do not.

## Software requirements

- Arduino IDE 2.x or Arduino CLI
- ESP32 Arduino board support package
- Libraries:
  - Adafruit GFX Library
  - Adafruit SSD1306
  - MFRC522
  - ESP32Servo
- The ESP32 core provides `WiFi.h`, `WebServer.h`, `Wire.h`, and `SPI.h`.

Install the ESP32 board package and listed libraries using Arduino IDE's Boards Manager and Library Manager. Select your ESP32 board and its serial port before uploading.

## Configure and upload

1. Open `sketch_oct6a.ino` in Arduino IDE.
2. Review the Wi-Fi access point name and password near the top of the sketch. Change them to values you want to use. Keep the password at least 8 characters for a WPA2 protected access point.
3. Replace the four example RFID UIDs in `userUID` with the UIDs of your own cards. The sketch expects four-byte UIDs. Read a card's UID in the Serial Monitor at 115200 baud, then enter its bytes in the array.
4. Check the pin map and sensor active levels against your wiring.
5. Install the required libraries, select the board and port, and upload the sketch.
6. Open Serial Monitor at **115200 baud**. On startup it prints the access point name and IP address.
7. Connect a phone or computer to the ESP32 access point and visit the printed IP address in a browser (commonly `192.168.4.1`).

## How access works

- A reservation is created from the web page by selecting a currently free bay and one of the four configured users.
- Scanning a registered user's card opens the gate only if that user has a reservation and the reserved bay is not occupied.
- A registered user without a reservation is denied by RFID. The entrance sensor can still grant access when an unreserved bay is free.
- A bay with a pending reservation or an RFID assignment is treated as protected and is not offered for ordinary entrance access.
- The exit sensor can open the gate regardless of bay availability.
- Reservations and assignments are held in RAM. They are cleared when the ESP32 restarts or loses power.

## Notes and limitations

- This is a prototype for demonstration. The web server uses plain HTTP and has no user authentication; anyone connected to the ESP32 access point can access its reservation controls.
- The example sketch contains Wi-Fi credentials and registered card UIDs. Configure your own values before sharing the source publicly, and avoid committing private credentials or personal card identifiers.
- The gate is represented by a servo angle of 0° closed and 90° open. Adjust `GATE_CLOSED`, `GATE_OPEN`, and the servo attachment pulse range for your mechanism.
- GPIO 0, 12, and 15 are ESP32 boot strapping pins on many boards. Attached circuits can affect startup or flashing; if the board does not boot reliably, check those connections and your specific board's pin guidance.
- Confirm the board's pin capabilities and electrical limits before connecting hardware. In particular, GPIO 34–39 are input-only pins, which is suitable for the bay sensor inputs.

## Repository contents

```text
.
├── README.md
└── sketch_oct6a.ino
```

