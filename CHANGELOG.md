# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2026-12-27

Same S, new everything else. All the old flags still work.

### Added
- 15 effects, on their own or as a playlist (`--fx spin,graffiti,o`): flow, rainbow, fire, matrix, spin, train, melt, vhs,
  graffiti, fractal, bounce, warp, notebook, shatter and oppenheimer
- 14 color themes (`--theme`) and three line styles (`--style`): glowing braille `neon`, fat `marker`, and the original ASCII as `classic`
- `--play`: a playground where everything changes live, with mouse sparks. Or press `p` while it runs
- `--show` (screensaver), `--learn` (step-by-step lesson), `--sl` (all aboard), `--tag` (your own words)
- `--speed`, `--fps`, `--duration`, `--seed`, `--solid`, `--ascii`, `--color`, `--list`, `--version`, and long names for the short flags
- Truecolor, 256 and 16 color output, chosen by looking at the terminal. `NO_COLOR` is respected
- A new website that runs this program in the browser (WebAssembly) and lets you draw your own S and get graded
- Prebuilt wheels for Linux (x86-64, arm64) and macOS (universal), so `pip install` no longer needs a compiler
- Docker image for amd64 and arm64, also on GHCR
- Test suite, sanitizer fuzzing, and CI on Linux, Linux arm64 and macOS

### Changed
- Oppenheimer mode has a countdown, a real mushroom cloud and an ending. The strobe is now a single fading flash
- The S fills the terminal by default, and `-s` goes up to 15. Out-of-range values are an error instead of being quietly adjusted
- Runs on the alternate screen: your scrollback is left alone

### Fixed
- `-f` erased the S the moment it had printed it
- Output in a pipe was full of escape codes and cleared the screen of whoever read it
- Sparks erased parts of the S they flew over
- Resizing, `kill` and Ctrl-Z could leave the terminal without a cursor or echo
- `pip install` into a system directory failed on first run, because the wrapper compiled into its own package folder
- `cool_s.__version__`, the man page, `VERSION` and the binary all disagreed. One command changes them now, and a test checks them
- Every release tried to publish to PyPI and Docker twice, from two workflows. The second PyPI upload could only fail
- The README's `docker run ... cool-s -o` example passed `cool-s` as an unknown option

## [1.0.1] - 2026
Geometry rebuilt from scratch - the old approach used a flipped Cartesian coordinate system that accumulated rounding errors across multiple transformations. The new approach uses a simple square-pixel grid (x: 0-4, y: 0-10) where every segment is placed by hand - at render time, col = sq_x × scale × 2 (the ×2 compensates for terminal character aspect ratio so diagonals look like actual 45 degree angles) and row = sq_y × scale. The shape now matches the Wikipedia geometry cleanly - yeehaw.

Auto-fit. If your requested scale would make the S taller or wider than the terminal, it silently steps scale down until it fits - no more clipping.

-o / --oppenheimer flag. Three phases:

    Flash - rapid white strobe fills the screen
    Shockwave - an expanding ring pulses outward while every lit pixel becomes a debris particle flying away from center with physics
    Fallout - remaining particles drift down and fade to ash before the screen clears

"Now I am become death, the destroyer of S's."

## [1.0.0] - 2026

### Added
- Initial release
- Animated 7-stage construction of the Cool S
- ANSI color support with per-stage colors
- Spark particle effects
- `-f` fast mode
- `-d USECS` delay control
- `-s SCALE` scale factor (1–8)
- `-r` rainbow finale mode
- `--no-sparks` flag
- `--plain` flag for colorless output
- Auto-centering in terminal
- Waits for keypress before exiting (interactive mode)
- `make install` / `make uninstall` targets
- Man page (`man cool-s`)
