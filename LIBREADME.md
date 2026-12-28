# libsunriset

`libsunriset` is a pure ISO C11 (`-std=c11`), thread-safe, zero-dependency (beyond `<math.h>` / `-lm`) library for calculating:

- **Solar sunrise, sunset, solar noon, azimuths, max noon elevation, daylight, and night length** (NOAA / Jean Meeus algorithm)
- **Civil, nautical, astronomical twilight**, and custom solar elevation angles
- **Observer height horizon dip & tangent screening altitude** (including high-altitude / ionospheric D/E/F2-layer sunrise with optional `no_refraction` and `screening_height_m`)
- **Instantaneous solar & lunar sky positions** (azimuth, elevation, declination, subsolar/sublunar point, lunar illumination)
- **Solstices and equinoxes** (Meeus Ch. 27)
- **Lunar illumination percentage, quarter (`Q1`–`Q4`), phase names & UTF-8 glyphs, moonrise, moonset, and exact major Moon phase instants**
- **Maidenhead grid locator** decoding and encoding (`4`, `6`, or `8` characters)
- **Great-circle geodesics & dual-QTH greyline overlap windows** (distance in km/mi, short-path & long-path bearings)
- **Gregorian calendar, Julian day, ±7.5° longitude timezone, and manual / EU / US DST utilities**

## Installation & Linking

Build and install the static library (`libsunriset.a`), versioned shared library (`libsunriset.so.<version>` with `SONAME` `libsunriset.so.1` and `libsunriset.so` symlinks), public headers (`sunriset.h`, `version.h`), and `pkg-config` file (`sunriset.pc`):

```sh
make lib
sudo make install          # installs under /usr/local by default
# or:
make deb && sudo dpkg -i sunriset_<version>_amd64.deb
```

Generate HTML API documentation with Doxygen:

```sh
make docs                  # outputs to docs/html/index.html
```

Compile and link your application with `pkg-config`:

```sh
cc -std=c11 myapp.c $(pkg-config --cflags --libs sunriset) -o myapp
```

Or link directly against the built static library:

```sh
cc -std=c11 -Iinclude myapp.c libsunriset.a -lm -o myapp
```

## Quick Start

```c
#include <stdio.h>
#include <string.h>
#include "sunriset.h"

int main(void)
{
	struct sunriset_date d = { 2026, 6, 21 };
	struct sunriset_params p;
	struct sunriset_result res;
	int err;

	memset(&p, 0, sizeof(p));
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = sunriset_tz_from_lon(p.lon); /* UTC+01:00 */
	p.event = SUNRISET_EVENT_OFFICIAL;

	err = sunriset_calc(&d, &p, &res);
	if (err != SUNRISET_OK) {
		fprintf(stderr, "Error: %s\n", sunriset_strerror(err));
		return 1;
	}

	if (res.status == SUNRISET_STATUS_NORMAL) {
		printf("Sunrise: %02d:%02d:%02d (az %.1f deg)\n",
		       res.sunrise.hour, res.sunrise.min, res.sunrise.sec,
		       res.sunrise_az_deg);
		printf("Noon:    %02d:%02d:%02d (el %.1f deg)\n",
		       res.noon.hour, res.noon.min, res.noon.sec,
		       res.noon_el_deg);
		printf("Sunset:  %02d:%02d:%02d (az %.1f deg)\n",
		       res.sunset.hour, res.sunset.min, res.sunset.sec,
		       res.sunset_az_deg);
	} else if (res.status == SUNRISET_STATUS_POLAR_DAY) {
		printf("Polar day (24h daylight)\n");
	} else {
		printf("Polar night (0h daylight)\n");
	}

	return 0;
}
```

## Core Data Types

### `struct sunriset_params`
Always zero-initialize (`memset(&p, 0, sizeof(p))` or `= { 0 }`) before setting fields:

| Field | Type | Range / Notes |
| --- | --- | --- |
| `lat` | `double` | `-90.0` to `+90.0` degrees (North positive) |
| `lon` | `double` | `-180.0` to `+180.0` degrees (East positive) |
| `height_m` | `double` | `>= 0.0` metres above sea level / horizon |
| `screening_height_m` | `double` | `0.0` to `height_m` metres (optional tangent screening altitude) |
| `event` | `enum sunriset_event` | `OFFICIAL`, `CIVIL`, `NAUTICAL`, `ASTRONOMICAL`, `CUSTOM` |
| `custom_angle_deg` | `double` | `-89.9` to `+89.9` (used only with `SUNRISET_EVENT_CUSTOM`) |
| `no_refraction` | `int` | Non-zero omits 34' atmospheric refraction (`OFFICIAL` only) |
| `tz_offset_sec` | `int` | Base UTC offset in seconds (`-43200` to `+50400`) |
| `dst` | `struct sunriset_dst` | Optional manual, EU, or US DST start/end window |

> **Note:** Combining `height_m > 0`, `screening_height_m > 0`, or `no_refraction != 0` with twilight presets (`CIVIL`, `NAUTICAL`, `ASTRONOMICAL`), or setting `screening_height_m > height_m`, returns `SUNRISET_ERR_INVALID`.

### `struct sunriset_result`
Populated by `sunriset_calc()`:

- `status`: `SUNRISET_STATUS_NORMAL`, `SUNRISET_STATUS_POLAR_DAY`, or `SUNRISET_STATUS_POLAR_NIGHT`
- `zenith_deg`: Effective zenith angle in degrees (including horizon dip)
- `sunrise`, `sunset`, `noon`: `struct sunriset_time` with `valid`, `hour`, `min`, `sec`, `day_offset` (`-1`, `0`, `+1`), `utc_sec`, and `local_sec`
- `sunrise_az_deg`, `sunset_az_deg`: Compass azimuths (0–360° clockwise from North) at sunrise/dawn and sunset/dusk
- `noon_el_deg`: Maximum solar elevation angle in degrees at solar noon
- `daylight_sec`, `night_sec`: True astronomical durations in seconds (`daylight_sec + night_sec == 86400.0`)

## Additional Features

### Height Dip & Screening Altitude (Ionospheric / D-Layer Sunrise)

```c
p.height_m = 80000.0;           /* 80 km D-layer */
p.screening_height_m = 30000.0; /* 30 km ozone UV screening height */
p.no_refraction = 1;            /* pure geometric upper-limb (90.267 deg + dip) */
sunriset_calc(&d, &p, &res);
```

### Instantaneous Solar & Lunar Sky Position

```c
struct sunriset_sky_pos sun_pos, moon_pos;

sunriset_solar_position(utc_epoch, 60.5, 17.6, &sun_pos);
sunriset_moon_position(utc_epoch, 60.5, 17.6, &moon_pos);
printf("Sun: Az %.1f deg, El %.1f deg (subsolar %.2f, %.2f)\n",
       sun_pos.azimuth_deg, sun_pos.elevation_deg,
       sun_pos.subpoint_lat, sun_pos.subpoint_lon);
```

### Great-Circle Geodesics & Greyline Overlaps

```c
struct sunriset_path path;
struct sunriset_greyline_window wins[4];
size_t nwins = 0;

sunriset_geodesic(60.52, 17.62, 35.69, 139.79, &path);
printf("Distance: %.1f km (SP %.1f deg, LP %.1f deg)\n",
       path.distance_km, path.bearing_short_deg, path.bearing_long_deg);

sunriset_greyline_overlap(&d, &p_qth, &p_dx, 30.0, wins, &nwins);
```

### Manual, EU & US Daylight Saving Time

```c
/* Manual DST */
p.dst.enabled = 1;
p.dst.start = (struct sunriset_datetime){ 2026, 3, 29, 2, 0, 0 }; /* standard time */
p.dst.end   = (struct sunriset_datetime){ 2026, 10, 25, 3, 0, 0 }; /* DST wall time */
p.dst.offset_sec = 3600; /* +01:00 */

/* Or standardized EU DST (last Sun of Mar/Oct at 01:00 UTC) */
sunriset_dst_eu(2026, p.tz_offset_sec, &p.dst);

/* Or standardized US/North American DST (2nd Sun of Mar, 1st Sun of Nov) */
sunriset_dst_us(2026, p.tz_offset_sec, &p.dst);
```

Both Northern Hemisphere (`start < end`) and Southern Hemisphere (`end < start` within a single year) are handled automatically.

### Maidenhead Grid Locators

```c
double lat, lon;
char grid[16];

sunriset_grid_to_latlon("JP80tm", &lat, &lon);
sunriset_latlon_to_grid(60.5, 17.6, 6, grid, sizeof(grid)); /* "JP80tm" */
```

### Solstices, Equinoxes & Major Moon Phases

```c
struct sunriset_season_event seasons[4];
struct sunriset_moon_phase_event phases[8];
size_t nphases = 0;

sunriset_seasons_for_year(2026, p.tz_offset_sec, &p.dst, seasons);
sunriset_moon_phases_in_range(start_utc, end_utc, p.tz_offset_sec,
                              &p.dst, phases, 8, &nphases);
```

### Lunar Illumination, Quarter, Glyphs, Moonrise & Moonset

```c
struct sunriset_moon_result moon;

if (sunriset_moon_calc(&d, &p, &moon) == SUNRISET_OK) {
	printf("Moon: %s %.1f%% Q%d (%s)\n",
	       sunriset_moon_phase_icon(moon.phase),
	       moon.illumination_pct, moon.quarter,
	       sunriset_moon_phase_name(moon.phase));
	if (moon.moonrise.valid)
		printf("Moonrise: %02d:%02d\n",
		       moon.moonrise.hour, moon.moonrise.min);
	if (moon.moonset.valid)
		printf("Moonset:  %02d:%02d\n",
		       moon.moonset.hour, moon.moonset.min);
}
```

> **Note:** Because the lunar day is ~24h 50m, `moonrise.valid` and `moonset.valid` are independent—either event may be absent on a given 24-hour calendar date.

## Error Handling & Thread Safety

- All functions returning `int` return `SUNRISET_OK` (`0`) on success or a negative `enum sunriset_err` code on failure. Convert any code to a string with `sunriset_strerror(err)`.
- Query the runtime library version with `sunriset_version()`.
- Every function in `libsunriset` is **reentrant and thread-safe**: no global mutable state, no `stdio` I/O, and no heap allocations.

## License

MIT License — see [LICENSE](LICENSE).
