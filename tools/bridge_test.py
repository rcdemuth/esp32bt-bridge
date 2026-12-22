#!/usr/bin/env python3
"""Byte-perfect and throughput test for an esp32bt-bridge (or any serial <-> Bluetooth bridge).

Wiring: a USB-serial adapter (or the dev kit's USB port) on the bridge UART = the "wired" port.
The Bluetooth side is either a Classic SPP serial port on the PC (Windows "Standard Serial over Bluetooth link"
COM port, Linux /dev/rfcommN, macOS /dev/cu.<name>) or BLE (Nordic UART Service, needs `pip install bleak`).

Random data is sent in both directions at once and checked byte for byte. Throughput is reported per direction.

Examples:
  # SPP, 1 MB each way at 115200 baud
  python3 tools/bridge_test.py --wired COM5 --spp COM9 --baud 115200 --bytes 1000000
  # BLE (scan by name), 200 kB each way
  python3 tools/bridge_test.py --wired /dev/ttyUSB0 --ble-name BlueSMiRF-BC61 --baud 115200 --bytes 200000
  # One direction only
  python3 tools/bridge_test.py --wired COM5 --spp COM9 --direction to-bt
  # Compare stacks: 3 runs each, results appended to a JSON lines file
  python3 tools/bridge_test.py --wired COM5 --ble-name BlueSMiRF-BC61-BLE --label bluedroid --runs 3 --json-out ble.jsonl
  (AT-BleStack=1, ATW, ATZ)
  python3 tools/bridge_test.py --wired COM5 --ble-name BlueSMiRF-BC61-BLE --label nimble --runs 3 --json-out ble.jsonl

Exit status 0 = every byte arrived intact.
Requires: pyserial (pip install pyserial); bleak for --ble-*.
"""

import argparse
import asyncio
import os
import sys
import threading
import time

try:
    import serial
except ImportError:  # pragma: no cover
    sys.exit("pyserial is required: pip install pyserial")

NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"  # Write: PC -> bridge
NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"  # Notify: bridge -> PC


class Result:
    def __init__(self, name, expected):
        self.name = name
        self.expected = expected
        self.received = bytearray()
        self.start = None
        self.end = None

    def add(self, data):
        if self.start is None:
            self.start = time.monotonic()
        self.received += data
        self.end = time.monotonic()

    def summary(self):
        n = len(self.received)
        rate = n / (self.end - self.start) if self.start and self.end and self.end > self.start else 0
        return {"direction": self.name, "expected": len(self.expected), "received": n,
                "ok": bytes(self.received) == self.expected, "bytes_per_s": round(rate)}

    def report(self):
        n = len(self.received)
        ok = bytes(self.received) == self.expected
        first_bad = next((i for i, (a, b) in enumerate(zip(self.received, self.expected)) if a != b), None)
        rate = n / (self.end - self.start) if self.start and self.end and self.end > self.start else 0
        status = "OK" if ok else "FAIL"
        detail = ""
        if not ok:
            if first_bad is not None:
                detail = f", first difference at byte {first_bad}"
            elif n < len(self.expected):
                detail = f", {len(self.expected) - n} bytes missing"
            else:
                detail = f", {n - len(self.expected)} extra bytes"
        print(f"{self.name}: {status} {n:,}/{len(self.expected):,} bytes, {rate:,.0f} B/s ({rate * 10:,.0f} baud){detail}")
        return ok


def pace_write(port, data, chunk, baud):
    """Write in chunks, no faster than the UART can drain (avoids host-side buffer overflows)."""
    bytes_per_s = baud / 10
    start = time.monotonic()
    for offset in range(0, len(data), chunk):
        port.write(data[offset:offset + chunk])
        target = start + (offset + chunk) / bytes_per_s
        delay = target - time.monotonic()
        if delay > 0:
            time.sleep(delay)
    port.flush()


def read_until(port, result, timeout):
    last = time.monotonic()
    while len(result.received) < len(result.expected) and time.monotonic() - last < timeout:
        data = port.read(4096)
        if data:
            result.add(data)
            last = time.monotonic()


def run_spp(args, to_bt, to_wired):
    wired = serial.Serial(args.wired, args.baud, timeout=0.1, rtscts=args.rtscts)
    bt = serial.Serial(args.spp, args.baud, timeout=0.1)
    time.sleep(1.0)
    wired.reset_input_buffer()
    bt.reset_input_buffer()

    r_bt = Result("wired -> Bluetooth", to_bt)
    r_wired = Result("Bluetooth -> wired", to_wired)
    threads = []
    if to_bt:
        threads.append(threading.Thread(target=pace_write, args=(wired, to_bt, 256, args.baud)))
        threads.append(threading.Thread(target=read_until, args=(bt, r_bt, args.timeout)))
    if to_wired:
        threads.append(threading.Thread(target=pace_write, args=(bt, to_wired, 256, args.baud)))
        threads.append(threading.Thread(target=read_until, args=(wired, r_wired, args.timeout)))
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    results = [r for r, data in ((r_bt, to_bt), (r_wired, to_wired)) if data]
    return all([r.report() for r in results]), [r.summary() for r in results]


async def run_ble_async(args, to_bt, to_wired):
    try:
        from bleak import BleakClient, BleakScanner
    except ImportError:
        sys.exit("bleak is required for BLE tests: pip install bleak")

    address = args.ble_address
    if not address:
        print(f"Scanning for '{args.ble_name}'...")
        device = await BleakScanner.find_device_by_name(args.ble_name, timeout=15)
        if device is None:
            sys.exit(f"'{args.ble_name}' not found")
        address = device.address

    wired = serial.Serial(args.wired, args.baud, timeout=0.1, rtscts=args.rtscts)
    wired.reset_input_buffer()
    r_bt = Result("wired -> BLE", to_bt)
    r_wired = Result("BLE -> wired", to_wired)

    async with BleakClient(address) as client:
        mtu = getattr(client, "mtu_size", 23)
        print(f"Connected to {address}, MTU {mtu}")
        await client.start_notify(NUS_TX, lambda _h, data: r_bt.add(bytes(data)))
        await asyncio.sleep(0.5)

        loop = asyncio.get_running_loop()
        tasks = []
        if to_bt:
            tasks.append(loop.run_in_executor(None, pace_write, wired, to_bt, 256, args.baud))
        if to_wired:
            tasks.append(loop.run_in_executor(None, read_until, wired, r_wired, args.timeout))

            async def ble_send():
                chunk = max(20, mtu - 3)
                for offset in range(0, len(to_wired), chunk):
                    # Write with response = flow controlled by the link
                    await client.write_gatt_char(NUS_RX, to_wired[offset:offset + chunk], response=True)

            tasks.append(ble_send())

        await asyncio.gather(*tasks)
        # Wait for the rest of the notifications
        last = len(r_bt.received)
        idle = 0.0
        while to_bt and len(r_bt.received) < len(to_bt) and idle < args.timeout:
            await asyncio.sleep(0.2)
            idle = 0.0 if len(r_bt.received) != last else idle + 0.2
            last = len(r_bt.received)
        await client.stop_notify(NUS_TX)

    results = [r for r, data in ((r_bt, to_bt), (r_wired, to_wired)) if data]
    summaries = [r.summary() for r in results]
    for summary in summaries:
        summary["mtu"] = mtu
    return all([r.report() for r in results]), summaries


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--wired", required=True, help="Serial port wired to the bridge UART")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--spp", help="Bluetooth SPP serial port on this PC")
    group.add_argument("--ble-name", help="BLE device name to scan for")
    group.add_argument("--ble-address", help="BLE device address")
    parser.add_argument("--baud", type=int, default=115200, help="Bridge UART baud rate (AT-SerialSpeed)")
    parser.add_argument("--bytes", type=int, default=100000, help="Bytes per direction")
    parser.add_argument("--direction", choices=["both", "to-bt", "to-wired"], default="both")
    parser.add_argument("--rtscts", action="store_true", help="Use RTS/CTS on the wired port (AT-FlowControl=1)")
    parser.add_argument("--timeout", type=float, default=10.0, help="Seconds without data before giving up")
    parser.add_argument("--seed", type=int, default=None, help="Random seed (default: random)")
    parser.add_argument("--runs", type=int, default=1, help="Repeat the test this many times")
    parser.add_argument("--label", default="", help="Label stored with each result (e.g. bluedroid, nimble)")
    parser.add_argument("--json-out", help="Append one JSON line per direction and run to this file")
    args = parser.parse_args()

    if args.seed is not None:
        import random

        rng = random.Random(args.seed)
        make = lambda n: bytes(rng.getrandbits(8) for _ in range(n))  # noqa: E731
    else:
        make = os.urandom

    # Avoid the escape characters ('$' local, '+' remote) so the data can never look like an escape sequence
    def payload(n):
        data = bytearray(make(n))
        for i, b in enumerate(data):
            if b in (ord("$"), ord("+")):
                data[i] = ord("A")
        return bytes(data)

    all_ok = True
    for run in range(1, args.runs + 1):
        to_bt = payload(args.bytes) if args.direction in ("both", "to-bt") else b""
        to_wired = payload(args.bytes) if args.direction in ("both", "to-wired") else b""
        if args.runs > 1:
            print(f"--- run {run}/{args.runs}")
        if args.spp:
            ok, summaries = run_spp(args, to_bt, to_wired)
        else:
            ok, summaries = asyncio.run(run_ble_async(args, to_bt, to_wired))
        all_ok &= ok
        if args.json_out:
            import json

            with open(args.json_out, "a") as handle:
                for summary in summaries:
                    summary.update({"label": args.label, "run": run, "baud": args.baud,
                                    "link": "spp" if args.spp else "ble"})
                    handle.write(json.dumps(summary) + "\n")
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
