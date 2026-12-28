# Changelog

All notable changes to `sunriset` and `libsunriset` are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-28

### Added
- **Core C11 library (`libsunriset`):**
  - Pure ISO C11 (`-std=c11`, `-lm` only), thread-safe, allocation-free public API in `include/sunriset.h`.
  - NOAA / Jean Meeus solar calculations (sunrise, sunset, solar noon, daylight & night length) with 2-pass iterative refinement and polar day/night handling.
  - Civil (`-c`), nautical (`-n`), astronomical (`-a`) twilight presets and custom solar elevation angles (`--angle`).
  - Observer height horizon dip (`-H, --height` supporting `m`, `k`/`km`, `ft`, `mi`) and `--no-refraction` for high-altitude / ionospheric D-layer sunrise.
  - Solstices and equinoxes (Meeus Ch. 27) reported automatically when within the calculated dates.
  - Lunar calculations (`-M, --moon`): illumination %, lunar quarter (`Q1`–`Q4`), moonrise, and moonset.
  - Maidenhead grid locator decoding & encoding (4, 6, or 8 characters) via `-g, --grid`.
  - Standard ±7.5° longitude timezone calculation, OS per-day DST (`--tz local`), and manual DST (`--dst-start`, `--dst-end`, `--dst-offset`).
- **CLI (`sunriset`):**
  - Custom argument parser supporting negative coordinates/offsets and optional space-separated values for `-m, --month [list]` (including comma-separated lists like `jan,feb,mar`) and `-y, --year [year]`.
  - Flexible date modes: today (default), single day (`-d`), custom range (`--date-start`/`--date-end`), month(s), and full year.
  - Output formats: aligned text `table` (with per-month headers for multi-month ranges), `csv`, and `json` (`-j, --json`), plus `-C, --columns`, `-s, --seconds`, and `--no-header`.
- **Versioning, build, packaging & documentation:**
  - Single version & build metadata authority in `include/version.h`.
  - `Makefile` targets: `all`, `lib`, `test`, `install`, `uninstall`, `tarball`, `deb`, `clean`, plus `sunriset.pc` (`pkg-config`).
  - 61-test unit & astronomical reference suite in `tests/test_lib.c`.
  - Full Doxygen comments across all headers and sources.
  - MIT `LICENSE`, `.gitignore`, `README.md`, `PROJECT.md`, `LIBREADME.md`, and `CHANGELOG.md`.

### Removed
- Legacy monolithic `main.c` and plain-text `README` / `PROJECT` files.
