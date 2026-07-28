# TS-480 CAT PTT Emulator — Arduino Nano

Alternative to `rig_ptt_interface/rig_ptt_interface.ino`'s serial `K`/`U`
byte protocol: this sketch answers just enough of the Kenwood TS-480 CAT
command set that JS8Call (via Hamlib) can key/unkey PTT directly, with no
PC-side bridge script or virtual serial port pair needed.

Same PTT output hardware as the other sketch — see the main
[README.md](../README.md#ptt-output-circuit-opto-isolated) for the
opto-isolated wiring (D3 -> PC817 -> rig PTT line, D13 as PTT-active LED).

## JS8Call setup

1. Flash `ts480_cat_ptt.ino` to the Nano.
2. In JS8Call: **Settings > Radio** — Rig = `Kenwood TS-480HX` (or `TS-480SAT`,
   they use the same CAT command set), CAT Serial Port = the Nano's COM
   port, PTT Method = `CAT`, baud rate = `9600`.
3. Click **Test CAT** / connect. If it fails once on the very first try,
   just reconnect — see the auto-reset gotcha below.
4. Key up from JS8Call and confirm D13 lights and the rig's PTT line
   engages.

## Known rough edges

- **Frequency/mode are fake.** The Nano has no real link to the
  transceiver's dial frequency, so `FA;`/`MD;`/`IF;` report whatever this
  sketch has stored (default 14074000 Hz / USB), not the real radio. Update
  it by sending `FA00014313000;`-style commands yourself (e.g. from a
  terminal) when you change bands, or your JS8Call logs will show the wrong
  frequency.
- **`IF;`'s filler fields are unverified.** The frequency, TX/RX flag, and
  mode digit follow Kenwood's documented layout and are what actually
  matters. The step/RIT/tone filler fields are best-effort and haven't been
  checked against real Hamlib traffic — if JS8Call's rig-status indicator
  looks wrong, capture `rigctl -vvvvv` output and adjust `sendIF()` in the
  sketch. This doesn't affect actual keying, which goes through `TX;`/`RX;`
  directly.
- **Nano auto-reset on connect.** Opening the COM port resets a stock
  Nano, so the very first CAT command JS8Call sends (usually `ID;`) can
  arrive while the Nano is still rebooting and get lost — if the initial
  rig check fails, just reconnect once more. A capacitor between RESET and
  GND disables auto-reset permanently if this becomes annoying.
- The sketch never sends unsolicited serial output (no boot banner, no
  async fault message) — anything sent outside of a direct command reply
  would desync Hamlib's request/response parsing. The 5-minute stuck-PTT
  watchdog from the other sketch is still here, but it fails silently
  (LED goes off); there's no serial fault message like the `K`/`U` version
  prints.
