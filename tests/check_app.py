#!/usr/bin/env python3
"""Check the FAP1 package against the linked Thumb payload."""
import struct
import sys
import zlib
from pathlib import Path

app, code = (Path(p).read_bytes() for p in sys.argv[1:])
(magic, hdr, abi, api, size, crc, entry, flags, name, version,
 vma, caps, asset_size, asset_crc) = struct.unpack('<4sHBBIIHH16s16sIIHH', app[:64])
assert (magic, hdr, abi, api, entry, flags, vma, caps) == (b'FAP1', 1, 1, 3, 0, 1, 0x20000280, 0)
assert name.rstrip(b'\0') == b'Morse Quiz' and version.rstrip(b'\0') == b'1.0.0'
assert 2 <= size == len(code) <= 4096
assert not asset_size and not asset_crc
assert app[64:] == code and zlib.crc32(code) == crc
print(f'Package: FAP1 ABI {abi} / API >= {api}, {size}/4096 overlay bytes, CRC verified')
