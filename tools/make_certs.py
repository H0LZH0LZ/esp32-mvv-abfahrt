#!/usr/bin/env python3
"""Erzeugt firmware/certs.h: Stammzertifikate, mit denen das Board die Datenquellen prüft.

    pip install certifi cryptography
    python3 tools/make_certs.py

Enthält die Aussteller, die MVV und MVG heute benutzen (Dezember 2026: Sectigo, Telekom Security), dazu
verbreitete andere, damit ein Wechsel des Ausstellers nicht gleich ein Update nötig macht.
"""
from pathlib import Path

import certifi
from cryptography import x509
from cryptography.hazmat.primitives.serialization import Encoding
from cryptography.x509.oid import NameOID

WANTED = ["Sectigo Public Server Authentication Root R46", "Sectigo Public Server Authentication Root E46",
          "USERTrust RSA Certification Authority", "Telekom Security TLS ECC Root 2020", "Telekom Security TLS RSA Root 2023",
          "T-TeleSec GlobalRoot Class 2", "Amazon Root CA 1", "ISRG Root X1", "ISRG Root X2", "DigiCert Global Root G2",
          "DigiCert Global Root G3", "GlobalSign Root R46"]
ROOT = Path(__file__).resolve().parent.parent
have = {}
for c in x509.load_pem_x509_certificates(Path(certifi.where()).read_bytes()):
    n = c.subject.get_attributes_for_oid(NameOID.COMMON_NAME)
    if n:
        have.setdefault(n[0].value, c)
out = ["// ERZEUGT von tools/make_certs.py, nicht von Hand ändern.", "// Stammzertifikate aus der Mozilla-Liste (Paket certifi).",
       "#pragma once", "static const char ROOT_CERTS[] ="]
for w in WANTED:
    if w not in have:
        print("nicht (mehr) in der Mozilla-Liste:", w)
        continue
    out.append(f"  // {w}, gültig bis {have[w].not_valid_after_utc:%d.%m.%Y}")
    out += [f'  "{line}\\n"' for line in have[w].public_bytes(Encoding.PEM).decode().split("\n") if line]
(ROOT / "firmware/certs.h").write_text("\n".join(out) + ";\n", encoding="utf-8")
print(sum(w in have for w in WANTED), "Zertifikate")
