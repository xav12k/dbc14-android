import sys, os, struct
iso = sys.argv[1]
S = 2048
f = open(iso, "rb")
base = None
for off in (0, 0x18300000, 0x0FD90000, 0x02080000):
    f.seek(off + 32 * S)
    if f.read(20) == b"MICROSOFT*XBOX*MEDIA":
        base = off
        break
if base is None:
    sys.exit("Not an Xbox 360 ISO")
f.seek(base + 32 * S + 20)
root, rsize = struct.unpack("<II", f.read(8))
found = []
def walk(sector, size, path):
    f.seek(base + sector * S)
    d = f.read(size)
    stack, seen = [0], set()
    while stack:
        o = stack.pop()
        if o in seen or o + 14 > len(d):
            continue
        seen.add(o)
        l, r, sec, sz, at, nl = struct.unpack_from("<HHIIBB", d, o)
        if l == 0xFFFF and r == 0xFFFF and sec == 0xFFFFFFFF:
            continue
        name = d[o + 14:o + 14 + nl].decode("latin1")
        if l: stack.append(l * 4)
        if r: stack.append(r * 4)
        p = path + "/" + name if path else name
        if at & 0x10:
            if sz: walk(sec, sz, p)
        else:
            found.append((p, sec, sz))
walk(root, rsize, "")
for p, sec, sz in found:
    print(sz, p)
print("files in iso:", len(found))
