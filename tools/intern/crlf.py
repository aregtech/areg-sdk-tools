"""Converts the named files to CRLF line endings.

Usage: python tools/intern/crlf.py <file> [<file> ...]
"""
import sys
for f in sys.argv[1:]:
    d = open(f,'rb').read()
    n = d.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
    if n != d:
        open(f,'wb').write(n)
        print("crlf:", f)
