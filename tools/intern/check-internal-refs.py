"""Fails when shipped files name an internal task, bug, spec section or tracker id.

Usage: python tools/intern/check-internal-refs.py [root]
Scans the tracked and the new, not ignored files of the repository (sources, tests, CMake, schemas, docs, CI).
Exit 0 clean, 1 findings. One line per finding: path:line: match.
"""
import os
import re
import subprocess
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
SELF = os.path.relpath(os.path.abspath(__file__), os.path.abspath(ROOT)).replace(os.sep, '/')
sys.stdout.reconfigure(encoding='utf-8', errors='replace')

PATTERNS = [
    r'\b(?:SM|OW|SMB|CR|WP)-\d+(?:-\d+)?\b',          # tracker ids
    r'\b(?:issue|bug|PR|pull request) ?#\d+',           # issue references
    r'\b[ULRQG]\d{1,2}\b(?![.\d])',                     # task or decision labels such as U4, L8, R18
    r'\bD-[A-Z]{3,}(?:-[A-Z]+)*\b',                     # design decision ids
    r'\b[WSB]\d{1,2}\b(?=[:/ )])',                      # spec table labels such as W1:, S15:, B12
    r'\b[Ss]pec(?:ification)? \d+(?:\.\d+)*',           # spec sections
    r'\b(?:acceptance|hazard|[Cc]ritique-?\d*|[Ii]tem) \d+[a-z]?\b',
    r'\b[Tt]ask [A-Z]?\d+\b',
    r'\bOption [A-D]\b',
    r'(?<!["\w/])(?:AC|D|P|E)\d{1,2}\b(?=[:),/ ])',         # acceptance, decision and case labels such as AC1, D7
    r'\b2[0-9][a-e]\b(?=[:),/ ])',                       # numbered items such as 23a
    r'\.claude/',
]
RX = re.compile('|'.join(PATTERNS))
# Generated from the notices of Qt, not written here.
SKIP_FILE = 'licenses/Qt-THIRD-PARTY-NOTICES.txt'
SKIP_EXT = ('.png', '.ico', '.icns', '.svg', '.jpg', '.gif', '.zip', '.ttf', '.qm')
# Lines that use the same shapes for something real.
ALLOW = re.compile(r'Qt::Key_|0x[0-9A-Fa-f]+|/W[0-4]\b|Local8Bit|RFC \d+|"S\d+"|\bS\d+\b"|-->|\{"|\["')

files = subprocess.check_output(['git', '-C', ROOT, 'ls-files', '--cached', '--others', '--exclude-standard'], text=True).split('\n')
found = 0
for rel in files:
    if not rel or rel == SELF or rel == SKIP_FILE or rel.lower().endswith(SKIP_EXT):
        continue
    if rel.startswith('thirdparty/') or '/thirdparty/' in rel:
        continue
    try:
        with open(f'{ROOT}/{rel}', encoding='utf-8', errors='replace') as f:
            for no, line in enumerate(f, 1):
                for m in RX.finditer(line):
                    if ALLOW.search(line):
                        continue
                    if m.group(0) == '.claude/' and rel.endswith('.gitignore'):
                        continue
                    print(f'{rel}:{no}: {m.group(0)}')
                    found += 1
    except (IsADirectoryError, FileNotFoundError):
        pass

print(f'INTERNAL-REFS: {"FAIL" if found else "PASS"} ({found} finding(s))')
sys.exit(1 if found else 0)
