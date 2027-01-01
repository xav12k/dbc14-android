#!/usr/bin/env python3
"""Replace an APK's v2/v3 signing block with an APK Signature Scheme v2 block made with our own key.
usage: resign.py in.apk out.apk key.p12 pass-file
The old v1 (JAR) signature files are taken out too (the app needs Android 10, which reads only v2 and newer), so no part of the APK
names another key: they come last in the zip, so no other entry moves and the alignment stays. Then the v2 block is made, and the
result is checked: its certificate must be the one in the key file."""
import struct, sys, hashlib
from cryptography.hazmat.primitives.serialization import pkcs12, Encoding, PublicFormat
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import padding

MAGIC = b"APK Sig Block 42"
V2_ID = 0x7109871A
# The one certificate every DBC14 Android APK is signed with (SHA-256 of its DER form). A different key file stops the signing,
# because an APK with another certificate can not be installed over the last one.
CERT_SHA256 = "6eb88b5cc52d65a76caaa928d8fcc8158629c2f91295a475d5b3fdb0951abe12"
ALGO = 0x0103  # RSASSA-PKCS1-v1_5 with SHA2-256


def lp(b):
    return struct.pack("<I", len(b)) + b


def split(apk):
    eocd = apk.rfind(b"PK\x05\x06", len(apk) - 65557)
    assert eocd > 0, "no end of central directory"
    cd_size, cd_off = struct.unpack_from("<II", apk, eocd + 12)
    assert cd_off + cd_size == eocd, "zip has data between central directory and its end"
    start = cd_off
    if apk[cd_off - 16:cd_off] == MAGIC:
        size = struct.unpack_from("<Q", apk, cd_off - 24)[0]
        start = cd_off - size - 8
        assert struct.unpack_from("<Q", apk, start)[0] == size, "broken signing block"
    return apk[:start], apk[cd_off:eocd], apk[eocd:]


def strip_v1(entries, cd, eocd):
    """Remove META-INF/MANIFEST.MF and the .SF/.RSA/.DSA/.EC files; they must be the last entries in the zip."""
    keep, gone, o = [], [], 0
    while o < len(cd):
        assert cd[o:o + 4] == b"PK\x01\x02", "broken central directory"
        nl, el, cl = struct.unpack_from("<HHH", cd, o + 28)
        off = struct.unpack_from("<I", cd, o + 42)[0]
        name = cd[o + 46:o + 46 + nl].decode("utf-8", "replace")
        rec = cd[o:o + 46 + nl + el + cl]
        up = name.upper()
        sig = up.startswith("META-INF/") and "/" not in up[9:] and (up == "META-INF/MANIFEST.MF" or up.endswith((".SF", ".RSA", ".DSA", ".EC")))
        (gone if sig else keep).append((off, rec))
        o += len(rec)
    if not gone:
        return entries, cd, eocd
    cut = min(off for off, _ in gone)
    assert all(off < cut for off, _ in keep), "a kept entry comes after the old signature files"
    entries = entries[:cut]
    cd = b"".join(rec for _, rec in keep)
    eocd = eocd[:8] + struct.pack("<HHII", len(keep), len(keep), len(cd), len(entries)) + eocd[20:]
    return entries, cd, eocd


def digest(entries, cd, eocd):
    chunks = []
    for sec in (entries, cd, eocd):
        for i in range(0, len(sec), 1 << 20):
            c = sec[i:i + (1 << 20)]
            chunks.append(hashlib.sha256(b"\xa5" + struct.pack("<I", len(c)) + c).digest())
    return hashlib.sha256(b"\x5a" + struct.pack("<I", len(chunks)) + b"".join(chunks)).digest()


def eocd_with(eocd, off):
    return eocd[:16] + struct.pack("<I", off) + eocd[20:]


def main(src, dst, p12, passfile):
    key, cert, _ = pkcs12.load_key_and_certificates(open(p12, "rb").read(), open(passfile, "rb").read().strip())
    assert hashlib.sha256(cert.public_bytes(Encoding.DER)).hexdigest() == CERT_SHA256, "this is not the DBC14 key"
    entries, cd, eocd = strip_v1(*split(open(src, "rb").read()))
    d = digest(entries, cd, eocd_with(eocd, len(entries)))
    signed = lp(lp(struct.pack("<I", ALGO) + lp(d))) + lp(lp(cert.public_bytes(Encoding.DER))) + lp(b"")
    sig = key.sign(signed, padding.PKCS1v15(), hashes.SHA256())
    pub = key.public_key().public_bytes(Encoding.DER, PublicFormat.SubjectPublicKeyInfo)
    signer = lp(signed) + lp(lp(struct.pack("<I", ALGO) + lp(sig))) + lp(pub)
    value = lp(lp(signer))
    pair = struct.pack("<QI", len(value) + 4, V2_ID) + value
    size = len(pair) + 8 + 16
    block = struct.pack("<Q", size) + pair + struct.pack("<Q", size) + MAGIC
    out = entries + block + cd + eocd_with(eocd, len(entries) + len(block))
    open(dst, "wb").write(out)
    check(dst, cert)


def check(path, cert):
    """The written APK: one v2 signer, whose certificate is ours, and no v1 signature files left."""
    import zipfile
    a = open(path, "rb").read()
    entries, cd, eocd = split(a)
    co = len(entries)
    blk = a[co:struct.unpack_from("<I", eocd, 16)[0]]
    assert blk.endswith(MAGIC) and struct.pack("<I", V2_ID) in blk, "no v2 block"
    der = cert.public_bytes(Encoding.DER)
    assert der in blk, "the v2 block does not hold our certificate"
    assert hashlib.sha256(der).hexdigest() == CERT_SHA256, "not the DBC14 certificate"
    names = [n.upper() for n in zipfile.ZipFile(path).namelist()]
    assert not any(n.startswith("META-INF/") and n.endswith((".SF", ".RSA", ".DSA", ".EC", "MANIFEST.MF")) for n in names), "v1 files left"
    print("signed with", hashlib.sha256(der).hexdigest()[:23], cert.subject.rfc4514_string())


if __name__ == "__main__":
    main(*sys.argv[1:5])
