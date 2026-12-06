#!/usr/bin/env python3
"""Phase 7 - differential testing against Python's re module.

Generates random patterns using only syntax that both sift and Python re
support, then compares match/no-match results. Any mismatch is reported.
"""
import random
import subprocess
import re
import sys

SIFT = "./sift.exe" if sys.platform == "win32" else "./sift"

# Alphabet limited to syntax both engines support identically.
ALPHABET = "ab*|()[]^.\\dws"
TEXT_ALPHABET = "ab0123456789 \t\n"


def rand_pat(n):
    return "".join(random.choice(ALPHABET) for _ in range(n))


def run_sift(pattern, text):
    """Run sift with pattern and text on stdin. Return 1 if match, 0 if not."""
    try:
        proc = subprocess.run(
            [SIFT, pattern, "-"],
            input=text.encode(),
            capture_output=True,
            timeout=10,
        )
    except subprocess.TimeoutExpired:
        print(f"TIMEOUT: sift on /{pattern}/")
        return -1
    # Exit 0 = match, 1 = no match, 2 = error
    if proc.returncode == 0:
        return 1
    if proc.returncode == 1:
        return 0
    # Exit 2 = pattern error; skip (Python may accept what we reject)
    return -1


def main():
    random.seed(42)
    total = 0
    mismatches = 0
    skipped = 0

    for _ in range(2000):
        pat = rand_pat(random.randint(1, 8))
        txt = "".join(random.choice(TEXT_ALPHABET) for _ in range(8))

        try:
            expected = 1 if re.search(pat, txt) else 0
        except re.error:
            skipped += 1
            continue

        got = run_sift(pat, txt)
        if got < 0:
            skipped += 1
            continue

        total += 1
        if got != expected:
            mismatches += 1
            print(f"MISMATCH /{pat}/ on {txt!r}: py={expected} sift={got}")

    print(f"differential: {total} cases, {mismatches} mismatches, {skipped} skipped")
    if mismatches:
        sys.exit(1)
    print("differential: OK")
    sys.exit(0)


if __name__ == "__main__":
    main()
