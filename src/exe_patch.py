#!/usr/bin/env python3
"""Trainer patch for TheIOfTheDragon.exe: import "DSOUND.dll" (file offset 0x2336C6) -> "roar.dll".
Usage: exe_patch.py <exe> [--undo]. Checks the expected bytes first, changes only the trainer bytes."""
import sys, hashlib
OFF = 0x2336C6
OLD = b"DSOUND.dll\0"
NEW = b"roar.dll\0\0\0"
p = sys.argv[1]; undo = "--undo" in sys.argv
d = bytearray(open(p, "rb").read())
src, dst = (NEW, OLD) if undo else (OLD, NEW)
cur = bytes(d[OFF:OFF + len(src)])
if cur == dst: print("already", "undone" if undo else "patched"); sys.exit(0)
if cur != src: print("ERROR: unexpected bytes", cur); sys.exit(1)
d[OFF:OFF + len(dst)] = dst
open(p, "wb").write(d)
print("OK", hashlib.sha256(d).hexdigest())
