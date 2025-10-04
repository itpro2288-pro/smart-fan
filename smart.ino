#include <SoftwareSerial.h>

// Pins
const int pwmPin = 9;      // PWM to fan (blue)
const int tachPin = 2;     // tachometer (green) - interrupt
const int btRxPin = 10;    // HC-05 TX -> Arduino rx (SoftwareSerial RX)
const int btTxPin = 11;    // HC-05 RX <- Arduino tx (SoftwareSerial TX) (use voltage divider)

// SoftwareSerial for Bluetooth
SoftwareSerial BTSerial(btRxPin, btTxPin); // RX, TX

volatile unsigned int tachCount = 0;
unsigned long lastReport = 0;
int currentSpeed = 255;   // 0-255
bool fanOn = false;

void setup() {
  pinMode(pwmPin, OUTPUT);
  pinMode(tachPin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(tachPin), onTach, FALLING);

  // Start hardware Serial for PC debug
  Serial.begin(115200);
  delay(50);
  Serial.println("Smart Fan + Bluetooth Ready");

  // Start BT serial at 9600 (HC-05 default)
  BTSerial.begin(9600);
  sendBoth("BT Ready. Send ON, OFF, SPEED <0-255>, STATUS");
  analogWrite(pwmPin, 0); // off initially
}

void loop() {
  // Handle incoming from Bluetooth
  if (BTSerial.available()) {
    String cmd = BTSerial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length()) {
      handleCommand(cmd);
    }
  }

  // Also allow commands from PC serial (optional)
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length()) {
      handleCommand(cmd);
    }
  }

  // Periodically report RPM and status every 1s
  if (millis() - lastReport >= 1000) {
    unsigned int pulses = tachCount;
    unsigned int rpm = pulses * 30; // assume 2 pulses per rev
    tachCount = 0;
    lastReport = millis();
    char buf[80];
    sprintf(buf, "STATUS | ON=%d | PWM=%d | RPM=%u", fanOn ? 1 : 0, currentSpeed, rpm);
    sendBoth(String(buf));
  }
}

void handleCommand(String s) {
  s.trim();
  s.toUpperCase();

  // ON
  if (s == "ON") {
    fanOn = true;
    if (currentSpeed == 0) currentSpeed = 255;
    analogWrite(pwmPin, currentSpeed);
    sendBoth("OK: FAN ON");
    return;
  }

  // OFF
  if (s == "OFF") {
    fanOn = false;
    analogWrite(pwmPin, 0);
    sendBoth("OK: FAN OFF");
    return;
  }

  // SPEED n
  if (s.startsWith("SPEED")) {
    // extract integer after SPEED
    int v = 0;
    int i = 5;
    while (i < s.length() && !isDigit(s.charAt(i))) i++;
    if (i < s.length()) v = s.substring(i).toInt();
    v = constrain(v, 0, 255);
    currentSpeed = v;
    if (fanOn) analogWrite(pwmPin, currentSpeed);
    sendBoth("OK: SPEED=" + String(currentSpeed));
    return;
  }

  // STATUS request
  if (s == "STATUS") {
    // immediate status (quick)
    // We'll compute pulses into rpm (not reset)
    // peek pulses since last reset
    unsigned int pulses = tachCount;
    unsigned int rpm = pulses * 30;
    sendBoth("STATUS | ON=" + String(fanOn ? 1 : 0) + " | PWM=" + String(currentSpeed) + " | RPM=" + String(rpm));
    return;
  }

  // unknown
  sendBoth("ERR: Unknown command. Use ON, OFF, SPEED <0-255>, STATUS");
}

void sendBoth(String msg) {
  // Send to both BT and Serial monitor
  Serial.println(msg);
  BTSerial.println(msg);
}

// Tachometer ISR
void onTach() {
  tachCount++;
}

