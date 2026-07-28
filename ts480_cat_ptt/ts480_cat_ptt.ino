// Kenwood TS-480 CAT emulator — Arduino Nano
//
// Emulates just enough of the Kenwood TS-480's CAT command set for Hamlib
// (and therefore JS8Call) to treat this Nano as a real rig on its own COM
// port, so JS8Call's "CAT" PTT method keys/unkeys directly — no PC-side
// bridge script, no virtual serial port pair.
//
// Supported commands (Kenwood-style, ASCII, ';'-terminated):
//   ID;          -> "ID020;"            (TS-480 rig ID)
//   TX;          -> PTT on, no reply    (matches real Kenwood behavior)
//   RX;          -> PTT off, no reply
//   FA;          -> read dial frequency, 11-digit Hz
//   FAnnnnnnnnnnn; -> set dial frequency (this Nano has no real link to
//                  the transceiver's actual frequency -- this just changes
//                  what FA;/IF; report back, e.g. for accurate JS8Call
//                  logging when you change bands)
//   MD;          -> read mode (Kenwood mode digit)
//   MDn;         -> set mode
//   IF;          -> combined status string (see ifReply() below)
//   AI0;         -> ack, no-op (Hamlib sends this at connect to disable
//                  the rig's unsolicited auto-info mode)
//   anything else -> "?;" (Kenwood's standard "unrecognized command" reply)
//
// Two things worth knowing before relying on this:
//
// 1. IF;'s field layout follows Kenwood's documented spec for the parts
//    that matter (frequency, TX/RX flag, mode) but the less-documented
//    filler fields (step, RIT/XIT, tone) are best-effort and have not been
//    byte-verified against live Hamlib traffic. If JS8Call's PTT/frequency
//    *indicator* looks wrong, capture `rigctl -vvvvv` output and adjust
//    ifReply() to match. This does NOT affect actual keying, which goes
//    through TX;/RX; directly.
//
// 2. Opening the COM port resets a stock Nano (DTR-triggered auto-reset),
//    so the very first CAT command JS8Call sends right after connecting
//    can be lost while the Nano reboots (~1-2s). If Hamlib's initial ID;
//    check fails on first connect, just reconnect the rig in JS8Call once
//    more. A cap between RESET and GND disables auto-reset permanently if
//    this gets annoying.
//
// No unsolicited output is ever sent (no boot banner, no async fault
// message) -- anything printed outside of a direct command reply would
// desync Hamlib's request/response parsing.

const uint8_t PTT_OUT_PIN = 3;   // drives the PC817 optocoupler -> PTT
const uint8_t STATUS_LED  = LED_BUILTIN;

const unsigned long MAX_KEYDOWN_MS = 5UL * 60UL * 1000UL; // 5 min stuck-PTT guard

bool pttOn = false;
unsigned long keyDownSince = 0;
bool faultLatched = false;

unsigned long freqHz = 14074000UL; // default: 20m FT8/JS8 dial frequency
char modeCode = '2';               // Kenwood mode digit: 2 = USB

String cmdBuf;

void setPTT(bool on) {
  if (on == pttOn) return;
  pttOn = on;
  digitalWrite(PTT_OUT_PIN, on ? HIGH : LOW);
  digitalWrite(STATUS_LED, on ? HIGH : LOW);
  keyDownSince = on ? millis() : 0;
}

void printPadded(unsigned long val, uint8_t width) {
  char buf[12];
  snprintf(buf, sizeof(buf), "%0*lu", width, val);
  Serial.print(buf);
}

void sendId() {
  Serial.print("ID020;");
}

void sendFreq() {
  Serial.print("FA");
  printPadded(freqHz, 11);
  Serial.print(';');
}

void sendMode() {
  Serial.print("MD");
  Serial.print(modeCode);
  Serial.print(';');
}

// Kenwood IF status string. Field widths: freq[11] step[5] rit/xit[5]
// rit[1] xit[1] chan[2] tx/rx[1] mode[1] vfo[1] scan[1] split[1] tone[1]
// tonenum[2] reserved[2] = 35 chars body. Step/RIT/tone fields are filler
// (best-effort, see header comment); freq/tx-rx/mode are the load-bearing
// ones and match FA;/MD;/TX;/RX; state exactly.
void sendIF() {
  Serial.print("IF");
  printPadded(freqHz, 11);
  Serial.print("00000");   // frequency step (filler)
  Serial.print("+0000");   // RIT/XIT offset (filler)
  Serial.print('0');       // RIT off
  Serial.print('0');       // XIT off
  Serial.print("00");      // memory channel
  Serial.print(pttOn ? '1' : '0'); // TX/RX flag
  Serial.print(modeCode);  // mode
  Serial.print('0');       // VFO A
  Serial.print('0');       // scan off
  Serial.print('0');       // split off
  Serial.print('0');       // tone off
  Serial.print("00");      // tone number
  Serial.print("00");      // reserved
  Serial.print(';');
}

void handleCommand(const String &cmd) {
  if (cmd == "ID") {
    sendId();
  } else if (cmd == "TX") {
    if (!faultLatched) setPTT(true);
  } else if (cmd == "RX") {
    setPTT(false);
    faultLatched = false;
  } else if (cmd == "IF") {
    sendIF();
  } else if (cmd.startsWith("FA")) {
    if (cmd.length() > 2) {
      freqHz = cmd.substring(2).toInt();
    } else {
      sendFreq();
    }
  } else if (cmd.startsWith("MD")) {
    if (cmd.length() > 2) {
      modeCode = cmd.charAt(2);
    } else {
      sendMode();
    }
  } else if (cmd.startsWith("AI")) {
    // auto-info toggle -- we never send unsolicited data either way, just ack
  } else {
    Serial.print("?;");
  }
}

void setup() {
  pinMode(PTT_OUT_PIN, OUTPUT);
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(PTT_OUT_PIN, LOW);
  digitalWrite(STATUS_LED, LOW);

  Serial.begin(9600);
  cmdBuf.reserve(16);
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == ';') {
      handleCommand(cmdBuf);
      cmdBuf = "";
    } else if (c != '\r' && c != '\n') {
      cmdBuf += c;
      if (cmdBuf.length() > 15) cmdBuf = ""; // guard against garbage/noise
    }
  }

  if (pttOn && !faultLatched && millis() - keyDownSince > MAX_KEYDOWN_MS) {
    faultLatched = true;
    setPTT(false); // silent -- no unsolicited serial output, see header
  }
}
