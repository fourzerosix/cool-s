![cool-s: drawn, spun, burned, doodled and detonated in a terminal](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/demo.gif)

# cool-s

> *The most universally drawn doodle in human history. Now in your terminal.*

[![CI](https://github.com/fourzerosix/cool-s/actions/workflows/ci.yml/badge.svg)](https://github.com/fourzerosix/cool-s/actions/workflows/ci.yml)
[![PyPI](https://img.shields.io/pypi/v/cool-s)](https://pypi.org/project/cool-s/)
[![Docker](https://img.shields.io/docker/v/fourzerosix/cool-s?sort=semver&label=docker)](https://hub.docker.com/r/fourzerosix/cool-s)
[![Docs](https://img.shields.io/badge/docs-github%20pages-blue)](https://fourzerosix.github.io/cool-s/)
[![OS](https://img.shields.io/badge/os-linux%20%7C%20macOS%20%7C%20WSL-blue)](#platform-support)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSE)

`cool-s` draws the legendary **Cool S** stroke by stroke - in glorious color - *right in your terminal*. Then it sets it on fire. Like `sl` but cooler, sicker, gnarlier, doper, and certainly more rad.

**[Play with it in your browser](https://fourzerosix.github.io/cool-s/)** - it's the real C program, compiled to WebAssembly - or draw your own S there and get it graded.

```
        //\\
      //    \\
    //        \\
  //            \\
  ||     ||     ||
  ||     ||     ||
  ||     ||     ||
  ||     ||     ||
  \\      \\    //
    \\      \\//
    //\\      \\
  //    \\      \\
  ||     ||     ||
  ||     ||     ||
  ||     ||     ||
  ||     ||     ||
  \\            //
    \\        //
      \\    //
        \\//
```

## Contents

1. [Install in 30 seconds](#install-in-30-seconds)
2. [Usage](#usage)
3. [Effects](#effects)
4. [Themes and styles](#themes-and-styles)
5. [The playground](#the-playground)
6. [Good places to put one](#good-places-to-put-one)
7. [The Lore](#the-lore-a-90s-kid-deep-dive)
8. [How it works](#how-it-works)
9. [Platform support](#platform-support)
10. [Troubleshooting](#troubleshooting)
11. [Development](#development)
12. [Credits and further reading](#credits-and-further-reading)

## Install in 30 seconds
*Just like the blue-box macaroni that's probably still clogging our arteries. . .while you wait for DOOM to load.*

**pip** (Linux and macOS - the binary is included, no compiler needed):

```bash
pipx install cool-s        # or: pip install cool-s
cool-s
```

**Docker** (flags go straight on the end):

```bash
docker run --rm -it fourzerosix/cool-s
docker run --rm -it fourzerosix/cool-s --fx graffiti
```

**Apptainer** (for those of us who live on a cluster):

```bash
apptainer run docker://fourzerosix/cool-s
```

**From source** (Linux / macOS / WSL / BSD):

```bash
git clone https://github.com/fourzerosix/cool-s.git
cd cool-s
make
sudo make install          # /usr/local, or: make install PREFIX=~/.local
sudo make uninstall        # we can still be friends
```

**No make, no problem** - it's one C file with no dependencies:

```bash
cc -O2 -o cool-s src/cool-s.c -lm
```

## Usage

```
cool-s [OPTIONS]

What to watch
  -x, --fx NAME[,NAME]  Play these effects after the S is drawn (see --list)
  -r, --rainbow         Rainbow finale (i just want to dance)
  -o, --oppenheimer     Detonate the S at the end
      --sl              All aboard the S train
  -p, --play            Playground: change everything live, press ? for keys
      --show            Screensaver: every effect, shuffled, until a key is pressed
      --learn           Learn to draw it, one step at a time

How it looks
  -t, --theme NAME      Color theme, or "random"
      --style NAME      neon, marker or classic
  -s, --scale N         Rows per unit, 1-15 (default: fit the terminal)
      --tag TEXT        Your own words under the S
      --solid           Paint a black background instead of the terminal's own
      --no-sparks       No spark particles (we should have also probably disabled the drink in the early 2000's)
      --plain           ASCII only, no color (or choose your own switch from the willow tree)
      --ascii           No Unicode, color is fine
      --color MODE      auto, never, 16, 256 or truecolor

Timing
  -f, --fast            Skip the drawing: print the finished S and exit
  -d, --delay USECS     Pen speed, microseconds per step (default: 40000)
      --speed X         Effect speed, 0.2 to 4 (default: 1)
      --fps N           Frames per second, 5-120 (default: 30)
      --duration SECS   Exit by itself after this long
      --seed N          Same number, same randomness

  -l, --list            List effects, themes and styles
  -V, --version         Print the version
  -h, --help            Show help (go ahead and scream - nobody is listening)
```

```bash
cool-s                         # buy the ticket, take the ride
cool-s -f -s 5                 # Instant/Large (MURRRICA MODE)
cool-s -o                      # "Now I am become death, the destroyer of S's."
cool-s -d 60000 -r             # Slow-draw with rainbow finale (like Clint Eastwood doing drag)
cool-s -x fire -t ice          # cold fire
cool-s -x spin,graffiti,o      # a triple feature
cool-s --show -t random        # leave it on at the office party
cool-s -x graffiti --tag "WAS HERE 98"
```

The start of a name is enough (`-x gra`, `-t san`), and `random` works for effects, themes and styles.

## Effects

| | | |
| --- | --- | --- |
| ![flow](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/flow.png) **flow** - light runs around the ribbon forever | ![rainbow](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/rainbow.png) **rainbow** - S's inside S's, every color | ![fire](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/fire.png) **fire** - DOOM fire, S-shaped firewood |
| ![matrix](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/matrix.png) **matrix** - the rain remembers the shape | ![spin](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/spin.png) **spin** - extruded, over an endless grid | ![train](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/train.png) **train** - the `sl` homage, steam and all |
| ![melt](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/melt.png) **melt** - left on the dashboard in July | ![vhs](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/vhs.png) **vhs** - recorded over, 10 seconds to Y2K | ![graffiti](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/graffiti.png) **graffiti** - wet paint on brick |
| ![fractal](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/fractal.png) **fractal** - an S made of S's, falling in forever | ![bounce](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/bounce.png) **bounce** - will it hit the corner? | ![warp](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/warp.png) **warp** - second star to the right |
| ![notebook](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/notebook.png) **notebook** - you did not take any notes | ![shatter](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/shatter.png) **shatter** - FINISH IT! 14 hit combo | ![oppenheimer](https://raw.githubusercontent.com/fourzerosix/cool-s/main/assets/images/oppenheimer.png) **oppenheimer** - now I am become death |

`train`, `shatter` and `oppenheimer` end by themselves. The rest run until you press a key. In a list, the endless ones get about 7 seconds each.

### The Oppenheimer mode (`-o`)

After the S finishes drawing, there is a brief countdown. Then:

1. **Flash** - one blinding white frame that fades (a single flash, no strobe - be kind to your photosensitive friends)
2. **Shockwave** - a ring pulses outward while the S leaves in 1,100 pieces
3. **The cloud** - rises, boils and cools
4. **Fallout** - ash drifts down
5. Stick around. You can't kill it. Nobody ever has.

*"Now I am become death, the destroyer of S's."*
- J. Robert Oppenheimer (paraphrased; he was talking about a different kind of S)

## Themes and styles

**Themes** (`-t`): `classic` `neon` `vapor` `hotrod` `matrix` `ice` `handheld` `bloodmoon` `bubblegum` `goldchain` `slime` `santeria` `ballpoint` `mono`

**Styles** (`--style`):

| Style | What it is |
| --- | --- |
| `neon` | Fine braille lines with a glow around them. The default when your terminal can do it. |
| `marker` | Fat chisel-tip strokes in half blocks. |
| `classic` | The original `\\ // \|\|` ASCII. The default on simple terminals. |

It looks at your terminal and does the right thing: truecolor, 256 colors, 16 colors, no color ([`NO_COLOR`](https://no-color.org) is respected), with or without Unicode.

## The playground

`cool-s -p`, or press `p` while any `cool-s` is running.

| Key | What it does |
| --- | --- |
| `space`, `right` / `left` | Next / previous effect |
| `t` / `T` | Next / previous theme |
| `s` | Line style |
| `r` | Surprise me |
| `d` | Draw it again |
| `b` | Blow it up |
| `f` | Freeze |
| `+` / `-` | Faster / slower |
| click, drag | Make sparks |
| `?` | All of this, on screen |
| `q`, `Esc` | Quit |

## Good places to put one

**In your shell**, so every new terminal starts correctly. `-f` prints the S where the cursor is and never clears your screen:

```bash
echo 'cool-s -f -s 1' >> ~/.bashrc
```

**In a pipe.** When the output is not a terminal you get clean ASCII with no escape codes:

```bash
cool-s | tee /dev/pts/3        # say hi to a coworker
cool-s -f -s 1 > /etc/motd     # say hi to all of them
```

**As a tmux screensaver:**

```bash
tmux set -g lock-command 'cool-s --show' \; set -g lock-after-time 300
```

**For the next generation:**

```bash
cool-s --learn
```

## The Lore (a 90s kid deep-dive)

If you grew up in the 80s or 90s, you know the S. You didn't learn it in class. You didn't read it in a book. Some kid - maybe on the bus, maybe at lunch, maybe during a math test you were definitely failing - leaned over and showed you six lines, then connected them. Then added a pointy top and a pointy bottom. Suddenly, you had the coolest thing your pen had ever made.

You covered your Trapper Keeper in them. Your desk. The margins of your Lisa Frank notebook. The back of your hand. Time itself had no meaning while the S was being drawn.

But where did it come from? Nobody knew. Nobody *knows*. That's kind of the thing.

### What even is it?

The Cool S - also known as the Universal S, the Super S, the Pointy S, and the Graffiti S - is a graffiti sign in popular culture and childlore, typically doodled on children's notebooks or graffitied on walls. It consists of exactly 14 line segments forming a stylized, pointed S-shape. It has also been compared to the infinity symbol - the S appears to have depth, where the overlap in the center and the appearance of a potential altitude change at the top and bottom make it look like it connects back to itself, whilst making the world around you connect in a sort of ethereal way (as you listen to the self-titled Sublime album - love is, it's what we've got - remember that).

Mathematically speaking, the Cool S has no reflection symmetry but has 2-fold rotational symmetry. Spin it 180 degrees and it looks identical (which is deeply satisfying and also completely useless information that you will now think about every time you draw one - see you in your dreams). It is not useless to us: the test suite checks it at every size.

### The construction (the sacred recipe)

This is the part that made it viral before "viral" was a word:

1. Draw three short vertical bars - evenly spaced (or it's detention and verbal abuse)
2. Draw three more identical bars directly below - with a matching gap (a gap bigger than yo momma's)
3. Connect them with two diagonal lines - crossing left to right (Allen Iverson style - breakin' ankles)
4. Cap the top with an inverted V (for all the hAters)
5. Cap the bottom with a V (for Vendetta)
6. Add two short closing strokes at the middle junctions (cuz' who don't love closing strokes at the middle junction, ammirite?)

That's it. That's the whole secret. Once you knew it, you couldn't stop. A professor of language and media at Middlesex University put it well when interviewed by VICE:

"*It's probably a Moebius strip - it can't be drawn continuously, but it does have a perpetual flow. Most nine-year-olds can't draw, so when someone hands them a magical recipe to create something fairly cool on demand, that'll go viral.*"

### Origin (O.G.)

The exact origin of the Cool S is unknown, but it became prevalent around the early 1980s as a part of graffiti culture. Some people report seeing it as early as the 1960s. Similar designs for the S have also been identified as early as 1890. One art history professor suggested it may have originated as a "decorated initial" in medieval scripts. So quite possibly the Cool S may have been invented by medieval monks (NOW, that's what I call RAD).

Jon Naar's photographs of graffiti in New York City, taken in 1973 and published in *The Faith of Graffiti* in 1974, frequently contain the symbol. Jean-Michel Basquiat - one of the most influential artists of the 20th century - occasionally featured it in his artworks, including *Charles the First*, and in *Untitled (Olive Oyl)* it is labelled "CLASSIC S OF GRAFF."

### Childlore (sweet dreams are made of these)

The most compelling explanation isn't really an explanation at all - it's a classification. The Cool S is generally considered to be an artifact of childlore, meaning that it is taught by children to children over the course of generations. It spreads the same way jump-rope rhymes spread (just how your mom's legs spread 9 months before your ugly ass popped out). The same way that thing where you hold someone's wrists and spin them spread. Kid sees it, kid learns it, kid teaches it, repeat.

A 2022 Atlantic article on childlore noted that kids have been passing down games, rhymes, and legends this way since forever - and that the Cool S is one of the purest modern examples of the form. No adult invented it (no such thing as adults). No corporation owns it (*well...*). No one put it in a textbook. It just *exists*, flowing from kid to kid like a slightly more geometric version of cooties or bags of the devil's lettuce.

### The terminal dimension

This is where `cool-s` enters the picture. The S has been drawn on notebooks, walls, desks, arms, textbook covers, bathroom stalls, and the margins of history exams. It has been photographed by documentary photographers in 1973, painted by Basquiat, worn on streetwear, and apparently trademarked by a former coffee van entrepreneur.

It had never been drawn, stroke by stroke, in 7-stage animated ANSI color with optional spark particles and an atomic bomb finale, in a Linux terminal.

*Until now*.

## How it works

Everything is in [`src/cool-s.c`](src/cool-s.c): C99, libc and `libm`, nothing else.

**The geometry.** 14 segments in 7 stages, on a grid 4 units wide and 10 tall:

| Stage | What is drawn | Color in `classic` |
|------:|--------------------------------|---------|
| 1 | Three top vertical bars | White |
| 2 | Three bottom vertical bars | White |
| 3 | Two diagonal connectors | Cyan |
| 4 | Top inverted-V cap | Yellow |
| 5 | Bottom V base | Green |
| 6 | Left closing diagonal | Magenta |
| 7 | Right closing diagonal | Red |

**The perpetual flow.** The professor was onto something. Follow the pen from one loose end to the other and the S turns out to be two identical chains of seven segments, each the other one turned 180 degrees. That is how the light in `flow` can run around it forever without a seam.

**The picture.** Every frame has three layers: light at 1x2 per character, braille dots at 2x4 per character, and text. They are flattened into a grid of characters, and only the cells that changed since the last frame are sent, in one synchronized update. On an 80x24 terminal that is a few percent of one CPU core.

**The good manners.** It draws on the alternate screen, so your scrollback is untouched. Ctrl-C, Ctrl-Z, `kill`, a closed window and a resize are all handled, and your terminal comes back the way it was.

**The website** and the screenshots above come from the same C file, built as a library.

## Platform support

| Platform | Status |
| --- | --- |
| Linux (x86-64, arm64) | Full support, wheels included, any distro |
| macOS 11+ (Intel, Apple silicon) | Full support, universal wheel included |
| WSL / Windows Terminal | Full support |
| FreeBSD / other POSIX | Compiles from source, should work |
| Windows (native cmd) | No, but [the website](https://fourzerosix.github.io/cool-s/) runs anywhere |

If your terminal was made after 1990, you're fine.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| Boxes or question marks instead of dots | Your font has no braille. Try `--style classic`, `--ascii`, or a font such as DejaVu Sans Mono |
| It's ASCII and you want neon | Your locale is not UTF-8: `export LANG=en_US.UTF-8`, or `C.UTF-8` |
| Bands instead of smooth colors | The terminal said 256 colors. If it can do more: `--color truecolor` |
| Choppy over a slow SSH link | `--fps 12`, `--style classic`, or a smaller window |
| Hard to see on a light background | `--solid`, or `-x notebook`, which was born for it |
| `docker run` prints one S and exits | It has no terminal. Add `-it` |

## Development

```bash
make check      # smoke test, needs only a compiler
make test       # full suite in a real pseudo-terminal (pip install pytest pyte)
make fuzz       # every effect at odd sizes under sanitizers
make site       # build the website into public/
make media      # re-render the pictures in this README
```

Adding an effect takes one function and one line in a table. See [CONTRIBUTING.md](CONTRIBUTING.md). Releases are described in [RELEASING.md](RELEASING.md).

## Credits and further reading

- [Cool S - Wikipedia](https://en.wikipedia.org/wiki/Cool_S) - the canonical reference
- [Mobius Strip](https://en.wikipedia.org/wiki/M%C3%B6bius_strip) - in mathematics
- [What the Hell Was That 'S' Thing Everyone Drew in School?](https://www.vice.com/en/article/that-s-thing-everyone-drew-in-school-what-is-it/) - VICE, 2016
- [Meet the Guy Who Just Trademarked 'The S Thing'](https://www.vice.com/en/article/meet-the-guy-who-just-trademarked-the-s-thing-cool-s-pointy-s-stussy-s/) - VICE, 2020
- [Investigating the Origins of the S, Again](https://www.vice.com/en/article/the-internet-tried-hard-to-solve-the-mystery-of-the-s/) - VICE, 2017
- [The Faith of Graffiti](https://en.wikipedia.org/wiki/The_Faith_of_Graffiti) - Norman Mailer & Jon Naar, 1974
- `sl` - the original terminal toy this was inspired by
- More from the same desk: [DanEQ](https://github.com/fourzerosix/DanEQ), [SAMPire](https://github.com/fourzerosix/SAMPire), [SHEAradio](https://github.com/fourzerosix/SHEAradio)

> *R.I.P. Daniel John Epeneter - Love you cuzzo!*
