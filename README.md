# Arduino Nano Rig PTT Interface (serial-command keyed)

Keys a transmitter's PTT line from PC rig-control software or a script,
over the Nano's normal USB-serial COM port — no RTS/CTS hardware line
involved. The PC sends a single ASCII byte, the Nano fires an opto-isolated
digital output to key the rig:

- `K` → PTT on
- `U` → PTT off

This sidesteps a real limitation: a stock Nano's onboard USB-serial bridge
chip (FTDI FT232RL or CH340G) does have RTS#/CTS# hardware pins, but they
aren't wired out to any Nano header — using them for real would mean
soldering a bodge wire onto the bridge chip itself. Driving PTT with plain
serial bytes instead needs no hardware mod at all, and is simple to script
from Python (`ser.write(b'K')`) or any language with serial support.

If your PC-side software is fixed to a specific PTT method (e.g. WSJT-X's
"RTS" option) and can't send raw bytes, say so and the RTS-sensing version
can be brought back.

## Using this with JS8Call

JS8Call (via Hamlib) can only key PTT by asserting RTS/DTR or sending a
rig-specific CAT command — it has no way to send the Nano's raw `K`/`U`
bytes directly. `bridge/js8call_ptt_bridge.py` bridges the gap: it sits on
one end of a virtual null-modem serial pair, watches the RTS (or DTR) line
JS8Call toggles on the other end, and forwards `K`/`U` to the Nano's real
COM port.

1. Install [com0com](https://sourceforge.net/projects/com0com/) and create
   a virtual port pair, e.g. `COM8 <-> COM9`.
2. In JS8Call: **Settings > Radio** — Rig = `None`, PTT Method = `RTS` (or
   `DTR`), Serial Port = `COM8`.
3. `pip install pyserial`, then run:
   ```
   python bridge/js8call_ptt_bridge.py --nano-port COM5 --bridge-port COM9 --line rts
   ```
   (substitute the Nano's actual COM port for `COM5`, and `--line dtr` if
   you picked DTR in step 2.)
4. Key up from JS8Call and confirm the bridge script logs `PTT ON`/`PTT
   OFF` and D13 on the Nano follows.

## PTT output circuit (opto-isolated)

Isolating the Nano/PC from the rig's PTT line and chassis ground avoids
ground loops and protects the Nano (and your PC's USB port) if RF gets into
the shack wiring.

```
Nano D3 --[330Ω]--> PC817 pin 1 (anode)
GND      -----------> PC817 pin 2 (cathode)

Rig PTT tip -----> PC817 pin 4 (collector)
Rig PTT ring/gnd -> PC817 pin 3 (emitter)
```

Parts:
- PC817 (or similar) optocoupler
- 330Ω resistor (LED side current limit, ~10mA at 5V)
- Cable/plug matching your rig's PTT/mic connector (many rigs: PTT = ring or
  a dedicated pin, shorted to ground to key)

When D3 goes HIGH, the optocoupler's output transistor turns on and shorts
the rig's PTT line to ground — this is the standard "PTT-to-ground" keying
convention used by most Icom/Yaesu/Kenwood rigs. If your rig instead expects
PTT-to-plus keying, swap in a relay module (dry contacts) instead of the
optocoupler so polarity doesn't matter.

## Wiring summary

| Nano pin | Connects to |
|---|---|
| D3 | PC817 pin 1 via 330Ω resistor |
| GND | PC817 pin 2 |
| D13 (onboard LED) | used automatically as a PTT-active indicator |

No connection to the USB bridge chip's RTS/CTS pins is needed — the Nano
just reads bytes over the normal serial data path.

## Firmware behavior (`rig_ptt_interface.ino`)

- `K` byte received → PTT on. `U` byte received → PTT off.
- 5-minute stuck-key safety timeout: if PTT stays on continuously longer
  than that, the sketch forces it off and prints
  `FAULT:MAX_KEYDOWN_EXCEEDED`. Sending `U` clears the fault. Adjust
  `MAX_KEYDOWN_MS` if your mode needs longer keydowns (e.g. slow-scan
  digital modes).
- Prints `PTT:ON` / `PTT:OFF` over serial on every state change, so you can
  verify behavior in the Arduino Serial Monitor before hooking up the rig.

## Bringing it up

1. Flash `rig_ptt_interface.ino` to the Nano.
2. Open the Serial Monitor at 9600 baud (set line ending to "No line ending"
   so it doesn't send extra `\r\n` bytes). Type `K`, confirm `PTT:ON` prints
   and D13 lights; type `U`, confirm `PTT:OFF`.
3. From your control script: open the Nano's COM port at 9600 baud and write
   `b'K'` / `b'U'` to key/unkey. Confirm the same `PTT:ON`/`PTT:OFF` behavior.
4. Only after that checks out, connect the optocoupler output to the rig's
   actual PTT line and do a low-power key-up test before running it at full
   power.
