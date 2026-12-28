# Changelog

All notable changes to `sunriset` and `libsunriset` are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- **Visual terminal features:**
  - High-resolution 76×36 (18-row Unicode half-block) world greyline & solar terminator map (`--map`) with rounded borders, lat/lon scale, 5-level ANSI 256-color twilight shading (`--color` / `--no-color`), subsolar (`☉`), sublunar (`☾`), observer QTH (`★`), and optional DX path (`◆` / `·`).
  - Built-in live refresh mode (`--watch [min]`, default 1 minute) for continuous in-place terminal updates (combinable with `--now` and `--map` for a live sky & greyline dashboard).
  - 24-hour Unicode daylight/twilight timeline bar column (`-C ...,bar`) showing night (`░`), civil twilight (`▒`), daylight (`█`), and solar noon (`│`).
  - Optional UTF-8 Moon phase glyphs (`🌑`–`🌘`) via `--moon-icons` and `sunriset_moon_phase_icon()`.
- **Amateur radio, ionospheric & geodesic features:**
  - Dual-grid DX path and greyline overlap mode (`--dx <grid|lat,lon>`, `--greyline-window <min>`) backed by `sunriset_geodesic()` and `sunriset_greyline_overlap()`.
  - Ionospheric layer presets via `--layer <d|e|f2>` (`80km` / `110km` / `300km`, no refraction) and tangent screening altitude via `--screening-height <val>` (`screening_height_m` in `struct sunriset_params`).
- **Richer solar, lunar & photography modes:**
  - Instantaneous sky snapshot (`--now`, `--at <HH:MM[:SS]>`) showing Sun & Moon azimuth/elevation, sky state, next-event countdown, and daylight delta, backed by `sunriset_solar_position()` and `sunriset_moon_position()`.
  - Photography Golden Hour & Blue Hour schedule mode (`--photo`).
  - New selectable output columns (`-C`): `sunrise_az` (`dawn_az`), `sunset_az` (`dusk_az`), `noon_el` (`max_el`), `delta`, and `bar`, backed by `sunrise_az_deg`, `sunset_az_deg`, `noon_el_deg` in `struct sunriset_result` and `sunriset_date_prev()`.
  - Exact major Moon phase timestamps (New, First Quarter, Full, Last Quarter) in table footer and JSON `"moon_phases"` array via `sunriset_moon_phases_in_range()`.
- **CLI ergonomics, DST & packaging:**
  - Default configuration files (`~/.sunrisetrc`, `~/.config/sunriset/config`) and `SUNRISET_*` environment variables (`src/config.c`).
  - DMS coordinate parsing (`60°30'00"N`, `60d30'00"N`, `60:30:00N`) in `--lat`/`--long` and `--dx`.
  - Standardized EU DST (`--eu-dst`, `sunriset_dst_eu()`) and US/North American DST (`--us-dst`, `sunriset_dst_us()`).
  - Static binary build option via `make static` and `STATIC=1` (compatible with both glibc and `CC=musl-gcc`).
  - Versioned shared library `SONAME` (`libsunriset.so.1.0.0` → `libsunriset.so.1` → `libsunriset.so`), Unix man page (`man/sunriset.1`), shell completions (`bash`, `zsh`, `fish`), and `Doxyfile` (`make docs`).
  - Expanded `tests/test_lib.c` to 122 unit and regression tests.

### Fixed
- Monotonic UTC scanning in `sunriset_moon_calc()` so moonrise/moonset times are accurate across DST spring-forward and fall-back transitions.
- Integer overflow guard in `parse_int_exact()` and 1–2 digit restriction in `parse_month()` (prevents wrapped values like `--month 4294967297` from being accepted).
- `NaN`/`±Inf` validation in `sunriset_latlon_to_grid()`, `sunriset_tz_from_lon()`, `--angle`, and post-unit-multiplication height parsing (`-H`).
- Rejected leading whitespace and signed compass suffixes in `cli_parse_coord()` (e.g. `--lat " -10S"`).
- Returned `0` from `sunriset_dst_offset_at()` for degenerate `start_utc == end_utc`, and avoided signed `int64_t` overflow in `sunriset_epoch_to_datetime()`.
- Direct `localtime_r()` conversion of `--tz local` solstice/equinox instants and nearest-minute rounding of solstice/equinox times in table output without `-s`.
- Corrected `src/version.h` reference in `PROJECT.md` to `include/version.h`.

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
