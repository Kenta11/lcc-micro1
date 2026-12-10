#!/usr/bin/env python3
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
M1CC = os.path.join(HERE, "..", "build", "bin", "m1cc")
LIBC = os.path.abspath(os.environ.get("LIBC", os.path.join(HERE, "..", "..", "..", "micro1-libc")))
LIBCFLAGS = ["--sysroot=" + os.path.join(LIBC, "build"), "-I" + os.path.join(LIBC, "include")]
TESTS = os.environ.get("TESTDIR", HERE)
M1SIM = os.path.abspath(os.environ.get("M1SIM", "m1sim")) if "/" in os.environ.get("M1SIM", "") else os.environ.get("M1SIM", "m1sim")
MICROONE = os.path.abspath(os.environ.get("MICROONE", "MICROONE.O"))


def run(sources, workdir, stdin=None, flags=()):
    binary = os.path.join(workdir, "a.b")
    r = subprocess.run([M1CC, *LIBCFLAGS, *flags, "-o", binary, *sources], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("compile failed:\n" + r.stdout + r.stderr)
    lpt = os.path.join(workdir, "MSIM.LPT")
    if os.path.exists(lpt):
        os.remove(lpt)
    if stdin is not None:
        with open(os.path.join(workdir, "MSIM.CRD"), "w") as f:
            f.write(stdin)
    command = "load\na.b\ny\nload\n%s\ny\nchange\npc\n200\n.\nrun\n101\n500000000\nend\n" % MICROONE
    log = subprocess.run([M1SIM], input=command, capture_output=True, text=True,
                         errors="replace", cwd=workdir, timeout=600).stdout
    out = ""
    if os.path.exists(lpt):
        with open(lpt, errors="replace") as f:
            out = f.read().replace("\r", "")
    return out, log


def main():
    names = sys.argv[1:] or sorted(n[:-2] for n in os.listdir(TESTS) if n.endswith(".c"))
    failed = 0
    for name in names:
        with tempfile.TemporaryDirectory() as tmp:
            try:
                expected = open(os.path.join(TESTS, name + ".out")).read()
                stdin = os.path.join(TESTS, name + ".in")
                stdin = open(stdin).read() if os.path.exists(stdin) else None
                out, log = run([os.path.join(TESTS, name + ".c")], tmp, stdin)
                ok = out == expected and "CPU HALTED" in log and "OV LAMP" not in log
                detail = out[-400:] + "\n" + "\n".join(l for l in log.splitlines() if "STEPS" in l or "OV" in l)
            except Exception as e:
                ok, detail = False, str(e)
        failed += not ok
        print("%-10s %s" % (name, "ok" if ok else "FAILED\n" + detail))
    print("%d tests, %d failed" % (len(names), failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
