# Sunriset

A fast, zero-dependency C11 command-line tool and reusable library (`libsunriset`) for calculating solar sunrise, sunset, solar noon, twilight, solstices/equinoxes, and lunar illumination/quarter/moonrise/moonset tables anywhere on Earth.

## Features

- **Solar calculations (NOAA / Jean Meeus):** Official sunrise/sunset, solar noon, daylight & night length, plus civil (`-c`), nautical (`-n`), astronomical (`-a`) twilight, and custom solar elevation angles (`--angle`).
- **Observer height dip (`-H, --height`):** Supports metres (`m`), kilometres (`k`/`km`), feet (`ft`), and miles (`mi`)—including ionospheric D-layer sunrise/sunset with optional `--no-refraction`.
- **Maidenhead grid locators (`-g, --grid`):** Accepts 4-, 6-, or 8-character locators (e.g. `JP80tm`) as an alternative to `--lat`/`--long`.
- **Flexible date ranges:** Today (default), single day (`-d`), custom range (`--date-start`/`--date-end`), single or comma-separated months (`-m jan,feb,mar`), or full year (`-y`).
- **Timezones & DST:** Longitude-derived ±7.5° local zones by default, `--utc`, explicit `--tz [±]HH[:MM]`, OS timezone with per-day DST (`--tz local`), standardized EU DST (`--eu-dst`), or manual `--dst-start` / `--dst-end` / `--dst-offset`.
- **Solstices & equinoxes:** Automatically reported whenever they fall within the calculated dates.
- **Lunar data (`-M, --moon`):** Illumination %, lunar quarter (`Q1`–`Q4`), moonrise, and moonset.
- **Output formats:** Aligned text tables (with per-month headers for multi-month ranges), CSV (`-f csv`), JSON (`-j` / `--json`), selectable columns (`-C, --columns`), seconds precision (`-s`), and `--no-header`.
- **Reusable C11 library (`libsunriset`):** See [LIBREADME.md](LIBREADME.md) for the library API and linking guide.

## Building & Installing

```sh
make            # builds libsunriset.a, libsunriset.so, sunriset, and sunriset.pc
make static     # builds a statically linked sunriset binary (or: make STATIC=1)
make test       # runs the unit & astronomical reference test suite
sudo make install
```

For a smaller, glibc-free static binary, build with musl if installed:

```sh
make clean && make static CC=musl-gcc
```

Packaging targets:

```sh
make tarball    # creates sunriset-<version>.tar.gz
make deb        # creates sunriset_<version>_<arch>.deb
```

## Examples

```sh
# Today's sunrise and sunset at 60.5°N, 17.6°E
sunriset --lat 60.5 --long 17.6

# June solstice with solar noon and Moon data
sunriset --grid JP80tm --date 2026-06-21 -M -C date,sunrise,noon,sunset,daylight,night,moonrise,moonset,moon

# Ionospheric D-layer (80 km) sunrise/sunset without tropospheric refraction
sunriset --lat 60.5 --long 17.6 --date 2026-12-21 --height 80km --no-refraction

# Multiple months with standardized EU DST in JSON format
sunriset --lat 60.5 --long 17.6 --month mar,jun,dec --year 2026 --eu-dst -j
```

## Documentation

- [PROJECT.md](PROJECT.md) — Full CLI and technical specification
- [LIBREADME.md](LIBREADME.md) — `libsunriset` C11 library guide
- [CHANGELOG.md](CHANGELOG.md) — Release history and changelog

## License

MIT License — Copyright (c) 2026 Täpp-Anders Sikvall `<anders@sikvall.se>`. See [LICENSE](LICENSE).
