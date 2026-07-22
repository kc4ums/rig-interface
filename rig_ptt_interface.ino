// Rig PTT keying interface — Arduino Nano
// PC software sends a command byte over the USB serial (COM) port; the Nano
// fires an opto-isolated digital output to key the transmitter's PTT line.
// See README.md for wiring.

const uint8_t PTT_OUT_PIN = 3;   // drives the PC817 optocoupler -> PTT
const uint8_t STATUS_LED  = LED_BUILTIN;

const char KEY_CMD   = 'K'; // key PTT on
const char UNKEY_CMD = 'U'; // key PTT off

const unsigned long MAX_KEYDOWN_MS = 5UL * 60UL * 1000UL; // 5 min stuck-PTT guard

bool pttOn = false;
unsigned long keyDownSince = 0;
bool faultLatched = false;

void setPTT(bool on) {
  if (on == pttOn) return;
  pttOn = on;
  digitalWrite(PTT_OUT_PIN, on ? HIGH : LOW);
  digitalWrite(STATUS_LED, on ? HIGH : LOW);
  keyDownSince = on ? millis() : 0;
  Serial.println(on ? "PTT:ON" : "PTT:OFF");
}

void setup() {
  pinMode(PTT_OUT_PIN, OUTPUT);
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(PTT_OUT_PIN, LOW);
  digitalWrite(STATUS_LED, LOW);

  Serial.begin(9600);
  Serial.println("rig-ptt ready");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == KEY_CMD && !faultLatched) {
      setPTT(true);
    } else if (c == UNKEY_CMD) {
      setPTT(false);
      faultLatched = false; // explicit unkey clears any prior fault
    }
  }

  if (pttOn && !faultLatched && millis() - keyDownSince > MAX_KEYDOWN_MS) {
    faultLatched = true;
    setPTT(false);
    Serial.println("FAULT:MAX_KEYDOWN_EXCEEDED");
  }
}
