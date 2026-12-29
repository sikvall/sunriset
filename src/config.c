/* SPDX-License-Identifier: MIT */
/**
 * @file config.c
 * @brief Configuration file loader, generator (--config-create), and environment defaults.
 *
 * Loads defaults in ascending priority:
 *   1. ~/.sunrisetrc
 *   2. $XDG_CONFIG_HOME/sunriset/config (or ~/.config/sunriset/config)
 *      (or ONLY the file given via --config <FILE>)
 *   3. SUNRISET_* environment variables
 * Command-line arguments always override these defaults.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "cli.h"
#include "version.h"

/**
 * @brief Case-insensitive ASCII string equality check.
 * @param a First string.
 * @param b Second string.
 * @return 1 if equal, 0 otherwise.
 */
static int cfg_eq_ci(const char *a, const char *b)
{
	while (*a && *b) {
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return 0;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

/**
 * @brief Trim leading and trailing ASCII whitespace in place.
 * @param s String buffer to trim.
 * @return Pointer to trimmed string inside @p s.
 */
static char *trim_ws(char *s)
{
	char *end;

	while (*s && isspace((unsigned char)*s))
		s++;
	end = s + strlen(s);
	while (end > s && isspace((unsigned char)end[-1]))
		*(--end) = '\0';
	return s;
}

/**
 * @brief Strip inline comments (# or ;) outside quotes and optional outer quotes.
 * @param s Value string buffer to clean in place.
 * @return Pointer to cleaned value inside @p s.
 */
static char *clean_val(char *s)
{
	char *p;
	char quote = '\0';
	size_t len;

	s = trim_ws(s);
	for (p = s; *p; p++) {
		if (quote) {
			if (*p == '\\' && p[1] != '\0') {
				p++;
			} else if (*p == quote) {
				quote = '\0';
			}
		} else {
			if (*p == '"' || *p == '\'') {
				quote = *p;
			} else if (*p == '#' || *p == ';') {
				*p = '\0';
				break;
			}
		}
	}

	s = trim_ws(s);
	len = strlen(s);
	if (len >= 2 && ((s[0] == '"' && s[len - 1] == '"') ||
			 (s[0] == '\'' && s[len - 1] == '\''))) {
		s[len - 1] = '\0';
		s++;
	}
	return s;
}

/**
 * @brief Parse a boolean configuration value.
 * @param val Input string.
 * @param out Output integer (0 or 1).
 * @return 0 on success, -1 on unrecognized value.
 */
static int parse_bool(const char *val, int *out)
{
	if (cfg_eq_ci(val, "1") || cfg_eq_ci(val, "true") ||
	    cfg_eq_ci(val, "yes") || cfg_eq_ci(val, "on")) {
		*out = 1;
		return 0;
	}
	if (cfg_eq_ci(val, "0") || cfg_eq_ci(val, "false") ||
	    cfg_eq_ci(val, "no") || cfg_eq_ci(val, "off")) {
		*out = 0;
		return 0;
	}
	return -1;
}

/**
 * @brief Apply a single key/value configuration entry to @p opts.
 * @param opts Options structure to update.
 * @param key Configuration key name.
 * @param val Configuration value string.
 */
static void apply_kv(struct cli_opts *opts, const char *key, const char *val)
{
	int bval;

	if (!key || !val || *val == '\0')
		return;

	if (cfg_eq_ci(key, "grid")) {
		double lat, lon;

		/* Last location source wins across layered config files and env vars */
		if (strlen(val) < sizeof(opts->grid) &&
		    sunriset_grid_to_latlon(val, &lat, &lon) == SUNRISET_OK) {
			opts->lat = lat;
			opts->lon = lon;
			strcpy(opts->grid, val);
			opts->has_grid = 1;
			opts->has_lat = 0;
			opts->has_lon = 0;
		}
	} else if (cfg_eq_ci(key, "lat")) {
		double lat;

		if (cli_parse_coord(val, 1, &lat) == 0) {
			opts->lat = lat;
			opts->has_lat = 1;
			opts->has_grid = 0;
		}
	} else if (cfg_eq_ci(key, "long") || cfg_eq_ci(key, "lon")) {
		double lon;

		if (cli_parse_coord(val, 0, &lon) == 0) {
			opts->lon = lon;
			opts->has_lon = 1;
			opts->has_grid = 0;
		}
	} else if (cfg_eq_ci(key, "tz")) {
		if (cfg_eq_ci(val, "utc")) {
			opts->tz_mode = TZ_MODE_UTC;
			opts->tz_offset_sec = 0;
		} else if (cfg_eq_ci(val, "local")) {
			opts->tz_mode = TZ_MODE_LOCAL;
		} else {
			int off;

			if (cli_parse_tz_offset(val, 1, -43200, 50400,
						&off) == 0) {
				opts->tz_mode = TZ_MODE_OFFSET;
				opts->tz_offset_sec = off;
			}
		}
	} else if (cfg_eq_ci(key, "dst")) {
		if (cfg_eq_ci(val, "eu")) {
			opts->eu_dst = 1;
			opts->us_dst = 0;
		} else if (cfg_eq_ci(val, "us")) {
			opts->us_dst = 1;
			opts->eu_dst = 0;
		} else if (cfg_eq_ci(val, "none") || cfg_eq_ci(val, "off")) {
			opts->eu_dst = 0;
			opts->us_dst = 0;
		}
	} else if (cfg_eq_ci(key, "height")) {
		double hm;

		if (cli_parse_height(val, &hm) == 0) {
			opts->height_m = hm;
			opts->has_height = 1;
		}
	} else if (cfg_eq_ci(key, "screening_height")) {
		double hm;

		if (cli_parse_height(val, &hm) == 0) {
			opts->screening_height_m = hm;
			opts->has_screening_height = 1;
		}
	} else if (cfg_eq_ci(key, "layer")) {
		/* Ionospheric grazing rays pass above the troposphere; omit surface refraction */
		if (cfg_eq_ci(val, "d")) {
			opts->height_m = 80000.0;
			opts->has_height = 1;
			opts->no_refraction = 1;
		} else if (cfg_eq_ci(val, "e")) {
			opts->height_m = 110000.0;
			opts->has_height = 1;
			opts->no_refraction = 1;
		} else if (cfg_eq_ci(val, "f2") || cfg_eq_ci(val, "f")) {
			opts->height_m = 300000.0;
			opts->has_height = 1;
			opts->no_refraction = 1;
		}
	} else if (cfg_eq_ci(key, "twilight")) {
		if (cfg_eq_ci(val, "official"))
			opts->event = SUNRISET_EVENT_OFFICIAL;
		else if (cfg_eq_ci(val, "civil"))
			opts->event = SUNRISET_EVENT_CIVIL;
		else if (cfg_eq_ci(val, "nautical"))
			opts->event = SUNRISET_EVENT_NAUTICAL;
		else if (cfg_eq_ci(val, "astronomical"))
			opts->event = SUNRISET_EVENT_ASTRONOMICAL;
	} else if (cfg_eq_ci(key, "angle")) {
		char *end = NULL;
		double deg;

		errno = 0;
		deg = strtod(val, &end);
		if (errno == 0 && end != val && *end == '\0' &&
		    !isnan(deg) && !isinf(deg) &&
		    deg >= -89.9 && deg <= 89.9) {
			opts->custom_angle_deg = deg;
			opts->event = SUNRISET_EVENT_CUSTOM;
		}
	} else if (cfg_eq_ci(key, "no_refraction")) {
		if (parse_bool(val, &bval) == 0)
			opts->no_refraction = bval;
	} else if (cfg_eq_ci(key, "greyline_window")) {
		char *end = NULL;
		double mins;

		errno = 0;
		mins = strtod(val, &end);
		if (errno == 0 && end != val && *end == '\0' &&
		    !isnan(mins) && !isinf(mins) &&
		    mins > 0.0 && mins <= 360.0)
			opts->greyline_half_min = mins;
	} else if (cfg_eq_ci(key, "watch_interval")) {
		char *end = NULL;
		double mins;

		errno = 0;
		mins = strtod(val, &end);
		if (errno == 0 && end != val && *end == '\0' &&
		    !isnan(mins) && !isinf(mins) &&
		    mins > 0.0 && mins <= 1440.0) {
			int sec = (int)llround(mins * 60.0);

			opts->watch_interval_sec = sec < 1 ? 1 : sec;
		}
	} else if (cfg_eq_ci(key, "format")) {
		if (cfg_eq_ci(val, "table"))
			opts->format = FMT_TABLE;
		else if (cfg_eq_ci(val, "csv"))
			opts->format = FMT_CSV;
		else if (cfg_eq_ci(val, "json"))
			opts->format = FMT_JSON;
	} else if (cfg_eq_ci(key, "columns")) {
		cli_apply_columns(opts, val);
	} else if (cfg_eq_ci(key, "moon")) {
		if (parse_bool(val, &bval) == 0)
			opts->include_moon = bval;
	} else if (cfg_eq_ci(key, "moon_icons")) {
		if (parse_bool(val, &bval) == 0) {
			opts->moon_icons = bval;
			if (bval)
				opts->include_moon = 1;
		}
	} else if (cfg_eq_ci(key, "seconds")) {
		if (parse_bool(val, &bval) == 0)
			opts->show_seconds = bval;
	} else if (cfg_eq_ci(key, "no_header")) {
		if (parse_bool(val, &bval) == 0)
			opts->no_header = bval;
	} else if (cfg_eq_ci(key, "color")) {
		if (cfg_eq_ci(val, "auto")) {
			opts->force_color = 0;
			opts->no_color = 0;
		} else if (cfg_eq_ci(val, "always") ||
			   (parse_bool(val, &bval) == 0 && bval)) {
			opts->force_color = 1;
			opts->no_color = 0;
		} else if (cfg_eq_ci(val, "never") ||
			   (parse_bool(val, &bval) == 0 && !bval)) {
			opts->no_color = 1;
			opts->force_color = 0;
		}
	}
}

/**
 * @brief Parse a simple key=value config file.
 * @param path File path to open.
 * @param opts Options structure to update.
 * @param required Non-zero if a missing/unreadable file is an error.
 * @return 0 on success (or optional missing file), -1 on error when @p required.
 */
static int load_config_file(const char *path, struct cli_opts *opts,
			    int required)
{
	FILE *fp;
	char line[512];

	if (!path || *path == '\0')
		return required ? -1 : 0;
	fp = fopen(path, "r");
	if (!fp) {
		if (required) {
			fprintf(stderr,
				"sunriset: cannot open config file '%s': %s\n",
				path, strerror(errno));
			return -1;
		}
		return 0;
	}

	while (fgets(line, sizeof(line), fp)) {
		char *p = trim_ws(line);
		char *eq, *k, *v;

		if (*p == '\0' || *p == '#' || *p == ';')
			continue;
		eq = strchr(p, '=');
		if (!eq)
			continue;
		*eq = '\0';
		k = trim_ws(p);
		v = clean_val(eq + 1);
		apply_kv(opts, k, v);
	}
	fclose(fp);
	return 0;
}

/**
 * @brief Load default options from config files and SUNRISET_* environment variables.
 * @param opts Options structure to populate with defaults.
 * @param config_path Optional explicit config file path (replaces standard config files).
 * @return 0 on success, -1 if @p config_path was specified and could not be opened.
 */
int cli_load_defaults(struct cli_opts *opts, const char *config_path)
{
	const char *home = getenv("HOME");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	char path[512];

	/* Ascending priority: ~/.sunrisetrc < XDG config < SUNRISET_* env vars */
	if (config_path && *config_path) {
		if (load_config_file(config_path, opts, 1) != 0)
			return -1;
	} else {
		if (home && *home) {
			snprintf(path, sizeof(path), "%s/.sunrisetrc", home);
			load_config_file(path, opts, 0);
		}

		if (xdg && *xdg) {
			snprintf(path, sizeof(path), "%s/sunriset/config", xdg);
			load_config_file(path, opts, 0);
		} else if (home && *home) {
			snprintf(path, sizeof(path),
				 "%s/.config/sunriset/config", home);
			load_config_file(path, opts, 0);
		}
	}

	apply_kv(opts, "grid", getenv("SUNRISET_GRID"));
	apply_kv(opts, "lat", getenv("SUNRISET_LAT"));
	apply_kv(opts, "long", getenv("SUNRISET_LONG"));
	apply_kv(opts, "lon", getenv("SUNRISET_LON"));
	apply_kv(opts, "tz", getenv("SUNRISET_TZ"));
	apply_kv(opts, "dst", getenv("SUNRISET_DST"));
	apply_kv(opts, "height", getenv("SUNRISET_HEIGHT"));
	apply_kv(opts, "format", getenv("SUNRISET_FORMAT"));
	apply_kv(opts, "columns", getenv("SUNRISET_COLUMNS"));
	return 0;
}

/**
 * @brief Recursively create parent directories for a file path.
 * @param file_path Target file path.
 * @return 0 on success, -1 on error.
 */
static int mkdir_parents(const char *file_path)
{
	char tmp[512];
	char *p;
	size_t len = strlen(file_path);

	if (len >= sizeof(tmp))
		return -1;
	memcpy(tmp, file_path, len + 1);

	p = strrchr(tmp, '/');
	if (!p || p == tmp)
		return 0;
	*p = '\0';

	for (p = tmp + 1; *p; p++) {
		if (*p == '/') {
			*p = '\0';
			if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
				return -1;
			*p = '/';
		}
	}
	if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
		return -1;
	return 0;
}

/**
 * @brief Create a commented starter configuration file.
 * @param explicit_path Optional target path, or NULL for the standard XDG path.
 * @return 0 on success, -1 on error.
 */
int cli_create_config(const char *explicit_path)
{
	char path[512];
	struct stat st;
	FILE *fp;

	if (explicit_path && *explicit_path) {
		if (strlen(explicit_path) >= sizeof(path)) {
			fprintf(stderr, "sunriset: config path too long\n");
			return -1;
		}
		strcpy(path, explicit_path);
	} else {
		const char *xdg = getenv("XDG_CONFIG_HOME");
		const char *home = getenv("HOME");
		int n;

		if (xdg && *xdg)
			n = snprintf(path, sizeof(path),
				     "%s/sunriset/config", xdg);
		else if (home && *home)
			n = snprintf(path, sizeof(path),
				     "%s/.config/sunriset/config", home);
		else {
			fprintf(stderr,
				"sunriset: cannot determine config path (HOME is not set)\n");
			return -1;
		}
		if (n < 0 || (size_t)n >= sizeof(path)) {
			fprintf(stderr, "sunriset: config path too long\n");
			return -1;
		}
	}

	if (stat(path, &st) == 0) {
		fprintf(stderr,
			"sunriset: config file '%s' already exists "
			"(remove or rename it first, or pass --config <FILE>)\n",
			path);
		return -1;
	}

	if (mkdir_parents(path) != 0) {
		fprintf(stderr,
			"sunriset: cannot create parent directory for '%s': %s\n",
			path, strerror(errno));
		return -1;
	}

	fp = fopen(path, "w");
	if (!fp) {
		fprintf(stderr, "sunriset: cannot create '%s': %s\n",
			path, strerror(errno));
		return -1;
	}

	fprintf(fp,
		"# Sunriset v%s configuration file\n"
		"#\n"
		"# Priority (lowest to highest):\n"
		"#   1. ~/.sunrisetrc\n"
		"#   2. $XDG_CONFIG_HOME/sunriset/config (or ~/.config/sunriset/config)\n"
		"#      (replaced entirely when --config <FILE> is passed)\n"
		"#   3. SUNRISET_* environment variables\n"
		"#   4. Command-line flags\n"
		"#\n"
		"# Syntax: key = value  (lines starting with # or ; are comments)\n"
		"\n"
		"# -----------------------------------------------------------------------------\n"
		"# Location (uncomment EITHER grid OR lat + long)\n"
		"# -----------------------------------------------------------------------------\n"
		"# Maidenhead grid locator (4, 6, or 8 characters, e.g. JP80tm, FN30as, PM95vq)\n"
		"# grid = JP80tm\n"
		"\n"
		"# Or explicit latitude / longitude (decimal degrees, N/S/E/W, or DMS)\n"
		"# lat = 59.3293N\n"
		"# long = 18.0686E\n"
		"\n"
		"# -----------------------------------------------------------------------------\n"
		"# Time Zone & Daylight Saving Time\n"
		"# -----------------------------------------------------------------------------\n"
		"# Timezone: local (OS timezone with automatic per-day DST), utc, or [+-]HH[:MM]\n"
		"tz = local\n"
		"\n"
		"# Standardized DST rule when using a fixed UTC offset: eu, us, or none\n"
		"# dst = eu\n"
		"\n"
		"# -----------------------------------------------------------------------------\n"
		"# Output Format, Columns & Appearance\n"
		"# -----------------------------------------------------------------------------\n"
		"# Output format: table, csv, or json\n"
		"format = table\n"
		"\n"
		"# Default table columns (comma-separated; prefix with + or - to add/remove):\n"
		"#   date, sunrise (dawn), sunset (dusk), noon, daylight, night,\n"
		"#   sunrise_az, sunset_az, noon_el, delta, bar,\n"
		"#   moonrise, moonset, moon, status\n"
		"columns = date,sunrise,sunset,noon_el,daylight,delta,bar,moon\n"
		"\n"
		"# Include lunar data (moonrise, moonset, illumination %%, quarter & major phases)\n"
		"moon = true\n"
		"\n"
		"# Display Unicode Moon phase glyphs (e.g. waxing/full/waning icons)\n"
		"moon_icons = true\n"
		"\n"
		"# Show HH:MM:SS precision instead of HH:MM\n"
		"seconds = false\n"
		"\n"
		"# ANSI terminal colors: auto (TTY only), always, or never\n"
		"color = auto\n"
		"\n"
		"# Suppress headers, monthly banners, and footers (useful for scripts)\n"
		"no_header = false\n"
		"\n"
		"# -----------------------------------------------------------------------------\n"
		"# Solar, Twilight, Height & Ionospheric Defaults\n"
		"# -----------------------------------------------------------------------------\n"
		"# Twilight preset: official, civil (-6 deg), nautical (-12 deg), astronomical (-18 deg)\n"
		"# twilight = official\n"
		"\n"
		"# Or custom solar elevation angle in degrees (-89.9 .. +89.9)\n"
		"# angle = -4.0\n"
		"\n"
		"# Observer height above horizon for dip correction (m, k/km, ft, mi)\n"
		"# height = 0m\n"
		"\n"
		"# Tangent screening altitude (e.g. 30km ozone layer for UV D-layer sunrise)\n"
		"# screening_height = 30km\n"
		"\n"
		"# Ionospheric layer preset: d (80km), e (110km), f2 (300km) -- implies no_refraction\n"
		"# layer = d\n"
		"\n"
		"# Omit 34 arcmin atmospheric refraction (official sunrise/sunset only)\n"
		"# no_refraction = false\n"
		"\n"
		"# -----------------------------------------------------------------------------\n"
		"# Amateur Radio Greyline & Live Watch Mode\n"
		"# -----------------------------------------------------------------------------\n"
		"# Half-width in minutes around sunrise/sunset for --dx greyline overlap detection\n"
		"greyline_window = 30\n"
		"\n"
		"# Default refresh interval in minutes when running --watch without an argument\n"
		"watch_interval = 1\n",
		SUNRISET_VERSION);

	if (fclose(fp) != 0) {
		fprintf(stderr, "sunriset: error writing '%s': %s\n",
			path, strerror(errno));
		return -1;
	}

	printf("Created config file: %s\n"
	       "Edit it to uncomment your location (grid or lat/long) and adjust defaults.\n",
	       path);
	return 0;
}
