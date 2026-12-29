# Sunriset v1.0.1 — Project Specification

Copyright (c) 2026 Täpp-Anders Sikvall `<anders@sikvall.se>`  
License: MIT (`SPDX-License-Identifier: MIT`)

---

## 1. Project Goals

The `sunriset` application calculates and displays tables of sunrise and sunset times—along with solar noon, azimuths, maximum elevation, daylight/night length, day-over-day daylight delta, twilight, lunar ephemeris, photography Golden/Blue Hour windows, live sky snapshots, dual-grid amateur radio greyline overlaps, and an ASCII/Unicode world terminator map—for any coordinates on Earth. Output times are given in local time by default unless `--utc` (`-u`) is specified, which outputs times in UTC instead.

When neither `--utc` nor `--tz` is given, the local time zone is calculated strictly from the longitude using standard 15-degree geographical zones: UTC+0 covers `[-7.5°, +7.5°)`, UTC+1 covers `[+7.5°, +22.5°)`, etc. (`tz_hours = floor((long + 7.5) / 15.0)`, clamped to `[-12, +12]`). Because political time zones and DST may differ, users can override this with `--utc` (`-u`), `--tz` (`-t`), `--eu-dst`, `--us-dst`, or manual `--dst-*` rules.

Calculations can also be performed for heights above Earth's surface—such as mountain peaks, aircraft, or ionospheric (D/E/F2-layer) sunrise and sunset—by specifying a height via `--height` (`-H`) or `--layer <d|e|f2>`, optionally combined with `--screening-height` (e.g. 30 km ozone screening layer) and `--no-refraction`. Bare numbers are interpreted in metres, with optional case-insensitive unit suffixes: `m`, `k`/`km`, `ft`, and `mi` (e.g. `80km`, `30000ft`).

A changelog is always updated with changes (`CHANGELOG.md`). Prior to a release, all changes from the current commit back to the previous release tag are detailed in a `RELEASE.md` file.

The file `include/version.h` is always the sole authority for the current version of the project.

---

## 2. Usage

### 2.1 Command-Line Usage

```sh
sunriset --lat 60.5 --long 17.6 [DATE OPTIONS] [OPTIONS]
sunriset --grid JP80tm [DATE OPTIONS] [OPTIONS]
sunriset [--config <file>] --config-create
sunriset [--config <file>] --query
sunriset [OPTIONS]   # when default location is set in config or SUNRISET_* env vars
```

If no date option is given, `sunriset` calculates for the current date (today, evaluated in the active output time zone).

### 2.2 Location & DX Options

Either `--lat` + `--long`/`--lon`, or `--grid` is required (unless provided by config file or environment variables):

| Option | Description |
| --- | --- |
| `--lat <deg>` | Latitude in decimal degrees (`-90.0` to `+90.0`, optional `N`/`S` suffix) or DMS (`60°30'00"N`, `60d30'00"N`, `60d30m00sN`, `60:30:00N`). Cannot combine a negative sign with a compass suffix. |
| `--long <deg>`, `--lon <deg>` | Longitude in decimal degrees (`-180.0` to `+180.0`, optional `E`/`W` suffix) or DMS. Cannot combine a negative sign with a compass suffix. |
| `-g, --grid <loc>` | Maidenhead grid locator (4, 6, or 8 characters, case-insensitive, e.g. `JP80`, `JP80tm`). Valid ranges: field `A–R`, square `0–9`, subsquare `A–X`, extended square `0–9`. Converted to the center lat/long of the grid cell. Mutually exclusive with `--lat`/`--long` on the CLI. |
| `--dx <grid\|lat,lon>` | Target DX location for great-circle distance (km/mi), short-path/long-path bearings, overlapping greyline windows, and DX path plotting on `--map`. |
| `--greyline-window <min>` | Half-width in minutes around sunrise/sunset for `--dx` greyline overlap detection (default: `30`, range `(0, 360]`). |

### 2.3 Date Selection Options

All date selection modes are mutually exclusive, except `--month` combined with `--year`. If none is given, today's date (in the active output time zone) is used.

| Option | Description |
| --- | --- |
| `-d, --date <date>` | Calculate for a single day. Recognized formats: `YYYY-MM-DD` (ISO 8601, preferred), `YYYYMMDD`, `YYMMDD`, `DD-MM-YY`, `MM/DD/YY`. |
| `--date-start <date>` | Start date for a custom range table (same formats as `--date`). If `--date-end` is omitted, defaults to today (requires `start <= today`). |
| `--date-end <date>` | End date for a custom range table (same formats as `--date`). Requires `--date-start` and must be `>= --date-start`. |
| `-m, --month [list]` | Calculate for every day of the given month(s). Accepts a single month or comma-separated list (e.g. `jan,feb,mar` or `1,6,12`) using `1–12`, `01–12`, or case-insensitive 3-letter names (`JAN`..`DEC`). Duplicate months are rejected. If omitted, uses the current month. Uses the current year unless `--year` is also specified. |
| `-y, --year [year]` | Calculate for the entire year (or set the year when combined with `--month`). Accepts `YYYY` or `YY`; if omitted, uses the current year. |

### 2.4 Time Zone & DST Options

| Option | Description |
| --- | --- |
| `-u, --utc` | Display times in UTC instead of local time. Mutually exclusive with `--tz`. |
| `-t, --tz <offset>` | Override the longitude-derived time zone with an explicit UTC offset, or `local` for the system time zone. Offset formats: `[±]HH:MM`, `[±]HHMM`, or `[±]HH` (e.g. `02:30`, `+02:30`, `+2`, `-11:00`). Range: `-12:00` to `+14:00`. With `local`, DST is evaluated per day via `localtime_r`. |
| `--eu-dst` | Apply standardized European Union DST (last Sunday of March to last Sunday of October at `01:00 UTC`, `+01:00` shift) evaluated per year. Mutually exclusive with `--utc`, `--tz local`, and `--dst-*`. |
| `--us-dst` | Apply standardized US/North American DST (2nd Sunday of March at `02:00` standard time to 1st Sunday of November at `02:00` DST wall time, `+01:00` shift) evaluated per year. Mutually exclusive with `--utc`, `--tz local`, and `--dst-*`. |
| `--dst-start <dt>` | Date and time when DST begins (clocks spring forward). Expressed in base standard time; format: `YYYY-MM-DDTHH:MM` or `"YYYY-MM-DD HH:MM"` (optional `:SS`). Must be paired with `--dst-end`. |
| `--dst-end <dt>` | Date and time when DST ends (clocks fall back to standard time). Expressed in active DST wall-clock time; same format as `--dst-start`. Must be paired with `--dst-start`. |
| `--dst-offset <off>` | DST shift amount (default: `+01:00`). Accepts `[+]HH:MM` or `[+]HH` (e.g. `00:30`, `01:00`, `1`). Valid range: `00:01` to `02:00`. Requires `--dst-start` and `--dst-end`. |

### 2.5 Solar, Lunar, Ionospheric & Height Options

| Option | Description |
| --- | --- |
| `-H, --height <val>` | Height above sea level / horizon for horizon dip calculation. Default unit is metres (`m`); also accepts `k`, `km`, `ft`, `mi` (case-insensitive). Must be `>= 0`. |
| `--screening-height <val>` | Tangent screening altitude (same units as `--height`, must be `<= --height`), e.g. `30km` ozone layer for UV D-layer sunrise. |
| `--layer <d\|e\|f2>` | Ionospheric layer preset: `d` (`80km`), `e` (`110km`), or `f2` (`300km`), automatically enabling `--no-refraction`. |
| `-c, --civil` | Civil twilight (`-6.0°`, zenith `96.0°`). |
| `-n, --nautical` | Nautical twilight (`-12.0°`, zenith `102.0°`). |
| `-a, --astronomical` | Astronomical twilight (`-18.0°`, zenith `108.0°`). |
| `--twilight <type>` | Alternative selector: `official` (default, `-0.833°`), `civil`, `nautical`, `astronomical`. |
| `--angle <deg>` | Custom solar elevation/depression angle (`-89.9°` to `+89.9°`). When combined with `--height`: `zenith = (90.0 - angle) + dip`. |
| `--no-refraction` | Omit the 34' atmospheric refraction correction for official sunrise/sunset (`90.267° + dip` for pure geometric upper-limb sunrise). Rejected with twilight presets or `--angle`. |
| `-M, --moon` | Include Moon illumination %, lunar quarter (`Q1`–`Q4`), moonrise, moonset, and exact timestamps for major Moon phases within the queried range. |
| `--moon-icons` | Display UTF-8 Moon phase glyphs (`🌑`–`🌘`) in table/snapshot output (implies `-M`). |

> **Note:** `-c`, `-n`, `-a`, `--twilight`, and `--angle` are mutually exclusive. Combining `--height` or `--screening-height` with twilight presets is rejected with an error.

### 2.6 Special Modes

| Option | Description |
| --- | --- |
| `--now` | Instantaneous sky snapshot: Sun and Moon azimuth & elevation, current sky state (Daylight / Civil / Nautical / Astronomical Twilight / Night), countdown to next solar event, and daylight delta vs. yesterday. Supports table and JSON (`-j`). |
| `--at <HH:MM[:SS]>` | Evaluate `--now` sky snapshot (default) or `--map` at a specific local wall-clock time on the target date. |
| `--photo` | Photography light windows: Morning Blue Hour (`-6°`..`-4°`), Morning Golden Hour (`-4°`..`+6°`), Solar Noon, Evening Golden Hour (`+6°`..`-4°`), and Evening Blue Hour (`-4°`..`-6°`). Supports table and JSON (`-j`). |
| `--map` | Render a high-resolution 76×36 (18-row Unicode half-block) world greyline & solar terminator map with rounded borders, lat/lon scale, 5-level ANSI 256-color twilight shading, subsolar (`☉`), sublunar (`☾`), observer QTH (`★`), and optional `--dx` target (`◆`) with great-circle path (`·`). Uses ANSI color when stdout is a TTY (force with `--color` or `FORCE_COLOR=1`; disable with `--no-color`). Can be combined with `--now` for a combined live dashboard. |
| `--watch [min]` | Continuously clear and refresh output every `<min>` minutes (default: `watch_interval` from config or `1` minute; accepts fractional minutes such as `0.5`, range `(0, 1440]`). Hides the terminal cursor while active and exits cleanly on `SIGINT`/`SIGTERM`. |

### 2.7 Output & General Options

| Option | Description |
| --- | --- |
| `-f, --format <fmt>` | Output format: `table` (default), `csv`, `json`. |
| `-j, --json` | Output in JSON format (shorthand for `--format json`; mutually exclusive with `-f`). |
| `-C, --columns <list>` | Comma-separated columns in output order (case-insensitive): `date`, `sunrise` (`dawn`), `sunset` (`dusk`), `noon`, `daylight`, `night`, `sunrise_az` (`dawn_az`), `sunset_az` (`dusk_az`), `noon_el` (`max_el`), `delta`, `bar`, `moonrise`, `moonset`, `moon`, `status`. Prefix with `+` or `-` to add/remove columns relative to the existing set (either once in front of the list such as `+bar,delta` / `-daylight,night`, or per column such as `+bar,-night`); without `+`/`-`, replaces the column list. Defaults: `date,sunrise,sunset,daylight,night` (table) and `date,sunrise,sunset,daylight,night,status` (csv/json), plus `moonrise,moonset,moon` when `-M`/`--moon` is active. |
| `-s, --seconds` | Include seconds in output times and durations (`HH:MM:SS`). |
| `--no-header` | Suppress metadata header, monthly banners/headers, solstice/equinox & Moon phase footers, and CSV header row (no-op for JSON). |
| `--color` | Force ANSI terminal colors (useful with `watch -c` or pipes). |
| `--no-color` | Disable ANSI terminal colors (e.g. on `--map`). |
| `--config <file>` | Load configuration defaults exclusively from `<file>` instead of `~/.sunrisetrc` and `~/.config/sunriset/config` (exits with error if unreadable). With `--config-create`, writes the starter file to `<file>`; with `--query`, dumps the CLI parameters reproducing `<file>`. |
| `--config-create` | Generate a richly commented starter configuration file at `$XDG_CONFIG_HOME/sunriset/config` (or `~/.config/sunriset/config`, or `--config <file>`), creating parent directories automatically. Refuses to overwrite an existing file. |
| `--query` | Dump the exact command-line parameters needed to reproduce the settings in the active configuration file(s) (or in `--config <file>`) and exit. |
| `-h, --help` | Display usage information and exit. |
| `-v, --version` | Display version, build date/time, copyright, and license, then exit. |

### 2.8 Configuration Files & Environment Variables

Defaults are loaded in ascending priority (CLI arguments always win):
1. `~/.sunrisetrc` (skipped when `--config <file>` is given)
2. `$XDG_CONFIG_HOME/sunriset/config` (fallback: `~/.config/sunriset/config`), or `<file>` when `--config <file>` is given
3. Environment variables: `SUNRISET_GRID`, `SUNRISET_LAT`, `SUNRISET_LONG` / `SUNRISET_LON`, `SUNRISET_TZ`, `SUNRISET_DST` (`eu` | `us` | `none`), `SUNRISET_HEIGHT`, `SUNRISET_FORMAT`, `SUNRISET_COLUMNS`
4. Command-line options

Config files use `key = value` lines; blank lines and `#`/`;` comments (full-line or inline outside quotes) are ignored, values may be single- or double-quoted, and booleans accept `true`/`false`, `yes`/`no`, `on`/`off`, or `1`/`0`. Supported keys:
- `grid`, `lat`, `long` (`lon`), `tz` (`local` | `utc` | `[±]HH[:MM]`), `dst` (`eu` | `us` | `none`)
- `format` (`table` | `csv` | `json`), `columns`, `moon`, `moon_icons`, `seconds`, `color` (`auto` | `always` | `never`), `no_header`
- `twilight` (`official` | `civil` | `nautical` | `astronomical`), `angle`, `height`, `screening_height`, `layer` (`d` | `e` | `f2`), `no_refraction`
- `greyline_window`, `watch_interval`

See `man sunriset` (`man/sunriset.1`) for ready-to-use profile examples (home QTH, amateur radio DX/contest, ionospheric D-layer, astrophotography, and headless scripting).

---

## 3. Technical Specification & Edge Cases

### 3.1 Astronomical Models & Height Dip

- **Solar algorithm:** NOAA / Jean Meeus solar position algorithm in pure C11 (`<math.h>` only), accurate to ~1 minute for years `1900–2100` (valid Gregorian range: `1583–9999`), with 2-pass iterative refinement at sunrise and sunset instants, plus exact spherical azimuth (`sunrise_az_deg`, `sunset_az_deg`) and solar noon elevation (`noon_el_deg`).
- **Instantaneous sky position:** `sunriset_solar_position()` and `sunriset_moon_position()` compute horizontal azimuth/elevation, declination, and subsolar/sublunar coordinates for any UTC epoch.
- **Official sunrise/sunset zenith:** `90.833°` (`34'` atmospheric refraction + `16'` solar semi-diameter).
- **Horizon dip & screening altitude:** For height $h > 0$ and optional tangent screening height $h_s \in [0, h]$ above Earth mean radius $R = 6371.0\text{ km}$, $\text{dip} = \arccos((R + h_s) / (R + h))$. Default official sunrise/sunset uses `90.833° + dip`; `--no-refraction` uses `90.267° + dip`. If `zenith >= 180.0°`, the sun is treated as always up.
- **Solstices & equinoxes:** Computed via Meeus Ch. 27 (Tables 27.B & 27.C). Any seasonal event whose local date falls on a calculated day is displayed in the table summary footer or JSON `"seasons"` array.
- **Lunar calculations (`-M, --moon`):** Meeus lunar ephemeris for illumination %, lunar quarter (`Q1`–`Q4`), independent moonrise/moonset, and bisection-refined exact major Moon phase instants (New, First Quarter, Full, Last Quarter) displayed in the table footer or JSON `"moon_phases"` array.
- **Geodesics & greyline overlaps:** Haversine great-circle distance and spherical initial bearings (`sunriset_geodesic()`), plus cross-timezone sunrise/sunset greyline band intersection (`sunriset_greyline_overlap()`).

### 3.2 Time Zones & DST

- **Default local time zone:** `tz_hours = floor((long + 7.5) / 15.0)` (`[-12, +12]`).
- **Standardized EU DST (`--eu-dst` / `sunriset_dst_eu()`):** Last Sunday of March to last Sunday of October at `01:00 UTC` (`+01:00`).
- **Standardized US DST (`--us-dst` / `sunriset_dst_us()`):** 2nd Sunday of March at `02:00` local standard time to 1st Sunday of November at `02:00` local DST time (`+01:00`).
- **Manual DST (`--dst-start` / `--dst-end`):** Supports both Northern Hemisphere (`dst_start < dst_end`) and single-year Southern Hemisphere (`dst_end < dst_start`) windows.
- **DST-safe durations:** Daylight is computed from the true UTC time difference (`sunset_utc - sunrise_utc`).

### 3.3 Rounding & Output Format

- **Rounding consistency:** Daylight is rounded to the nearest minute (or second with `-s`), and `Night = 24:00 - Daylight` (`24:00:00 - Daylight`) so `Daylight + Night == 24h`.
- **Daylight timeline bar (`bar`):** 24-character Unicode timeline (`░` night, `▒` civil twilight, `█` daylight, `│` solar noon) with UTF-8 display-width-aware column padding.
- **Polar day / polar night:** Table shows `--:--` with status note; CSV uses empty string `""`; JSON uses `null`.
- **Day boundary crossings:** Events on the previous or next calendar day are marked with `-1d` / `+1d`.
- **Streams & exit codes:** Output to `stdout`, errors to `stderr`; exit `0` on success, non-zero on error.

### 3.4 Coding Standard, Versioning & Build

- **Language:** C11 (`-std=c11`). Core library (`libsunriset`) is pure ISO C11 + `<math.h>` (`-lm`); CLI POSIX glue (`localtime_r`, `isatty`) compiles with `-D_POSIX_C_SOURCE=200809L`. Zero third-party dependencies.
- **Coding style:** Linux kernel coding style with Doxygen comments on all files and functions. Clean build with `-Wall -Wextra -Wpedantic`.
- **Single version authority:** `include/version.h` defines version, build date/time, author, copyright, and license; `Makefile` extracts `VERSION` and `SOVERSION` from `include/version.h`.
- **Shared library SONAME:** `libsunriset.so.<VERSION>` built with `-Wl,-soname,libsunriset.so.<MAJOR>` and symlinks `libsunriset.so.<MAJOR>` and `libsunriset.so`.
- **Build targets:** `all`, `lib`, `static` (or `STATIC=1`), `test`, `docs`, `install`, `uninstall`, `tarball`, `deb`, `clean`, supporting `PREFIX` (default `/usr/local`), `DESTDIR`, `sunriset.pc`, `man/sunriset.1`, and `bash`/`zsh`/`fish` completions.

### 3.5 Project Layout

```text
include/sunriset.h         Public library API
include/version.h          Sole authority for version & build metadata
src/solar.c                NOAA/Meeus solar, position, greyline, solstice & equinox math
src/moon.c                 Meeus lunar illumination, quarter, phases, position, rise & set
src/grid.c                 Maidenhead grid locator & great-circle geodesic math
src/timeutil.c             Dates, Julian days, timezones, manual / EU / US DST
src/cli.h                  Internal CLI declarations
src/config.c               Config loader (--config, --config-create, --query, XDG, ~/.sunrisetrc, SUNRISET_*)
src/cli.c                  Custom CLI argument parser (with DMS) & validation
src/format.c               Table, CSV, JSON, snapshot, photo & DX formatters
src/map.c                  76x36 Unicode half-block world greyline & terminator map
src/main.c                 CLI entry point (links libsunriset.a)
tests/test_lib.c           Unit & NOAA/USNO reference tests (122 assertions)
man/sunriset.1             Unix manual page
completions/sunriset.bash  Bash shell completion
completions/_sunriset      Zsh shell completion
completions/sunriset.fish  Fish shell completion
Doxyfile                   Doxygen API documentation configuration
Makefile                   Build, test, docs, install, tarball, and deb targets
LICENSE                    MIT License
README.md                  Project overview & quick start
PROJECT.md                 Full project specification
LIBREADME.md               libsunriset developer documentation
CHANGELOG.md               Release history & changelog
```
