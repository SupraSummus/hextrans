#!/usr/bin/env python3
"""Play the game through its own interface, as text (gui/a11y.h).

Usage:
    tools/a11y.py start [ENGINE ARGS...]   # the game on a virtual display, in the background
    tools/a11y.py look                     # every window as a tree of numbered nodes
    tools/a11y.py click 3.7                # click node 7 of window 3
    tools/a11y.py 'click 3.9; key ctrl+a; type 48; key enter'   # one after another
    tools/a11y.py 'click 0 "Options"; click $top "Save"'   # $top: the window on top just before
    tools/a11y.py help                     # the commands the game takes
    tools/a11y.py stop

`start` runs the engine under xvfb-run with -a11y build/a11y/mailbox
and its own user dir under build/a11y, so ~/simutrans is left alone;
its log is build/a11y/engine.log.
The pakset is the hex pak128 built in the sibling checkout
(`make pakset` in ../hextrans-pak128, as its tools/ingame_check.py does),
linked into simutrans/ as pak128.
Further arguments go to the engine, e.g. `-load NAME`.
pak64 stops while loading: it has no hex ground art.
Any other command line is one request: it is written to the mailbox,
and the game's answer is printed once the game has handled it.
A screenshot (`shot`) answers the path of a PNG.
"""
import os
import re
import signal
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HOME = ROOT / "build" / "a11y"
MAILBOX = HOME / "mailbox"
PIDFILE = HOME / "engine.pid"
TOP = re.compile(r"^window (\d+) .*\[top\]", re.M)
SCREEN = "1280x800"
PAK128 = ROOT.parent / "hextrans-pak128" / "simutrans" / "pak128"


def find_exe():
    # the windows need a graphical engine; build/ may be headless, as in CI
    exe = ROOT / "build-sdl" / "simutrans" / "simutrans"
    if exe.is_file():
        return exe
    sys.exit("no engine found; build one:\n"
             "  cmake -B build-sdl -DSIMUTRANS_BACKEND=sdl2 -DCMAKE_BUILD_TYPE=Debug\n"
             "  cmake --build build-sdl --target simutrans -j $(nproc)")


def running():
    try:
        os.kill(int(PIDFILE.read_text()), 0)
        return True
    except (OSError, ValueError):
        return False


def start(extra):
    if running():
        sys.exit("already running; tools/a11y.py stop first")
    if "-objects" not in extra:
        if not PAK128.is_dir():
            sys.exit("no pakset at %s; run make pakset there" % PAK128)
        link = ROOT / "simutrans" / "pak128"
        if not link.exists():
            link.symlink_to(PAK128)
        extra = ["-objects", "pak128/"] + extra
    MAILBOX.mkdir(parents=True, exist_ok=True)
    for name in ("request", "reply"):
        (MAILBOX / name).unlink(missing_ok=True)
    env = dict(os.environ, XDG_DATA_HOME=str(HOME / "data"))
    # A11Y_WRAP runs the game under a debugger, e.g. "gdb -batch -ex run -ex bt --args"
    cmd = ["xvfb-run", "-a", "-s", "-screen 0 %sx24" % SCREEN] + os.environ.get("A11Y_WRAP", "").split() + [
           str(find_exe()), "-use_workdir", "-nosound", "-nomidi", "-screensize", SCREEN,
           "-a11y", str(MAILBOX)]
    log = open(HOME / "engine.log", "w")
    proc = subprocess.Popen(cmd + extra, cwd=ROOT / "simutrans", env=env, stdout=log,
                            stderr=subprocess.STDOUT, start_new_session=True)
    PIDFILE.write_text(str(proc.pid))
    # the game answers while it loads the pakset; a person waits for the first window
    end = time.monotonic() + 300
    while True:
        text = request("windows", timeout=300)
        if "\nwindow " in "\n" + text or time.monotonic() > end:
            break
        time.sleep(1)
    print(text)


def stop():
    if running():
        group = int(PIDFILE.read_text())
        os.killpg(group, signal.SIGTERM)
        end = time.monotonic() + 5
        while running() and time.monotonic() < end:
            time.sleep(0.1)
        try:
            os.killpg(group, signal.SIGKILL)  # the game may be stuck in a dialog
        except OSError:
            pass
    PIDFILE.unlink(missing_ok=True)


def request(line, timeout=60):
    reply = MAILBOX / "reply"
    reply.unlink(missing_ok=True)
    tmp = MAILBOX / "request.tmp"
    tmp.write_text(line)
    tmp.rename(MAILBOX / "request")
    end = time.monotonic() + timeout
    while not reply.exists():
        if not running():
            sys.exit("the game is not running; see %s" % (HOME / "engine.log"))
        if time.monotonic() > end:
            sys.exit("no answer within %ds" % timeout)
        time.sleep(0.02)
    text = reply.read_text(errors="replace")
    reply.unlink()
    return text.rstrip("\n")


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    if args[0] == "start":
        start(args[1:])
    elif args[0] == "stop":
        stop()
    else:
        if not running():
            sys.exit("the game is not running; tools/a11y.py start")
        # several requests separated by ";": the answer of the last, or of the first that failed;
        # $top stands for the window on top in the answer before
        top = None
        for line in " ".join(args).split(";"):
            line = line.strip()
            if "$top" in line:
                if top is None:
                    top = TOP.search(request("windows"))
                line = line.replace("$top", top.group(1))
            # a wait takes as long as it asks for, on top of the usual allowance
            wait = re.match(r"wait\s+(\d+)", line)
            text = request(line, timeout=60 + (int(wait.group(1)) // 1000 if wait else 0))
            if text.startswith("error"):
                break
            top = TOP.search(text) or top
        print(text)


if __name__ == "__main__":
    main()
