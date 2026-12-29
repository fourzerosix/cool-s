import re
import signal
import subprocess
from pathlib import Path

import pytest
from conftest import tty_state

ROOT = Path(__file__).resolve().parent.parent

S_AT_SCALE_1 = r"""
    //\\
  //    \\
  || || ||
  || || ||
  \\  \\//
  //\\  \\
  || || ||
  || || ||
  \\    //
    \\//
""".strip("\n")


def run(binary, *args, **kw):
    return subprocess.run([binary, *args], capture_output=True, text=True, timeout=20, **kw)


def names(binary, heading):
    text = run(binary, "--list").stdout.split(heading)[1].split("\n\n")[0]
    return text


def effects(binary):
    return re.findall(r"^  (\w+)", names(binary, "Effects (--fx)"), re.M)


# ---- Output that is not a terminal ------------------------------------------

def test_the_s_is_the_s(binary):
    assert run(binary, "-f", "--plain", "-s", "1").stdout.rstrip("\n") == S_AT_SCALE_1


@pytest.mark.parametrize("scale", range(1, 16))
def test_rotating_it_180_degrees_changes_nothing(binary, scale):
    rows = run(binary, "-f", "--plain", "-s", str(scale)).stdout.rstrip("\n").split("\n")
    grid = [r[2:].ljust(8 * scale) for r in rows]
    assert len(grid) == 10 * scale
    assert [r[::-1] for r in reversed(grid)] == grid


def test_pipes_get_plain_text_even_without_flags(binary):
    for args in ([], ["-o"], ["-r"], ["--show"], ["-p"], ["-f"]):
        r = run(binary, *args)
        assert r.returncode == 0 and "\033" not in r.stdout and r.stdout.count("\n") == 20, args


def test_color_can_be_forced_into_a_pipe(binary):
    assert "\033[38;2;" in run(binary, "-f", "--color", "truecolor").stdout
    assert "\033[38;5;" in run(binary, "-f", "--color", "256").stdout


def test_old_flags_still_work(binary):
    for args in (["-f"], ["-d", "0"], ["-s", "8", "-f"], ["-r"], ["-o", "--no-sparks", "--plain"], ["--oppenheimer"], ["-h"], ["--help"]):
        assert run(binary, *args).returncode == 0, args


@pytest.mark.parametrize("args,says", [
    (["--nope"], "nope"), (["-s", "banana"], "number"), (["-s", "99"], "1 to 15"), (["-d", "-5"], "number"),
    (["--fx", "nope"], "no effect"), (["--theme", "nope"], "no theme"), (["extra"], "extra"), (["--color", "mauve"], "color"),
])
def test_mistakes_are_explained(binary, args, says):
    r = run(binary, *args)
    assert r.returncode == 1 and says in r.stderr


def test_versions_agree(binary):
    v = (ROOT / "VERSION").read_text().strip()
    assert run(binary, "--version").stdout.split()[1] == v
    assert f'COOL_S_VERSION "{v}"' in (ROOT / "src/cool-s.c").read_text()
    assert f'__version__ = "{v}"' in (ROOT / "cool_s/__init__.py").read_text()
    assert f"cool-s {v}" in (ROOT / "man/cool-s.6").read_text().split("\n")[0]
    assert f"## [{v}]" in (ROOT / "CHANGELOG.md").read_text()


def test_every_option_effect_and_theme_is_documented(binary):
    helptext, man = run(binary, "--help").stdout, (ROOT / "man/cool-s.6").read_text().replace("\\-", "-")
    readme = (ROOT / "README.md").read_text()
    for opt in set(re.findall(r"--[a-z][a-z-]+", helptext.split("Examples")[0])):
        assert opt in man, f"{opt} missing from the man page"
        assert opt in readme, f"{opt} missing from the README"
    for name in effects(binary) + names(binary, "Themes (--theme)").split():
        assert name in man and name in readme, name


# ---- A real terminal --------------------------------------------------------

def check_restored(t):
    out = t.out.decode(errors="replace")
    assert out.count("\033[?1049h") == out.count("\033[?1049l") >= 1
    assert out.rstrip().endswith("\033[?1049l")
    assert "\033[?25h" in out
    assert tty_state(t.slave) == t.before


def test_fast_mode_prints_and_leaves_it_there(term):
    t = term("-f")
    assert t.wait() == 0
    assert b"\033[2J" not in t.out and b"1049" not in t.out and "\u28ff".encode()[:1] in t.out


def test_any_key_exits(term):
    t = term("-d", "2000")
    t.read(1.2)
    t.keys("x")
    assert t.wait() == 0
    check_restored(t)


@pytest.mark.parametrize("sig,code", [(signal.SIGINT, 0), (signal.SIGTERM, 143), (signal.SIGHUP, 129)])
def test_signals_restore_the_terminal(term, sig, code):
    t = term("-p")
    t.read(0.4)
    t.signal(sig)
    assert t.wait() == code
    check_restored(t)


def test_suspend_and_resume(term):
    t = term("-p")
    t.read(0.4)
    t.signal(signal.SIGTSTP)
    t.read(0.4)
    assert t.out.rstrip().endswith(b"\033[?1049l")
    t.signal(signal.SIGCONT)
    t.read(0.4)
    assert t.out.count(b"\033[?1049h") == 2
    t.keys("q")
    assert t.wait() == 0
    check_restored(t)


def test_resizing_while_it_runs(term):
    t = term("-p", "-x", "fire", "-d", "0")
    for cols, rows in ((200, 60), (20, 6), (1, 1), (500, 200), (3, 50), (80, 24)):
        t.resize(cols, rows)
        t.signal(signal.SIGWINCH)
        t.read(0.25)
        t.keys(" ")
        assert t.proc.poll() is None
    t.keys("q")
    assert t.wait() == 0


def test_playground_keys_and_mouse(term):
    t = term("-p", "-d", "0")
    t.read(0.4)
    for k in ["?", "?", *" nntTsssrfbd+-", "\033[C", "\033[D", "\033[A", "\033[<0;20;10M", "\033[<32;22;11M", "\033[<0;22;11m"]:
        t.keys(k)
        t.read(0.06)
        assert t.proc.poll() is None, repr(k)
    t.keys("q")
    assert t.wait() == 0
    check_restored(t)


def test_finite_effects_end_by_themselves(term):
    t = term("-f", "-x", "shatter", "--speed", "4")
    assert t.wait() == 0
    check_restored(t)


def test_learn_waits_for_you(term):
    pyte = pytest.importorskip("pyte")
    t = term("--learn", "-d", "1000")
    t.read(1.0)
    screen = pyte.Screen(80, 24)
    stream = pyte.ByteStream(screen)
    stream.feed(re.sub(rb"\033\[\?2026[hl]", b"", t.out))
    assert any("Three short vertical lines" in line for line in screen.display)
    t.keys("       ")
    t.keys("q")
    t.wait()


@pytest.mark.parametrize("mode", [["--plain"], ["--ascii"], ["--color", "16"], ["--color", "256"], ["--style", "marker"], ["--style", "classic", "--solid"]])
@pytest.mark.parametrize("size", [(80, 24), (7, 3), (230, 70)])
def test_every_effect_in_every_mode(term, binary, mode, size):
    t = term("-f", "-x", ",".join(effects(binary)), "--theme", "random", "--speed", "4", "--duration", "2.5", *mode, cols=size[0], rows=size[1])
    t.read(0.2)
    for _ in effects(binary):                      # p opens the playground, then step through them all
        t.keys("p" if not t.out.count(b"1002h") else " ")
        t.read(0.09)
    assert t.wait() == 0
    check_restored(t)
    if "--plain" in mode:
        body = re.sub(rb"\033\[[0-9;?]*[A-Za-z]", b"", t.out)
        assert all(b < 128 for b in body)
        assert not re.search(rb"\033\[[0-9;]*[1-9][0-9;]*m", t.out)
