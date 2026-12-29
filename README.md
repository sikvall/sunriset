# Sunriset

A fast, zero-dependency C11 command-line tool and reusable library (`libsunriset`) for calculating solar sunrise, sunset, solar noon, twilight, solstices/equinoxes, lunar illumination/quarter/phases/moonrise/moonset, photography light windows, amateur-radio greyline DX paths, live sky snapshots, and an ASCII/Unicode world terminator map anywhere on Earth.

## Features

- **Solar calculations (NOAA / Jean Meeus):** Official sunrise/sunset, solar noon (and max elevation), sunrise/sunset compass azimuths, daylight & night length, day-over-day daylight delta, plus civil (`-c`), nautical (`-n`), astronomical (`-a`) twilight, and custom solar elevation angles (`--angle`).
- **Ionospheric & observer height dip (`-H`, `--layer`, `--screening-height`):** Supports metres (`m`), kilometres (`k`/`km`), feet (`ft`), and miles (`mi`), ionospheric shortcuts (`--layer d|e|f2`), tangent screening altitude (`--screening-height`, e.g. `30km` ozone layer), and `--no-refraction`.
- **Maidenhead grids & DMS coordinates (`-g`, `--lat`/`--long`):** Accepts 4-, 6-, or 8-character Maidenhead locators (e.g. `JP80tm`), decimal degrees with optional `N`/`S`/`E`/`W`, or DMS (`60°30'00"N` / `60d30'00"N`).
- **Dual-grid DX greyline & geodesics (`--dx`):** Computes great-circle distance (km/mi), short-path & long-path bearings, and overlapping sunrise/sunset greyline propagation windows (`--greyline-window`).
- **World greyline & terminator map (`--map`):** Pure C11 high-resolution 76×36 (18-row Unicode half-block) terminal world map with 5-level ANSI 256-color twilight shading (`--color` / `--no-color`), rounded borders, lat/lon scale, subsolar (`☉`), sublunar (`☾`), your QTH (`★`), and optional DX path (`◆` / `·`).
- **Instant sky snapshot & live watch (`--now`, `--at`, `--watch`):** Live Sun and Moon azimuth/elevation, sky state, countdown to the next solar event, daylight delta vs. yesterday, and built-in `--watch [min]` continuous terminal refresh (combinable with `--map` for a live dashboard).
- **Photography light windows (`--photo`):** Morning and evening Blue Hour (`-6°` to `-4°`) and Golden Hour (`-4°` to `+6°`) schedules.
- **Lunar data (`-M`, `--moon-icons`):** Illumination %, lunar quarter (`Q1`–`Q4`), optional Unicode Moon glyphs (`🌑`–`🌘`), moonrise, moonset, and exact timestamps for major Moon phases (New, First Quarter, Full, Last Quarter) within the queried range.
- **Flexible date ranges & config profiles:** Today (default), single day (`-d`), custom range (`--date-start`/`--date-end`), month(s) (`-m jan,feb,mar`), or full year (`-y`). Generate a commented starter config with `--config-create`, switch profiles with `--config <file>`, inspect the effective config as CLI flags with `--query`, or use `~/.config/sunriset/config`, `~/.sunrisetrc`, and `SUNRISET_*` environment variables.
- **Timezones & DST:** Longitude-derived ±7.5° local zones by default, `--utc`, explicit `--tz [±]HH[:MM]`, OS timezone with per-day DST (`--tz local`), standardized EU DST (`--eu-dst`), US/North American DST (`--us-dst`), or manual `--dst-start` / `--dst-end` / `--dst-offset`.
- **Output formats & visual timeline:** Aligned text tables (with per-month headers and a 24-hour Unicode daylight/twilight `bar` column), CSV (`-f csv`), JSON (`-j` / `--json`), selectable columns (`-C, --columns`, including `+col`/`-col` incremental add/remove modifiers), seconds precision (`-s`), and `--no-header`.
- **Reusable C11 library (`libsunriset`):** Versioned shared library (`libsunriset.so.1`), static library (`libsunriset.a`), `pkg-config` (`sunriset.pc`), man page (`sunriset.1`), and shell completions (`bash`, `zsh`, `fish`). See [LIBREADME.md](LIBREADME.md).

## Building & Installing

```sh
make            # builds libsunriset.a, libsunriset.so.<version> (+ symlinks), sunriset, sunriset.pc
make static     # builds a statically linked sunriset binary (or: make STATIC=1)
make test       # runs the 122-test unit & astronomical reference suite
make docs       # generates HTML API documentation via Doxygen into docs/html/
sudo make install
```

For a smaller, glibc-free static binary, build with musl if installed:

```sh
make clean && make static CC=musl-gcc
```

Packaging targets:

```sh
make tarball    # creates sunriset-<version>.tar.gz
make deb        # creates sunriset_<version>_<arch>.deb (includes man page & completions)
```

## Examples & Recipes

### Live Sky & Daily Dashboard

```sh
# Instant live sky snapshot (Sun/Moon az/el, countdown, daylight delta)
sunriset --grid JP80tm --now --moon-icons

# Live auto-refreshing sky & greyline dashboard (updates every 1 min by default, or pass minutes)
sunriset -g JP80tm --now --map --moon-icons --watch
sunriset -g JP80tm --dx PM95vq --map --watch 5

# Generate a richly commented starter config file and edit it once
sunriset --config-create
$EDITOR ~/.config/sunriset/config
sunriset --now

# Or keep separate profiles (e.g. home, portable, contest) and switch with --config
sunriset --config ~/.config/sunriset/portable.conf --config-create
sunriset --config ~/.config/sunriset/portable.conf --now --map

# Dump the exact CLI flags reproducing your active config file (or a specific profile)
sunriset --query
sunriset --config ~/.config/sunriset/portable.conf --query
```

### Visual Daylight Curves, Seasons & Polar Extremes

```sh
# Watch the daylight bar breathe across an entire year (with noon elevation & daily delta)
sunriset -g JP80tm --year 2026 --eu-dst -C date,sunrise,sunset,noon_el,delta,bar

# Or incrementally add/remove columns relative to your default or configured set
sunriset -g JP80tm --month jun -C +noon_el,delta,bar
sunriset -g JP80tm --month jun -C -night,+bar

# June solstice week with compass azimuths, 24h bar, Moon icons & major Moon phases
sunriset -g JP80tm --date-start 2026-06-19 --date-end 2026-06-22 -M --moon-icons \
         -C date,sunrise,sunset,sunrise_az,sunset_az,noon_el,delta,bar,moon

# Midnight Sun & Polar Night in Tromsø (69.65°N) across June and December
sunriset --lat 69.65N --long 18.96E --month jun,dec --year 2026 --eu-dst -C date,sunrise,sunset,noon_el,bar,status
```

### Amateur Radio, DX Greyline & Ionospheric Propagation

```sh
# World greyline & terminator map with Stockholm -> Tokyo great-circle DX path
sunriset -g JP80tm --dx PM95vq --map

# Preview the world greyline at a specific future date and time (e.g. contest start)
sunriset -g JP80tm --dx FN30as --map -d 2026-10-24 --at 06:00 --utc

# Find overlapping greyline windows, distance & SP/LP bearings for low-band DX (160m/80m/40m)
sunriset -g JP80tm --dx PM95vq -d 2026-03-20 --greyline-window 45

# Compare surface vs. ionospheric D-layer (80 km, 30 km ozone screening) vs. F2-layer (300 km)
sunriset -g JP80tm -d 2026-12-21
sunriset -g JP80tm -d 2026-12-21 --layer d --screening-height 30km
sunriset -g JP80tm -d 2026-12-21 --layer f2

# Mountain summit or cruising airliner (35,000 ft) sunrise/sunset using DMS coordinates
sunriset --lat "60°30'00\"N" --long "17°36'00\"E" --height 35000ft
```

### Photography & Stargazing

```sh
# Morning & evening Blue Hour and Golden Hour schedule for a week
sunriset -g JP80tm --photo --date-start 2026-06-15 --date-end 2026-06-21 --eu-dst

# True dark-sky window (astronomical twilight, -18°) + Moon illumination for astrophotography
sunriset -g JP80tm -a -M --moon-icons --month sep --year 2026 --eu-dst
```

### Scripting, Status Bars, CSV & JSON Pipelines

```sh
# Status-bar one-liner (tmux / waybar / polybar) using JSON + jq
sunriset -g JP80tm --now -j | jq -r '"\(.sky_state) | Sun \(.sun.elevation_deg)° | Next: \(.next_event.name // "none")"'

# Export a full year to CSV for spreadsheets or plotting
sunriset -g JP80tm --year 2026 --eu-dst -f csv -C date,sunrise,noon,sunset,daylight,noon_el,delta > 2026_solar.csv

# Multiple months with standardized EU or US DST in JSON format
sunriset --lat 60.5 --long 17.6 --month mar,jun,dec --year 2026 --eu-dst -j
sunriset -g FN30as --month mar,nov --year 2026 --us-dst
```

## Documentation

- [PROJECT.md](PROJECT.md) — Full CLI and technical specification
- [LIBREADME.md](LIBREADME.md) — `libsunriset` C11 library guide
- [CHANGELOG.md](CHANGELOG.md) — Release history and changelog
- `man sunriset` — Installed manual page (`man/sunriset.1`)

## License

MIT License — Copyright (c) 2026 Täpp-Anders Sikvall `<anders@sikvall.se>`. See [LICENSE](LICENSE).
