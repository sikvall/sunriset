# Changelog

All notable changes to `sunriset` and `libsunriset` are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Configuration profile management via `--config <file>` (load defaults exclusively from a specified file), `--config-create` (generate a richly commented starter configuration file with automatic parent directory creation and no-overwrite protection), and `--query` (dump the exact CLI parameters needed to reproduce the active configuration file(s) or `--config <file>`).
- Expanded configuration file keys (`color`, `no_header`, `twilight`, `angle`, `screening_height`, `layer`, `no_refraction`, `greyline_window`, `watch_interval`), inline `#`/`;` comment stripping, quoted values, and flexible boolean parsing (`true`/`false`, `yes`/`no`, `on`/`off`, `1`/`0`).
- Comprehensive Unix manual page (`man/sunriset.1`) with full option reference, column descriptions, configuration keys, five suggested profile templates, and practical recipes.
- Updated bash, zsh, and fish completions for `--config`, `--config-create`, and `--query`.

### Changed
- Bumped version to `1.0.1` in `include/version.h` and synced all documentation (`README.md`, `PROJECT.md`, `LIBREADME.md`, `CHANGELOG.md`, `man/sunriset.1`).

### Fixed
- Used `SUNRISET_VERSION` in `tests/test_lib.c` version check so `include/version.h` remains the sole version authority.

## [1.0.0] - 2026-12-28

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
- **Core C11 library (`libsunriset`):**
  - Pure ISO C11 (`-std=c11`, `-lm` only), thread-safe, allocation-free public API in `include/sunriset.h`.
  - NOAA / Jean Meeus solar calculations (sunrise, sunset, solar noon, daylight & night length) with 2-pass iterative refinement and polar day/night handling.
  - Civil (`-c`), nautical (`-n`), astronomical (`-a`) twilight presets and custom solar elevation angles (`--angle`).
  - Observer height horizon dip (`-H, --height` supporting `m`, `k`/`km`, `ft`, `mi`) and `--no-refraction` for high-altitude / ionospheric D-layer sunrise.
  - Solstices and equinoxes (Meeus Ch. 27) reported automatically when within the calculated dates.
  - Lunar calculations (`-M, --moon`): illumination %, lunar quarter (`Q1`–`Q4`), moonrise, and moonset.
  - Maidenhead grid locator decoding & encoding (4, 6, or 8 characters) via `-g, --grid`.
  - Standard ±7.5° longitude timezone calculation, OS per-day DST (`--tz local`), standardized EU DST (`--eu-dst`, `sunriset_dst_eu()`), US/North American DST (`--us-dst`, `sunriset_dst_us()`), and manual DST (`--dst-start`, `--dst-end`, `--dst-offset`).
- **CLI, config, packaging & documentation:**
  - Custom argument parser with DMS coordinate support, optional space-separated `-m`/`-y`/`--watch` values, default config files (`~/.sunrisetrc`, `~/.config/sunriset/config`), and `SUNRISET_*` environment variables.
  - Output formats: aligned text `table` (with per-month headers), `csv`, and `json` (`-j, --json`), plus `-C, --columns`, `-s, --seconds`, and `--no-header`.
  - Single version & build metadata authority in `include/version.h`.
  - `Makefile` targets: `all`, `lib`, `static` (`STATIC=1`), `test`, `docs`, `install`, `uninstall`, `tarball`, `deb`, `clean`, versioned shared library `SONAME`, `sunriset.pc`, `man/sunriset.1`, shell completions (`bash`, `zsh`, `fish`), and `Doxyfile`.
  - 122-test unit & astronomical reference suite in `tests/test_lib.c`.

### Fixed
- Monotonic UTC scanning in `sunriset_moon_calc()` across DST transitions, integer overflow and `NaN`/`±Inf` validation, leading whitespace/signed compass rejection, degenerate DST handling, and `localtime_r()` seasonal formatting.

### Removed
- Legacy monolithic `main.c` and plain-text `README` / `PROJECT` files.
