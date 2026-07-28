#!/usr/bin/env python3
"""
Bridges JS8Call's RTS/DTR PTT signal to the Nano's serial K/U protocol.

JS8Call (via Hamlib) can only key PTT by asserting RTS or DTR on a serial
port -- it can't send the Nano's raw 'K'/'U' command bytes directly. This
script sits on the "other end" of a virtual null-modem serial pair (e.g.
made with com0com): JS8Call opens one end and toggles RTS/DTR to key PTT;
this script watches the paired end's CTS/DSR input (which reflects the
remote RTS/DTR state) and forwards 'K'/'U' to the real Nano PTT interface.

    JS8Call --RTS--> [virtual port A] <==null-modem==> [virtual port B] --this script--> Nano COM port --K/U-->

Setup:
1. Install com0com and create a virtual pair, e.g. COM8 <-> COM9.
2. In JS8Call: Settings > Radio > Rig = "None", PTT Method = RTS (or DTR),
   Serial Port = COM8 (the port JS8Call itself opens).
3. Run this script pointing --bridge-port at COM9 (the paired port) and
   --nano-port at the Nano's real COM port.

Requires: pip install pyserial
"""

import argparse
import sys
import time

import serial


def open_serial(port, baud=None):
    while True:
        try:
            if baud:
                return serial.Serial(port, baudrate=baud)
            return serial.Serial(port)
        except serial.SerialException as e:
            print(f"[bridge] can't open {port}: {e}; retrying in 2s", file=sys.stderr)
            time.sleep(2)


def main():
    ap = argparse.ArgumentParser(description="JS8Call RTS/DTR -> Nano PTT bridge")
    ap.add_argument("--nano-port", required=True, help="Real Nano COM port, e.g. COM5")
    ap.add_argument("--bridge-port", required=True,
                     help="Virtual serial port paired with the one JS8Call opens, e.g. COM9")
    ap.add_argument("--line", choices=["rts", "dtr"], default="rts",
                     help="Which control line JS8Call is toggling (must match its PTT Method setting)")
    ap.add_argument("--baud", type=int, default=9600, help="Nano baud rate (must match the sketch)")
    ap.add_argument("--poll-ms", type=int, default=10, help="Poll interval in milliseconds")
    args = ap.parse_args()

    nano = open_serial(args.nano_port, baud=args.baud)
    bridge = open_serial(args.bridge_port)

    print(f"[bridge] watching {args.line.upper()} on {args.bridge_port}, keying Nano on {args.nano_port}")

    last_state = None
    poll_s = args.poll_ms / 1000.0

    try:
        while True:
            try:
                keyed = bridge.cts if args.line == "rts" else bridge.dsr
            except serial.SerialException as e:
                print(f"[bridge] lost {args.bridge_port}: {e}; reopening", file=sys.stderr)
                bridge.close()
                bridge = open_serial(args.bridge_port)
                continue

            if keyed != last_state:
                try:
                    nano.write(b'K' if keyed else b'U')
                except serial.SerialException as e:
                    print(f"[bridge] lost {args.nano_port}: {e}; reopening", file=sys.stderr)
                    nano.close()
                    nano = open_serial(args.nano_port, baud=args.baud)
                    nano.write(b'K' if keyed else b'U')
                last_state = keyed
                print(f"[bridge] PTT {'ON' if keyed else 'OFF'}")

            time.sleep(poll_s)
    except KeyboardInterrupt:
        pass
    finally:
        nano.write(b'U')
        nano.close()
        bridge.close()
        print("[bridge] stopped, PTT forced off")


if __name__ == "__main__":
    main()
