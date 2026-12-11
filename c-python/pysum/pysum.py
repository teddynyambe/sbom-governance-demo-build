"""pysum: adds numbers in C. The Python half of the demo; the arithmetic is libfastsum's."""
import ctypes
import os
import sys
from pathlib import Path

from tabulate import tabulate

VERSION = "@VERSION@"


def load_library():
    here = Path(sys.argv[0]).resolve().parent
    places = [os.environ.get("FASTSUM_LIB", ""), here / "libfastsum.so", here.parent / "lib" / "libfastsum.so"]
    for place in places:
        if place and Path(place).exists():
            lib = ctypes.CDLL(str(place))
            lib.fastsum.argtypes = [ctypes.POINTER(ctypes.c_double), ctypes.c_size_t]
            lib.fastsum.restype = ctypes.c_double
            lib.fastsum_version.restype = ctypes.c_char_p
            return lib
    sys.exit("pysum: libfastsum.so not found (run make, or set FASTSUM_LIB)")


def main():
    lib = load_library()
    numbers = [float(a) for a in sys.argv[1:]] or [1.0, 2.0, 3.5]
    total = lib.fastsum((ctypes.c_double * len(numbers))(*numbers), len(numbers))
    print(tabulate([["pysum", VERSION], ["libfastsum (C)", lib.fastsum_version().decode()],
                    ["numbers", " ".join(f"{n:g}" for n in numbers)], ["sum", f"{total:g}"]]))


if __name__ == "__main__":
    main()
