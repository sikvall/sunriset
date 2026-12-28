# Changelog

All notable changes to `sunriset` and `libsunriset` are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Standardized EU DST support via `--eu-dst` CLI option and `sunriset_dst_eu()` library API (last Sunday of March and October at `01:00 UTC`, `+01:00`, evaluated per year for multi-year ranges).
- Static binary build option via `make static` and `STATIC=1` (compatible with both glibc and `CC=musl-gcc`).
- Expanded `tests/test_lib.c` to 87 unit and regression tests.

### Fixed
- Monotonic UTC scanning in `sunriset_moon_calc()` so moonrise/moonset times are accurate across DST spring-forward and fall-back transitions.
- Integer overflow guard in `parse_int_exact()` and 1–2 digit restriction in `parse_month()` (prevents wrapped values like `--month 4294967297` from being accepted).
- `NaN`/`±Inf` validation in `sunriset_latlon_to_grid()`, `sunriset_tz_from_lon()`, `--angle`, and post-unit-multiplication height parsing (`-H`).
- Rejected leading whitespace and signed compass suffixes in `parse_coord()` (e.g. `--lat " -10S"`).
- Returned `0` from `sunriset_dst_offset_at()` for degenerate `start_utc == end_utc`, and avoided signed `int64_t` overflow in `sunriset_epoch_to_datetime()`.
- Direct `localtime_r()` conversion of `--tz local` solstice/equinox instants and nearest-minute rounding of solstice/equinox times in table output without `-s`.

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
