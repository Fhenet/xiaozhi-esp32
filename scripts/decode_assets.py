#!/usr/bin/env python3
"""Decode a gzip-compressed, base64-encoded ZERO assets package."""
import argparse
import base64
import gzip
import hashlib
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--input", required=True)
parser.add_argument("--output", required=True)
args = parser.parse_args()

encoded = Path(args.input).read_text(encoding="ascii").strip()
package = gzip.decompress(base64.b64decode(encoded, validate=True))
if len(package) < 12:
    raise SystemExit("Decoded assets package is shorter than its 12-byte header")

file_count = int.from_bytes(package[0:4], "little")
checksum = int.from_bytes(package[4:8], "little")
payload_size = int.from_bytes(package[8:12], "little")
payload = package[12:]
if len(payload) != payload_size:
    raise SystemExit(f"Assets payload length mismatch: expected {payload_size}, got {len(payload)}")
if (sum(payload) & 0xFFFF) != checksum:
    raise SystemExit("Assets package checksum mismatch")

Path(args.output).write_bytes(package)
print(f"Decoded {file_count} assets ({len(package)} bytes), SHA-256 {hashlib.sha256(package).hexdigest()}")
