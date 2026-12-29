#!/usr/bin/env python3
"""Erzeugt assets/certs/roots.bin: die Mozilla-Wurzelzertifikate (Paket certifi)
im Format des ESP32-Zertifikatsbündels (Name + öffentlicher Schlüssel, sortiert).

    pip install certifi cryptography
    python tools/make_certs.py
"""
import struct
from pathlib import Path

import certifi
from cryptography import x509
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

OUT = Path(__file__).resolve().parent.parent / "assets" / "certs" / "roots.bin"


def main():
    pem = Path(certifi.where()).read_bytes()
    roots = {}
    for cert in x509.load_pem_x509_certificates(pem):
        key = cert.public_key().public_bytes(Encoding.DER, PublicFormat.SubjectPublicKeyInfo)
        roots[cert.subject.public_bytes()] = key
    data = struct.pack(">H", len(roots))
    for name in sorted(roots):
        data += struct.pack(">HH", len(name), len(roots[name])) + name + roots[name]
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(data)
    print(f"{len(roots)} Zertifikate, {len(data)} Bytes")


if __name__ == "__main__":
    main()
