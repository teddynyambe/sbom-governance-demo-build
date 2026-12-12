"""telematics-agent: reports engine speed and torque from J1939 EEC1 messages on a CAN bus.

Frames are read with python-can, from a SocketCAN interface (--channel vcan0) or from a
candump log (--log FILE). Decoding is done in C by libj1939dec.
"""
import argparse
import ctypes
import os
import sys
import time
import warnings
from pathlib import Path

# python-can 4.2.2 loads its plug-ins through pkg_resources, which warns that it is deprecated.
warnings.filterwarnings("ignore", message="pkg_resources is deprecated")
import can  # noqa: E402

VERSION = "@VERSION@"
EEC1 = 61444


class Eec1(ctypes.Structure):
    _fields_ = [("source_address", ctypes.c_int),
                ("speed_valid", ctypes.c_int),
                ("engine_speed_rpm", ctypes.c_double),
                ("demand_valid", ctypes.c_int),
                ("driver_demand_pct", ctypes.c_int),
                ("torque_valid", ctypes.c_int),
                ("actual_torque_pct", ctypes.c_int)]


def load_library():
    here = Path(sys.argv[0]).resolve().parent
    places = [os.environ.get("J1939DEC_LIB", ""), here / "libj1939dec.so",
              here.parent / "lib" / "libj1939dec.so"]
    for place in places:
        if place and Path(place).exists():
            lib = ctypes.CDLL(str(place))
            lib.j1939_pgn.argtypes = [ctypes.c_uint32]
            lib.j1939_pgn.restype = ctypes.c_uint32
            lib.j1939_decode_eec1.argtypes = [ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint8),
                                              ctypes.c_size_t, ctypes.POINTER(Eec1)]
            lib.j1939_decode_eec1.restype = ctypes.c_int
            lib.j1939dec_version.restype = ctypes.c_char_p
            return lib
    sys.exit("telematics-agent: libj1939dec.so not found (run make, or set J1939DEC_LIB)")


def frames(args):
    """Yield CAN messages from the log file or the live interface."""
    if args.log:
        yield from can.CanutilsLogReader(args.log)
        return
    deadline = time.monotonic() + args.seconds
    with can.Bus(interface="socketcan", channel=args.channel) as bus:
        while time.monotonic() < deadline:
            message = bus.recv(timeout=0.5)
            if message is not None:
                yield message


def main():
    parser = argparse.ArgumentParser(prog="telematics-agent", description=__doc__.split("\n")[0])
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--log", help="read frames from a candump log file")
    source.add_argument("--channel", help="read frames from a SocketCAN interface, e.g. vcan0")
    parser.add_argument("--seconds", type=float, default=10.0,
                        help="how long to listen on --channel (default 10)")
    parser.add_argument("--count", type=int, default=0,
                        help="stop after this many EEC1 messages (default: no limit)")
    parser.add_argument("--follow", action="store_true", help="print every EEC1 message")
    parser.add_argument("--version", action="version", version=f"telematics-agent {VERSION}")
    args = parser.parse_args()

    lib = load_library()
    seen = decoded = 0
    speeds = []
    last = None
    for message in frames(args):
        seen += 1
        if not message.is_extended_id or lib.j1939_pgn(message.arbitration_id) != EEC1:
            continue
        data = (ctypes.c_uint8 * len(message.data))(*message.data)
        sample = Eec1()
        if lib.j1939_decode_eec1(message.arbitration_id, data, len(message.data), ctypes.byref(sample)):
            continue
        decoded += 1
        if sample.torque_valid:
            last = sample
        if sample.speed_valid:
            speeds.append(sample.engine_speed_rpm)
        if args.follow:
            speed = f"{sample.engine_speed_rpm:7.1f} rpm" if sample.speed_valid else "    n/a    "
            torque = f"{sample.actual_torque_pct:4d} %" if sample.torque_valid else " n/a"
            print(f"EEC1 from {sample.source_address:#04x}  engine speed {speed}  torque {torque}")
        if args.count and decoded >= args.count:
            break

    print(f"telematics-agent {VERSION}, libj1939dec {lib.j1939dec_version().decode()}, "
          f"python-can {can.__version__}")
    print(f"source          {args.log or args.channel}")
    print(f"frames read     {seen}")
    print(f"EEC1 messages   {decoded}")
    if speeds:
        print(f"engine speed    min {min(speeds):.1f}  mean {sum(speeds) / len(speeds):.1f}  "
              f"max {max(speeds):.1f} rpm")
    if last is not None:
        print(f"last torque     {last.actual_torque_pct} % (driver demand "
              f"{last.driver_demand_pct if last.demand_valid else 'n/a'} %)")
    if not decoded:
        sys.exit("telematics-agent: no EEC1 messages seen")


if __name__ == "__main__":
    main()
