
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>

// =====================================================
// WIFI WEBSITE
// =====================================================
const char* WIFI_NAME = "SmartParking";
const char* WIFI_PASSWORD = "CHANGE_ME_TO_A_UNIQUE_PASSWORD";

WebServer server(80);

// =====================================================
// OLED
// =====================================================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1
);

// =====================================================
// PARKING SLOT SENSORS
// LOW = OCCUPIED, HIGH = FREE
// =====================================================
const int slotIR[4] = {34, 35, 36, 39};

const int greenLED[4] = {25, 27, 33, 17};
const int redLED[4]   = {26, 32, 16, 18};

// =====================================================
// GATE IR SENSORS
// Assumption: each sensor output is LOW when a vehicle is detected.
// GPIO 13 = entrance; GPIO 14 = exit.
// =====================================================
#define ENTRANCE_IR_PIN 13
#define EXIT_IR_PIN 14

bool entranceWasDetected = false;
bool exitWasDetected = false;
unsigned long lastEntranceTrigger = 0;
unsigned long lastExitTrigger = 0;
const unsigned long ENTRANCE_DEBOUNCE_MS = 1000;
const unsigned long EXIT_DEBOUNCE_MS = 1000;

// =====================================================
// SERVO
// =====================================================
#define SERVO_PIN 4
#define BUZZER_PIN 0  // Separate buzzer signal wire connected to ESP32 GPIO 0
#define GATE_CLOSED 0
#define GATE_OPEN 90

Servo gateServo;

bool gateIsOpen = false;
unsigned long gateOpenedAt = 0;
const unsigned long GATE_OPEN_TIME = 3000;

// =====================================================
// RFID RC522
// =====================================================
#define RFID_SS 5
#define RFID_RST 15
#define RFID_SCK 23
#define RFID_MISO 19
#define RFID_MOSI 12

MFRC522 rfid(RFID_SS, RFID_RST);

// =====================================================
// FOUR CONFIGURABLE RFID USERS
// =====================================================
const byte userUID[4][4] = {
  {0x00, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x00, 0x00}
};

const char* userNames[4] = {
  "User 1", "User 2", "User 3", "User 4"
};

// Arrays are indexed by SLOT.
// -1 means no user assigned.
int reservedBySlot[4] = {-1, -1, -1, -1};
int assignedUserForSlot[4] = {-1, -1, -1, -1};

// =====================================================
// RFID AND SLOT HELPERS
// =====================================================
int findUser(byte* uid, byte size) {
  if (size != 4) return -1;

  for (int u = 0; u < 4; u++) {
    bool configured = false;
    for (int i = 0; i < 4; i++) {
      if (userUID[u][i] != 0) {
        configured = true;
        break;
      }
    }
    if (!configured) continue;

    bool match = true;

    for (int i = 0; i < 4; i++) {
      if (uid[i] != userUID[u][i]) {
        match = false;
        break;
      }
    }

    if (match) return u;
  }

  return -1;
}

bool slotOccupied(int s) {
  return digitalRead(slotIR[s]) == LOW;
}

bool slotProtected(int s) {
  return reservedBySlot[s] != -1 ||
         assignedUserForSlot[s] != -1;
}

bool slotAvailable(int s) {
  return !slotOccupied(s) && !slotProtected(s);
}

int findAvailableSlot() {
  for (int s = 0; s < 4; s++) {
    if (slotAvailable(s)) return s;
  }

  return -1;
}

int findReservedSlotForUser(int user) {
  for (int s = 0; s < 4; s++) {
    if (reservedBySlot[s] == user) return s;
  }

  return -1;
}

int findAssignedSlotForUser(int user) {
  for (int s = 0; s < 4; s++) {
    if (assignedUserForSlot[s] == user) return s;
  }

  return -1;
}

// =====================================================
// SERVO GATE
// =====================================================
void openGate(const char* reason) {
  // Never restart the gate timer if already open.
  if (gateIsOpen) {
    Serial.println("Gate is already open; ignoring repeat trigger.");
    return;
  }

  Serial.print("GATE OPEN: ");
  Serial.println(reason);

  gateServo.write(GATE_OPEN);
  gateIsOpen = true;
  gateOpenedAt = millis();
}

void updateGate() {
  if (gateIsOpen &&
      millis() - gateOpenedAt >= GATE_OPEN_TIME) {
    gateServo.write(GATE_CLOSED);
    gateIsOpen = false;
    Serial.println("GATE CLOSED");
  }
}

// =====================================================
// PARKING LEDs
// =====================================================
void updateLEDs() {
  for (int s = 0; s < 4; s++) {
    bool freeSlot = slotAvailable(s);

    digitalWrite(greenLED[s], freeSlot ? HIGH : LOW);
    digitalWrite(redLED[s], freeSlot ? LOW : HIGH);
  }
}

// =====================================================
// OLED
// =====================================================
void updateOLED() {
  int occupied = 0;
  int protectedCount = 0;
  int freeCount = 0;

  for (int s = 0; s < 4; s++) {
    if (slotOccupied(s)) {
      occupied++;
    } else if (slotProtected(s)) {
      protectedCount++;
    } else {
      freeCount++;
    }
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(8, 0);
  display.println("PARKING");

  display.setTextSize(1);
  display.setCursor(0, 27);
  display.print("Occupied: ");
  display.println(occupied);

  display.setCursor(0, 39);
  display.print("Protected: ");
  display.println(protectedCount);

  display.setCursor(0, 51);
  display.print("Free: ");
  display.println(freeCount);

  display.display();
}

// =====================================================
// BUZZER FEEDBACK
// One beep = valid RFID reservation
// Two beeps = RFID denied
// =====================================================
void singleBeep() {
  tone(BUZZER_PIN, 2000);
  delay(150);
  noTone(BUZZER_PIN);
}

void wrongCardBeep() {
  for (int i = 0; i < 2; i++) {
    tone(BUZZER_PIN, 2000);
    delay(120);
    noTone(BUZZER_PIN);
    if (i == 0) delay(150);
  }
}

// =====================================================
// RFID ACCESS: RFID IS ONLY FOR RESERVED USERS
// A scanned card without a reservation does NOT open the gate.
// =====================================================
void processRFID() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  Serial.print("Scanned UID: ");
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
    Serial.print(rfid.uid.uidByte[i], HEX);
    Serial.print(i + 1 < rfid.uid.size ? ' ' : '\n');
  }

  int user = findUser(rfid.uid.uidByte, rfid.uid.size);
  int reservedSlot = (user >= 0) ? findReservedSlotForUser(user) : -1;

  if (user < 0) {
    Serial.println("RFID DENIED: UNKNOWN CARD. RFID is only for reserved users.");
    wrongCardBeep();
  } else if (reservedSlot < 0) {
    Serial.print("RFID DENIED: ");
    Serial.print(userNames[user]);
    Serial.println(" has no reservation. Use the entrance IR only if an unreserved slot is available.");
    wrongCardBeep();
  } else if (slotOccupied(reservedSlot)) {
    Serial.println("RFID DENIED: YOUR RESERVED SLOT IS OCCUPIED");
    wrongCardBeep();
  } else {
    Serial.print("RESERVATION VERIFIED: ");
    Serial.print(userNames[user]);
    Serial.print(" has slot ");
    Serial.println(reservedSlot + 1);
    singleBeep();
    openGate("RFID - VALID RESERVATION");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(250);
}

// =====================================================
// ENTRANCE IR ACCESS: NON-RESERVED PARKING ONLY
// If at least one genuinely free, unreserved slot exists,
// a vehicle detected by the entrance IR can open the gate.
// Reserved/assigned spaces are excluded by slotAvailable().
// =====================================================
void processEntranceIR() {
  bool vehicleDetected = (digitalRead(ENTRANCE_IR_PIN) == LOW);

  // Trigger only on a new detection, not continuously while the
  // vehicle remains in front of the sensor.
  if (vehicleDetected && !entranceWasDetected &&
      millis() - lastEntranceTrigger >= ENTRANCE_DEBOUNCE_MS) {
    lastEntranceTrigger = millis();
    int freeSlot = findAvailableSlot();

    if (freeSlot >= 0) {
      Serial.print("ENTRANCE IR: ACCESS GRANTED - unreserved slot ");
      Serial.println(freeSlot + 1);
      openGate("ENTRANCE IR - UNRESERVED SLOT AVAILABLE");
    } else {
      Serial.println("ENTRANCE IR: ACCESS DENIED - NO FREE UNRESERVED SLOT");
    }
  }

  entranceWasDetected = vehicleDetected;
}

// =====================================================
// EXIT IR ACCESS
// Exit is always allowed, regardless of parking availability.
// GPIO 14 triggers the gate when a vehicle is detected.
// =====================================================
void processExitIR() {
  bool vehicleDetected = (digitalRead(EXIT_IR_PIN) == LOW);

  // Trigger once when the sensor changes from no vehicle to vehicle.
  if (vehicleDetected && !exitWasDetected &&
      millis() - lastExitTrigger >= EXIT_DEBOUNCE_MS) {
    lastExitTrigger = millis();
    Serial.println("EXIT IR GPIO 14: VEHICLE DETECTED - OPENING GATE");
    openGate("EXIT IR - VEHICLE LEAVING");
  }

  exitWasDetected = vehicleDetected;
}

// =====================================================
// WEBSITE HTML
// =====================================================
String makePage() {
  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Smart Parking</title>
<style>
body{font-family:Arial;background:#101827;color:white;margin:0;padding:20px}
h1{text-align:center}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:15px}
.card{background:#1f2937;padding:18px;border-radius:12px}
.status{font-weight:bold;padding:7px;border-radius:6px;display:inline-block}
.free{background:#14532d;color:#bbf7d0}
.occupied{background:#7f1d1d;color:#fecaca}
.protected{background:#713f12;color:#fef3c7}
button,select{padding:10px;margin-top:8px;border:0;border-radius:6px;width:100%}
.reserve{background:#16a34a;color:white}
.cancel{background:#dc2626;color:white}
button:disabled{background:#4b5563;color:#9ca3af;opacity:.45}
small{overflow-wrap:anywhere}
</style>
</head>
<body>
<h1>Smart Parking System</h1>
<p id="summary">Loading status...</p>
<div id="slots" class="grid"></div>
<script>
async function refresh(){
 // Preserve dropdown choices before rebuilding the cards.
 // Without this, the 2-second refresh resets every dropdown to User 1.
 const selectedUsers = [];
 for(let i=0;i<4;i++){
   const existing = document.getElementById('u'+i);
   selectedUsers[i] = existing ? existing.value : '0';
 }
 try {
 const r=await fetch('/status', {cache:'no-store'});
 if(!r.ok) throw new Error('Status request failed');
 const d=await r.json();
 document.getElementById('summary').textContent =
   'Occupied: '+d.occupied+' | Reserved/Assigned: '+d.protected+
   ' | Available: '+d.free;

 let html='';
 d.slots.forEach((s,i)=>{
   let cls=s.state==='FREE'?'free':
     (s.state==='OCCUPIED'?'occupied':'protected');

   html+=`<div class="card">
     <h2>Slot ${i+1}</h2>
     <p class="status ${cls}">${s.state}</p>
     <p>Assigned / reserved UID:<br><small>${s.owner}</small></p>
     <label>RFID user</label>
     <select id="u${i}">
       <option value="0">User 1</option>
       <option value="1">User 2</option>
       <option value="2">User 3</option>
       <option value="3">User 4</option>
     </select>
     <button class="reserve" ${s.state!=='FREE'?'disabled':''}
       onclick="reserve(${i})">Reserve slot</button>
     <button class="cancel" ${Number(s.reservedBy)<0?'disabled':''}
       onclick="cancelReservation(${i})">Cancel reservation</button>
   </div>`;
 });
 document.getElementById('slots').innerHTML=html;
 // Restore the user's previous selection after refreshing slot status.
 for(let i=0;i<4;i++){
   const select = document.getElementById('u'+i);
   if(select) select.value = selectedUsers[i];
 }
 } catch(e) {
   document.getElementById('summary').textContent = 'Website connection error. Reload the page.';
 }
}
async function reserve(slot){
 const user=document.getElementById('u'+slot).value;
 try {
   const r=await fetch('/reserve?slot='+slot+'&user='+user, {cache:'no-store'});
   alert(await r.text());
   await refresh();
 } catch(e) { alert('Could not contact ESP32. Check Wi-Fi connection.'); }
}
async function cancelReservation(slot){
 try {
   const r=await fetch('/cancel?slot='+slot, {cache:'no-store'});
   const message=await r.text();
   alert(message);
   await refresh();
 } catch(e) { alert('Could not contact ESP32. Check Wi-Fi connection.'); }
}
refresh();
setInterval(refresh,2000);
</script>
</body>
</html>
)rawliteral";

  return page;
}

// =====================================================
// WEBSITE ROUTES
// =====================================================
void handleHome() {
  server.send(200, "text/html", makePage());
}

void handleStatus() {
  int occupied = 0;
  int protectedCount = 0;
  int freeCount = 0;

  String json = "{\"slots\":[";

  for (int s = 0; s < 4; s++) {
    bool occ = slotOccupied(s);
    bool prot = slotProtected(s);

    String state;
    String owner = "None";

    if (occ) {
      state = "OCCUPIED";
      occupied++;
    } else if (prot) {
      state = "RESERVED/ASSIGNED";
      protectedCount++;
    } else {
      state = "FREE";
      freeCount++;
    }

    int ownerUser = reservedBySlot[s] != -1
                      ? reservedBySlot[s]
                      : assignedUserForSlot[s];

    if (ownerUser != -1) {
      owner = userNames[ownerUser];
    }

    if (s > 0) json += ",";

    json += "{\"state\":\"" + state +
            "\",\"owner\":\"" + owner +
            "\",\"reservedBy\":" +
            String(reservedBySlot[s]) + "}";
  }

  json += "],\"occupied\":" + String(occupied) +
          ",\"protected\":" + String(protectedCount) +
          ",\"free\":" + String(freeCount) + "}";

  server.send(200, "application/json", json);
}

void handleReserve() {
  if (!server.hasArg("slot") || !server.hasArg("user")) {
    server.send(400, "text/plain", "Missing slot or user");
    return;
  }

  int s = server.arg("slot").toInt();
  int u = server.arg("user").toInt();

  if (s < 0 || s > 3 || u < 0 || u > 3) {
    server.send(400, "text/plain", "Invalid selection");
    return;
  }

  if (!slotAvailable(s)) {
    server.send(409, "text/plain", "Slot is not available");
    return;
  }

  if (findReservedSlotForUser(u) != -1 ||
      findAssignedSlotForUser(u) != -1) {
    server.send(409, "text/plain",
                "User already has a reservation or assignment");
    return;
  }

  reservedBySlot[s] = u;

  // FIXED: Arduino String conversion avoids the C++ error.
  server.send(
    200,
    "text/plain",
    String("Reservation created for ") + userNames[u]
  );
}

void handleCancel() {
  if (!server.hasArg("slot")) {
    server.send(400, "text/plain", "Missing slot");
    return;
  }

  int s = server.arg("slot").toInt();

  if (s < 0 || s > 3) {
    server.send(400, "text/plain", "Invalid slot");
    return;
  }

  if (reservedBySlot[s] == -1) {
    server.send(409, "text/plain", "No pending reservation on this slot. If you already scanned an RFID in an older sketch, restart the ESP32 and create the reservation again.");
    return;
  }

  reservedBySlot[s] = -1;
  Serial.print("Website cancelled reservation for slot ");
  Serial.println(s + 1);
  server.send(200, "text/plain", "Reservation cancelled successfully");
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  if (String(WIFI_PASSWORD) == "CHANGE_ME_TO_A_UNIQUE_PASSWORD") {
    Serial.println("Set WIFI_PASSWORD to a unique password before uploading.");
    while (true) delay(1000);
  }

  // OLED
  Wire.begin(OLED_SDA, OLED_SCL);

  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(8, 12);
    display.println("SMART");
    display.setCursor(8, 36);
    display.println("PARKING");
    display.display();
    delay(1000);
  } else {
    Serial.println("OLED NOT FOUND");
  }

  // Gate IR sensors (active LOW when a vehicle is detected)
  pinMode(ENTRANCE_IR_PIN, INPUT_PULLUP);
  pinMode(EXIT_IR_PIN, INPUT_PULLUP);
  entranceWasDetected = (digitalRead(ENTRANCE_IR_PIN) == LOW);
  exitWasDetected = (digitalRead(EXIT_IR_PIN) == LOW);

  // Parking sensors and LEDs
  for (int s = 0; s < 4; s++) {
    pinMode(slotIR[s], INPUT);
    pinMode(greenLED[s], OUTPUT);
    pinMode(redLED[s], OUTPUT);
  }

  // Buzzer
  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN);

  // Servo
  gateServo.setPeriodHertz(50);
  gateServo.attach(SERVO_PIN, 500, 2400);
  gateServo.write(GATE_CLOSED);

  // RFID
  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI, RFID_SS);
  rfid.PCD_Init();

  // Wi-Fi access point
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_NAME, WIFI_PASSWORD);

  Serial.println();
  Serial.println("SMART PARKING READY");
  Serial.print("Website Wi-Fi: ");
  Serial.println(WIFI_NAME);
  Serial.print("Website IP: ");
  Serial.println(WiFi.softAPIP());
  Serial.println("ACCESS LOGIC: RFID opens gate ONLY for a valid reservation.");
  Serial.println("Entrance IR GPIO 13 opens only when an unreserved slot is available.");
  Serial.println("Exit IR GPIO 14 opens the gate whenever a vehicle is detected.");
  Serial.println("IR sensor outputs assumed LOW on detection. Buzzer: GPIO 0; one beep for valid RFID, two for denied RFID.");
  Serial.println("Gate closes after 3 seconds.");

  server.on("/", handleHome);
  server.on("/status", handleStatus);
  server.on("/reserve", handleReserve);
  server.on("/cancel", handleCancel);
  server.begin();

  updateLEDs();
  updateOLED();
}

// =====================================================
// MAIN LOOP
// =====================================================
void loop() {
  server.handleClient();

  processRFID();
  processEntranceIR();
  processExitIR();
  updateGate();

  updateLEDs();
  updateOLED();

  delay(20);
}
