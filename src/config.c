/* SPDX-License-Identifier: MIT */
/**
 * @file config.c
 * @brief Configuration file and environment variable default loader.
 *
 * Loads defaults in ascending priority:
 *   1. ~/.sunrisetrc
 *   2. $XDG_CONFIG_HOME/sunriset/config (or ~/.config/sunriset/config)
 *   3. SUNRISET_* environment variables
 * Command-line arguments always override these defaults.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"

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
 * @brief Apply a single key/value configuration entry to @p opts.
 * @param opts Options structure to update.
 * @param key Configuration key name.
 * @param val Configuration value string.
 */
static void apply_kv(struct cli_opts *opts, const char *key, const char *val)
{
	if (!key || !val || *val == '\0')
		return;

	if (cfg_eq_ci(key, "grid")) {
		double lat, lon;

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
	} else if (cfg_eq_ci(key, "format")) {
		if (cfg_eq_ci(val, "table"))
			opts->format = FMT_TABLE;
		else if (cfg_eq_ci(val, "csv"))
			opts->format = FMT_CSV;
		else if (cfg_eq_ci(val, "json"))
			opts->format = FMT_JSON;
	} else if (cfg_eq_ci(key, "columns")) {
		if (cli_parse_columns(val, opts->cols, &opts->num_cols) == 0)
			opts->has_cols = 1;
	} else if (cfg_eq_ci(key, "moon")) {
		if (cfg_eq_ci(val, "1") || cfg_eq_ci(val, "true") ||
		    cfg_eq_ci(val, "yes"))
			opts->include_moon = 1;
	} else if (cfg_eq_ci(key, "moon_icons")) {
		if (cfg_eq_ci(val, "1") || cfg_eq_ci(val, "true") ||
		    cfg_eq_ci(val, "yes"))
			opts->moon_icons = 1;
	} else if (cfg_eq_ci(key, "seconds")) {
		if (cfg_eq_ci(val, "1") || cfg_eq_ci(val, "true") ||
		    cfg_eq_ci(val, "yes"))
			opts->show_seconds = 1;
	}
}

/**
 * @brief Parse a simple key=value config file if it exists.
 * @param path File path to open.
 * @param opts Options structure to update.
 */
static void load_config_file(const char *path, struct cli_opts *opts)
{
	FILE *fp;
	char line[256];

	if (!path || *path == '\0')
		return;
	fp = fopen(path, "r");
	if (!fp)
		return;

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
		v = trim_ws(eq + 1);
		apply_kv(opts, k, v);
	}
	fclose(fp);
}

/**
 * @brief Load default options from config files and SUNRISET_* environment variables.
 * @param opts Options structure to populate with defaults.
 */
void cli_load_defaults(struct cli_opts *opts)
{
	const char *home = getenv("HOME");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	char path[512];

	if (home && *home) {
		snprintf(path, sizeof(path), "%s/.sunrisetrc", home);
		load_config_file(path, opts);
	}

	if (xdg && *xdg) {
		snprintf(path, sizeof(path), "%s/sunriset/config", xdg);
		load_config_file(path, opts);
	} else if (home && *home) {
		snprintf(path, sizeof(path), "%s/.config/sunriset/config",
			 home);
		load_config_file(path, opts);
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
}
