#!/usr/bin/env python3
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
M1LD = os.path.join(HERE, "..", "build", "bin", "m1ld")


def words(path):
    with open(path) as f:
        return [line.split() for line in f.read().splitlines()[1:] if line.strip()]


def main():
    if not shutil.which("rm1asm"):
        print("asm        skipped (rm1asm not found)")
        return
    source = os.path.join(HERE, "asm.s")
    with tempfile.TemporaryDirectory() as tmp:
        reference = os.path.join(tmp, "r.s")
        with open(source) as f, open(reference, "w") as g:
            g.write("TITLE T\n        ORG 200\n" + f.read() + "END\n")
        subprocess.run(["rm1asm", reference, "-o", os.path.join(tmp, "r.o")], check=True,
                       capture_output=True)
        subprocess.run([M1LD, "-o", os.path.join(tmp, "m.o"), source], check=True)
        ok = words(os.path.join(tmp, "r.o")) == words(os.path.join(tmp, "m.o"))
    print("asm        %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
