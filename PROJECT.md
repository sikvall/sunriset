# Sunriset v1.0.0 — Project Specification

Copyright (c) 2026 Täpp-Anders Sikvall `<anders@sikvall.se>`  
License: MIT (`SPDX-License-Identifier: MIT`)

---

## 1. Project Goals

The `sunriset` application calculates and displays tables of sunrise and sunset times—along with daylight and night length—for given coordinates on Earth. Output times are given in local time by default unless `--utc` (`-u`) is specified, which outputs times in UTC instead.

When neither `--utc` nor `--tz` is given, the local time zone is calculated strictly from the longitude using standard 15-degree geographical zones: UTC+0 covers `[-7.5°, +7.5°)`, UTC+1 covers `[+7.5°, +22.5°)`, etc. (`tz_hours = floor((long + 7.5) / 15.0)`, clamped to `[-12, +12]`). Because political time zones and DST may differ, users can override this with `--utc` (`-u`) or `--tz` (`-t`).

Calculations can also be performed for heights above Earth's surface—such as mountain peaks, aircraft, or ionospheric (D-layer) sunrise and sunset—by specifying a height via `--height` (`-H`). Bare numbers are interpreted in metres, with optional case-insensitive unit suffixes: `m`, `k`/`km`, `ft`, and `mi` (e.g. `80km`, `30000ft`).

A changelog will always be updated with the changes. Prior to a
release all changes from the current back to the previous release
tag will be detailed in a RELEASE.md file.

---

## 2. Usage

### 2.1 Command-Line Usage

```sh
sunriset --lat 60.5 --long 17.6 [DATE OPTIONS] [OPTIONS]
sunriset --grid JP80tm [DATE OPTIONS] [OPTIONS]
```

If no date option is given, `sunriset` calculates sunrise and sunset for the current date (today, evaluated in the active output time zone).

### 2.2 Location Options

Either `--lat` + `--long`/`--lon`, or `--grid` is required:

| Option | Description |
| --- | --- |
| `--lat <deg>` | Latitude in decimal degrees (`-90.0` to `+90.0`, positive = North, negative = South; optional `N`/`S` suffix, e.g. `60.5`, `-33.86`, `60.5N`). Cannot combine a negative sign with a compass suffix (e.g. `-60.5S` is invalid). |
| `--long <deg>`, `--lon <deg>` | Longitude in decimal degrees (`-180.0` to `+180.0`, positive = East, negative = West; optional `E`/`W` suffix, e.g. `17.6`, `-122.42`, `17.6E`). Cannot combine a negative sign with a compass suffix. |
| `-g, --grid <loc>` | Maidenhead grid locator (4, 6, or 8 characters, case-insensitive, e.g. `JP80`, `JP80tm`). Valid ranges: field `A–R`, square `0–9`, subsquare `A–X`, extended square `0–9`. Converted to the center lat/long of the grid cell. Mutually exclusive with `--lat`/`--long`. |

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
| `--eu-dst` | Apply standardized European Union DST (last Sunday of March to last Sunday of October at `01:00 UTC`, `+01:00` shift) at the appropriate local times for the active base timezone. Evaluated per year for multi-year ranges. Mutually exclusive with `--utc`, `--tz local`, and `--dst-*`. |
| `--dst-start <dt>` | Date and time when DST begins (clocks spring forward). Expressed in base standard time; format: `YYYY-MM-DDTHH:MM` or `"YYYY-MM-DD HH:MM"` (optional `:SS`). Must be paired with `--dst-end`. |
| `--dst-end <dt>` | Date and time when DST ends (clocks fall back to standard time). Expressed in active DST wall-clock time; same format as `--dst-start`. Must be paired with `--dst-start`. |
| `--dst-offset <off>` | DST shift amount (default: `+01:00`). Accepts `[+]HH:MM` or `[+]HH` (e.g. `00:30`, `01:00`, `1`). Valid range: `00:01` to `02:00`. Requires `--dst-start` and `--dst-end`. |

> **Note:** `--eu-dst` and `--dst-start` / `--dst-end` cannot be combined with `--utc` or `--tz local`, and `--eu-dst` cannot be combined with `--dst-start` / `--dst-end` / `--dst-offset`.

### 2.5 Solar, Lunar & Height Options

| Option | Description |
| --- | --- |
| `-H, --height <val>` | Height above sea level / horizon for horizon dip calculation. Default unit is metres (`m`); also accepts `k`, `km`, `ft`, `mi` (case-insensitive). Must be `>= 0`. (`-h` is reserved for `--help`.) |
| `-c, --civil` | Civil twilight (`-6.0°`, zenith `96.0°`). |
| `-n, --nautical` | Nautical twilight (`-12.0°`, zenith `102.0°`). |
| `-a, --astronomical` | Astronomical twilight (`-18.0°`, zenith `108.0°`). |
| `--twilight <type>` | Alternative selector: `official` (default, `-0.833°`), `civil`, `nautical`, `astronomical`. |
| `--angle <deg>` | Custom solar elevation/depression angle (`-89.9°` to `+89.9°`). When combined with `--height`: `zenith = (90.0 - angle) + dip`. |
| `--no-refraction` | Omit the 34' atmospheric refraction correction for official sunrise/sunset (`90.267° + dip` for pure geometric upper-limb sunrise, useful for ionospheric UV). Rejected with `-c`, `-n`, `-a`, `--twilight` (other than `official`), or `--angle`. |
| `-M, --moon` | Include Moon illumination %, lunar quarter (`Q1`–`Q4`), moonrise, and moonset times. (`-m` is reserved for `--month`.) |

> **Note:** `-c`, `-n`, `-a`, `--twilight`, and `--angle` are mutually exclusive. Combining `--height` with `-c`, `-n`, `-a`, or `--twilight` (other than `official`) is rejected with an error, since twilight is defined relative to the sea-level horizon.

### 2.6 Output & General Options

| Option | Description |
| --- | --- |
| `-f, --format <fmt>` | Output format: `table` (default), `csv`, `json`. |
| `-j, --json` | Output in JSON format (shorthand for `--format json`; mutually exclusive with `-f`). |
| `-C, --columns <list>` | Comma-separated list of columns in output order (case-insensitive): `date`, `sunrise` (alias `dawn`), `sunset` (alias `dusk`), `noon`, `daylight`, `night`, `moonrise`, `moonset`, `moon`, `status`. Defaults: `date,sunrise,sunset,daylight,night` (table) and `date,sunrise,sunset,daylight,night,status` (csv/json), plus `moonrise,moonset,moon` when `-M`/`--moon` is active. Unknown or duplicate columns are rejected. |
| `-s, --seconds` | Include seconds in output times and durations (`HH:MM:SS`). |
| `--no-header` | Suppress metadata header, monthly banners/headers, solstice/equinox footer, and CSV header row (no-op for JSON). |
| `-h, --help` | Display usage information and exit. |
| `-v, --version` | Display version, build date/time, copyright, and license, then exit. |

---

## 3. Technical Specification & Edge Cases

### 3.1 Astronomical Models & Height Dip

- **Solar algorithm:** NOAA / Jean Meeus solar position algorithm in pure C11 (`<math.h>` only), accurate to ~1 minute for years `1900–2100` (valid Gregorian range: `1583–9999`), with 2-pass iterative refinement at sunrise and sunset instants.
- **Solar-noon centering:** Each calendar date evaluates the solar day centered on that date's local solar noon so events near midnight are never dropped or duplicated.
- **Official sunrise/sunset zenith:** `90.833°` (`34'` atmospheric refraction + `16'` solar semi-diameter).
- **Horizon dip:** For height $h > 0$ above Earth mean radius $R = 6371.0\text{ km}$, $\text{dip} = \arccos(R / (R + h))$. Default official sunrise/sunset uses `90.833° + dip`; `--no-refraction` uses `90.267° + dip`. If `zenith >= 180.0°`, the sun is treated as always up.
- **Solstices & equinoxes:** Computed via Meeus Ch. 27 (Tables 27.B & 27.C). Any seasonal event whose local date falls on a calculated day is displayed in the table summary footer or JSON `"seasons"` array.
- **Lunar calculations (`-M, --moon`):** Meeus lunar ephemeris for illumination %, lunar quarter (`Q1`–`Q4`), and independent moonrise/moonset (accounting for lunar parallax, refraction, and `--height` dip).

### 3.2 Time Zones & Manual DST

- **Default local time zone:** `tz_hours = floor((long + 7.5) / 15.0)` (`[-12, +12]`).
- **Evaluation timezone:** "Today" and requested dates are evaluated in the active output time zone.
- **Standardized EU DST (`--eu-dst` / `sunriset_dst_eu()`):**
  - Begins on the last Sunday of March at `01:00 UTC` and ends on the last Sunday of October at `01:00 UTC` with a `+01:00` shift (`01:00`/`02:00` in WET, `02:00`/`03:00` in CET, `03:00`/`04:00` in EET).
  - Computed per year so multi-year ranges automatically apply each year's exact transition dates.
- **Manual DST (`--dst-start` / `--dst-end`):**
  - `--dst-start` is in base standard time; `--dst-end` is in active DST wall-clock time (`dst_end_utc = dst_end - base_tz - dst_offset`).
  - Northern Hemisphere (`dst_start < dst_end`): active for `[dst_start_utc, dst_end_utc)`.
  - Southern Hemisphere (`dst_end < dst_start`, single year): active for `t < dst_end_utc || t >= dst_start_utc` (multi-year ranges with `dst_end < dst_start` are rejected).
  - `dst_start_utc == dst_end_utc` is rejected.
  - Each event (sunrise, sunset, moonrise, moonset) is checked individually against the DST window.
- **DST-safe durations:** Daylight is computed from the true UTC time difference (`sunset_utc - sunrise_utc`), so DST transitions never skew daylight or night length.

### 3.3 CLI Parsing & Input Validation

- Custom argument parser so space-separated optional values (`--month JAN`, `--year 2026`) and negative numbers (`--lat -33.86`, `--tz -11:00`, `--angle -6`) parse cleanly.
- Two-digit year century pivot: `00–69 -> 2000–2069`, `70–99 -> 1970–1999`, with full Gregorian leap-year validation.
- Bounds: `lat ∈ [-90, 90]`, `long ∈ [-180, 180]`, `height >= 0`, `angle ∈ [-89.9, 89.9]`, `tz ∈ [-12:00, +14:00]`, `dst_offset ∈ [00:01, 02:00]`, `year ∈ [1583, 9999]`, `--date-end >= --date-start`.

### 3.4 Rounding & Output Format

- **Rounding consistency:** Daylight is rounded to the nearest minute (or second with `-s`), and `Night = 24:00 - Daylight` (`24:00:00 - Daylight`) so `Daylight + Night == 24h`.
- **Polar day / polar night:**
  - Table: `--:--` (or `--:--:--`) with status note (`Polar day` / `Polar night`), `Daylight = 24:00 / 00:00`, `Night = 00:00 / 24:00`.
  - CSV: empty string `""` for missing times, `status = normal | polar_day | polar_night`.
  - JSON: `null` for missing times, `"status": "normal" | "polar_day" | "polar_night"`.
- **Day boundary crossings:** Events falling on the previous or next calendar day are marked with `-1d` / `+1d` (e.g. `00:15+1d`).
- **Multi-month tables:** Print a fresh `Month YYYY` banner and column header at the start of each month (suppressed by `--no-header`).
- **Streams & exit codes:** Output to `stdout`, errors to `stderr`; exit `0` on success, non-zero on error.

### 3.5 Coding Standard, Versioning & Build

- **Language:** C11 (`-std=c11`). Core library (`libsunriset`) is pure ISO C11 + `<math.h>` (`-lm`); CLI OS-time glue (`localtime_r`) compiles with `-D_POSIX_C_SOURCE=200809L`. Zero third-party dependencies.
- **Coding style:** Linux kernel coding style (tabs, 8-column tab stops, K&R braces with function opening brace on a new line, `snake_case`, 80-column formatting) with Doxygen comments on all files and functions.
- **Warnings:** Clean build with `-Wall -Wextra -Wpedantic`.
- **Single version authority:** `include/version.h` defines version, build date/time, author, copyright, and license (shared by both library and CLI); `Makefile` extracts `VERSION` from `include/version.h`.
- **Build targets:** `all`, `lib`, `static` (or `STATIC=1`, also compatible with `CC=musl-gcc`), `test`, `install`, `uninstall`, `tarball`, `deb`, `clean`, supporting `PREFIX` (default `/usr/local`), `DESTDIR`, and `sunriset.pc`.

### 3.6 Library (`libsunriset`) & Project Layout

See [LIBREADME.md](LIBREADME.md) for user-facing library documentation.

```text
include/sunriset.h    Public library API
include/version.h     Sole authority for version & build metadata
src/solar.c           NOAA/Meeus solar, solstice & equinox math
src/moon.c            Meeus lunar illumination, quarter, moonrise & moonset
src/grid.c            Maidenhead grid locator decoding & encoding
src/timeutil.c        Dates, Julian days, timezones, manual DST
src/cli.h             Internal CLI declarations
src/cli.c             Custom CLI argument parser & validation
src/format.c          Table, CSV, and JSON formatters
src/main.c            CLI entry point (links libsunriset.a)
tests/test_lib.c      Unit & NOAA/USNO reference tests
Makefile              Build, test, install, tarball, and deb targets
LICENSE               MIT License
README.md             Project overview & quick start
PROJECT.md            Full project specification
LIBREADME.md          libsunriset developer documentation
CHANGELOG.md          Release history & changelog
```

### 3.7 Future / Nice-to-Have Ideas

- DMS coordinate input format (e.g. `60d30'00"N, 17d36'00"E`).
- Environment variables or config file (`~/.sunrisetrc`) for default location and timezone.
- Optional sunrise/sunset azimuth columns.
- Optional `--screening-height` for specialized ionospheric UV/X-ray D-layer ozone-layer modeling.
