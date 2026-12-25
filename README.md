# Kalky

A complete calculator for Linux that stays calm. It opens as a simple one, and everything an advanced calculator offers is one step away.

![Kalky's modes and looks](docs/screenshots.png)

## What it does

- **Basic and scientific**: write the whole expression, with a live result. The keyboard and the keys on screen do the same.
- **Statistics**: a list of numbers, or pairs with regression.
- **Number bases**: HEX, DEC, OCT and BIN from 8 to 64 bits, signed or not, with clickable bits.
- **Converter**: 164 units in 21 kinds, and more than 160 currencies.
- **Graphs, equations, linear systems and matrices.**
- **Money and dates**: tip, discount, tax, loan, interest, and time between dates.
- **Four looks**: native, and three drawn after real calculators. Light, dark, or your desktop's colours.
- English, Spanish, Portuguese, French, German and Italian.

## Can I trust the results?

- Arithmetic is exact: `0.1 + 0.2` is `0.3`, and `1 ÷ 3 × 3` is `1`.
- For everything else, Kalky keeps track of the possible error and only shows digits it is sure of. When it cannot be sure, it says so.
- The tests compare thousands of random calculations with independent references: [mpmath](https://mpmath.org), Python's `fractions` and `statistics`, and GNU Units.

Some conventions: `50 + 10%` is `55`, `-2^2` is `-4`, `2^3^2` is `512`, and implicit multiplication has the same precedence as `×`, so `6÷2(1+2)` is `9`. Graphs always use radians. Equations show real solutions only.

## Keyboard

| Key | Action |
|---|---|
| Enter or = | Calculate |
| Esc | Clear |
| ↑ ↓ | Earlier calculations |
| Ctrl+1 … Ctrl+0 | Change mode |
| Ctrl+H | History |
| Ctrl+F | Functions and constants |
| Ctrl+, | Settings |

In a terminal, `kalky -e "sqrt(2)/3"` prints the result.

## Privacy

Calculations and history stay on your computer. Kalky connects to the internet for two things only: exchange rates, when you open Currency, and a check for new versions, which you can turn off.

## Install

Downloads are in [Amariless/Kalky](https://github.com/Amariless/Kalky/releases/latest): an AppImage (any distribution), a `.deb` (Ubuntu 22.04 or newer, Debian 13), an `.rpm` (Fedora, openSUSE) and a package for Arch. To build the Arch package from source, run `makepkg -si` in `packaging/linux`.

## Build

You need a C++20 compiler, CMake, Ninja, Qt 6.2 or newer, libqalculate, MPFR and GMP.

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/kalky
```

The release packages use a pinned libqalculate, built into the program so that every distribution calculates alike. See `packaging/linux`.

| Test | What it checks |
|---|---|
| `tests/reference.py` | Expressions, against mpmath |
| `tests/tools.py` | Statistics, matrices, systems, units and integers, against Python and GNU Units |
| `tests/equations.py` | Equations, against known roots and mpmath |
| `build/ui` | The real window, driven by keyboard and mouse |
| `tests/texts.py` | Every text is translated |
| `tests/startup.py` | Start time, memory and idle CPU |

## Credits and license

Kalky is free software under the [GPL-3.0-or-later](LICENSE).

- [libqalculate](https://qalculate.github.io) by Hanna Knutsson does the arithmetic (GPL-2.0-or-later).
- [GMP](https://gmplib.org) and [MPFR](https://www.mpfr.org) provide the numbers (LGPL-3.0-or-later).
- [libxml2](https://gitlab.gnome.org/GNOME/libxml2) reads the engine's definitions (MIT).
- [Qt](https://www.qt.io) draws the window (LGPL-3.0).
- [DSEG](https://github.com/keshikan/DSEG) by Keshikan is the segment display font (OFL-1.1).
- [Rates By Exchange Rate API](https://www.exchangerate-api.com).
- `src/desktopcolors.*` comes from [Inkling](https://github.com/Amariless/Inkling), by the same author (MIT).
