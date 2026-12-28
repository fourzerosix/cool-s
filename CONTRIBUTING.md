# Contributing to cool-s

Thank you for wanting to make the Cool S even cooler!

```bash
git clone https://github.com/fourzerosix/cool-s.git
cd cool-s
make && ./cool-s -p
```

## House rules

- C99, no dependencies beyond libc and libm
- Keep the single-file spirit of `src/cool-s.c`. There is a map of it at the top of the file
- It must still look like something with `--plain`, and must not crash in a 1x1 terminal. `make fuzz` checks the second part
- No strobing. One flash is a bomb, ten flashes is a hospital visit
- Moving things use `dt`, never frame counts, so `--fps` and `--speed` keep working

## Add an effect

1. Write it, anywhere among the others in section 3:

   ```c
   static void fx_yours(float t, float dt) {      /* t is 0 on the first call: set up there */
       S s = main_s();                            /* the S, centered, in the user's style */
       s.mode = C_FLOW; s.phase = t * .5f;
       s.rot = sinf(t) * .3f;
       draw_s(&s);
       if (rnd() < dt * 4) burst(s.cx, s.cy, 20, 40, grad(rnd()));
   }
   ```

2. Add a row to the `FX` table with its name, a short description, and a length in seconds (0 means it runs until a key is pressed).
3. Mention it in `README.md` and `man/cool-s.6`. A test will remind you.

It shows up in `--list`, `--show`, the playground and the website by itself. Themes work the same way: one row in `THEMES`, seven colors.

## Before you open a pull request

```bash
make check test fuzz       # needs: pip install pytest pyte
```

Add a line to `CHANGELOG.md`.

## Ideas

- Homebrew formula, Snap, Flatpak, AUR, Spack package
- Native Windows console support
- Sound: a pencil on paper
- `--fx etchasketch`, `--fx dotmatrix`, `--fx lavalamp`
