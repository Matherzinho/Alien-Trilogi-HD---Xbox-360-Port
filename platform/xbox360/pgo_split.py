import struct, sys, os
data = open(sys.argv[1], "rb").read(); at = 0; n = 0
while at + 4 <= len(data):
    size = struct.unpack_from(">I", data, at)[0]; at += 4
    name = data[at:at + size].decode(); at += size
    size = struct.unpack_from(">I", data, at)[0]; at += 4
    assert at + size <= len(data), "truncated"
    open(name, "wb").write(data[at:at + size]); at += size; n += 1
print(n, "gcda files")
