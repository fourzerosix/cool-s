"""
cool_s -- Draw the legendary Cool S in your terminal.

The program itself is C (src/cool-s.c). This package finds the binary that came
with the wheel and hands the terminal over to it. If there is no binary, because
pip installed from source on a machine without a compiler, it is compiled on
first use and kept in your cache folder.

    cool-s                     # from the shell
    python -m cool_s -o        # same thing

    from cool_s import run
    run(["--fx", "fire"])      # replaces the current process
"""

__version__ = "2.0.0"
__all__ = ["main", "run", "binary"]

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

_HERE = Path(__file__).resolve().parent


def _source() -> Path:
    for path in (_HERE / "cool-s.c", _HERE.parent / "src" / "cool-s.c"):  # installed, or a git checkout
        if path.exists():
            return path
    raise RuntimeError("the C source is missing. Try: pip install --force-reinstall cool-s")


def _cache_dir() -> Path:
    base = os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache"
    return Path(base) / "cool-s"


def binary() -> Path:
    """Path of a cool-s binary that runs on this machine, compiling one if needed."""
    bundled = _HERE / "cool-s"
    if os.access(bundled, os.X_OK):
        return bundled

    source = _source()
    built = _cache_dir() / f"cool-s-{__version__}-{os.uname().sysname}-{os.uname().machine}"
    if os.access(built, os.X_OK) and built.stat().st_mtime >= source.stat().st_mtime:
        return built

    cc = next((c for c in (os.environ.get("CC"), "cc", "gcc", "clang") if c and shutil.which(c)), None)
    if not cc:
        raise RuntimeError("no C compiler found. Install gcc or clang and run cool-s again "
                           "(Debian: apt install gcc, Rocky: dnf install gcc, macOS: xcode-select --install)")
    print(f"cool-s: compiling with {cc}, this happens once...", file=sys.stderr)
    built.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=built.parent)
    os.close(fd)
    try:
        r = subprocess.run([cc, "-O2", "-o", tmp, str(source), "-lm"], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(f"{cc} could not compile it:\n{r.stderr}")
        os.chmod(tmp, 0o755)
        os.replace(tmp, built)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)
    return built


def run(args=None):
    """Replace this process with cool-s. Uses sys.argv when no arguments are given. Does not return."""
    path = binary()
    sys.stdout.flush()
    os.execv(str(path), ["cool-s", *(sys.argv[1:] if args is None else args)])


def main():
    if os.name != "posix":
        sys.exit("cool-s needs Linux, macOS or WSL. The website works anywhere: https://fourzerosix.github.io/cool-s/")
    try:
        run()
    except KeyboardInterrupt:
        sys.exit(130)
    except (RuntimeError, OSError) as exc:
        sys.exit(f"cool-s: {exc}")
