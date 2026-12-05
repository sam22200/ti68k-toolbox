#!/usr/bin/env python3
"""On-screen key labels name the calculator's keys, never the PlayStation's buttons.

The source's help texts say L1/R1, START, SELECT, Triangle...; our screens must say F1/F5,
SHIFT, MODE... (the 3DS binds its own buttons to those TI keys: L/R = F1/F5, B = SHIFT).
A 3DS report found "L/R page" on the bar's rumor reader; this keeps every string literal
of the game's sources (tests and tools aside) free of those names. Under a second.
"""
import glob, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
STRING = re.compile(r'"(?:[^"\\]|\\.)*"')
PS1 = re.compile(r'L/R|\b[LR][12]\b|\bSTART\b|\bSELECT\b|\b(?:Triangle|Circle|Square|Cross)\b')
SKIP = re.compile(r'(^|/)(test_|check_|preview_|pc_|probe)')

bad = []
for pattern in ("*.c", "*.h", "*.inc", "campaign/*.c", "campaign/*.h", "campaign/*.inc"):
    for path in sorted(glob.glob(os.path.join(ROOT, pattern))):
        rel = os.path.relpath(path, ROOT)
        if SKIP.search(rel):
            continue
        with open(path, errors="replace") as f:
            for n, line in enumerate(f, 1):
                for s in STRING.findall(re.sub(r"//.*", "", line)):
                    if PS1.search(s):
                        bad.append(f"{rel}:{n}: {s}")
if bad:
    print("PlayStation button names in on-screen text (say the TI key: F1/F5, SHIFT, MODE...):")
    print("\n".join(bad))
    sys.exit(1)
print("key labels: no PlayStation button names on screen")
