/* SPDX-License-Identifier: MIT */
/**
 * @file cli.h
 * @brief Internal CLI option parsing and output formatter declarations.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#ifndef SUNRISET_CLI_H
#define SUNRISET_CLI_H

#include "sunriset.h"

/** @brief Maximum number of selectable output columns. */
#define CLI_MAX_COLS	15

/**
 * @brief Selected date range mode.
 */
enum cli_date_mode {
	DATE_MODE_TODAY = 0, /**< Current date only (default). */
	DATE_MODE_SINGLE,    /**< Single explicit date (-d/--date). */
	DATE_MODE_RANGE,     /**< Explicit start/end range. */
	DATE_MODE_MONTH,     /**< One or more full months (-m/--month). */
	DATE_MODE_YEAR       /**< Full calendar year (-y/--year). */
};

/**
 * @brief Active timezone selection mode.
 */
enum cli_tz_mode {
	TZ_MODE_LON = 0, /**< Longitude-derived 15-degree zone (default). */
	TZ_MODE_UTC,     /**< Explicit UTC (-u/--utc). */
	TZ_MODE_OFFSET,  /**< Explicit fixed UTC offset (-t/--tz). */
	TZ_MODE_LOCAL    /**< OS system timezone with per-day DST (-t local). */
};

/**
 * @brief Output serialization format.
 */
enum cli_format {
	FMT_TABLE = 0, /**< Human-readable aligned text table. */
	FMT_CSV,       /**< Comma-separated values. */
	FMT_JSON       /**< Structured JSON document. */
};

/**
 * @brief Output column identifiers.
 */
enum cli_col {
	COL_DATE = 0, /**< Calendar date (YYYY-MM-DD). */
	COL_SUNRISE,  /**< Sunrise or twilight dawn time. */
	COL_SUNSET,   /**< Sunset or twilight dusk time. */
	COL_NOON,     /**< Local solar noon time. */
	COL_DAYLIGHT, /**< Daylight duration. */
	COL_NIGHT,    /**< Night duration. */
	COL_MOONRISE,   /**< Moonrise time. */
	COL_MOONSET,    /**< Moonset time. */
	COL_MOON,       /**< Moon illumination % and quarter. */
	COL_SUNRISE_AZ, /**< Sunrise/dawn compass azimuth. */
	COL_SUNSET_AZ,  /**< Sunset/dusk compass azimuth. */
	COL_NOON_EL,    /**< Maximum solar elevation at noon. */
	COL_DELTA,      /**< Daylight change vs previous day. */
	COL_BAR,        /**< 24-hour Unicode daylight/twilight timeline bar. */
	COL_STATUS      /**< Polar day/night or normal status. */
};

/**
 * @brief Parsed and validated command-line options.
 */
struct cli_opts {
	int show_help;            /**< Non-zero if -h/--help was requested. */
	int show_version;         /**< Non-zero if -v/--version was requested. */
	int config_create;        /**< Non-zero if --config-create was requested. */
	int query_config;         /**< Non-zero if --query was requested. */
	char config_path[512];    /**< Optional explicit config file (--config). */

	int has_lat;              /**< Non-zero if --lat was provided. */
	int has_lon;              /**< Non-zero if --long/--lon was provided. */
	int has_grid;             /**< Non-zero if -g/--grid was provided. */
	double lat;               /**< Latitude in degrees. */
	double lon;               /**< Longitude in degrees. */
	char grid[16];            /**< Maidenhead grid locator string. */

	enum cli_date_mode date_mode;     /**< Selected date mode. */
	struct sunriset_date date_start;  /**< Start (or single) date. */
	struct sunriset_date date_end;    /**< End date for range mode. */
	int has_date_end;                 /**< Non-zero if --date-end was given. */
	int months[12];                   /**< Requested month numbers (1..12). */
	int num_months;                   /**< Count of entries in @ref months. */
	int has_month_val;                /**< Non-zero if --month had an argument. */
	int year;                         /**< Requested year. */
	int has_year_val;                 /**< Non-zero if --year had an argument. */

	enum cli_tz_mode tz_mode; /**< Timezone mode. */
	int tz_offset_sec;        /**< Base UTC offset in seconds. */
	struct sunriset_dst dst;  /**< Manual, EU, or US DST configuration. */
	int eu_dst;               /**< Non-zero if --eu-dst was given. */
	int us_dst;               /**< Non-zero if --us-dst was given. */
	int has_dst_start;        /**< Non-zero if --dst-start was given. */
	int has_dst_end;          /**< Non-zero if --dst-end was given. */
	int has_dst_offset;       /**< Non-zero if --dst-offset was given. */

	double height_m;          /**< Observer height in metres. */
	int has_height;           /**< Non-zero if -H/--height was given. */
	double screening_height_m;/**< Tangent screening altitude in metres. */
	int has_screening_height; /**< Non-zero if --screening-height was given. */
	char layer[4];            /**< Active ionospheric layer preset (d, e, f2), if any. */
	enum sunriset_event event;/**< Solar event or twilight preset. */
	int has_event;            /**< Non-zero if an event option was given. */
	double custom_angle_deg;  /**< Custom solar angle in degrees. */
	int no_refraction;        /**< Non-zero if --no-refraction was given. */
	int include_moon;         /**< Non-zero if lunar data should be computed. */
	int moon_icons;           /**< Non-zero if --moon-icons was given. */

	int mode_now;             /**< Non-zero if --now or --at was given. */
	int has_at_time;          /**< Non-zero if --at HH:MM[:SS] was given. */
	int at_hour;              /**< Target hour for --at (0..23). */
	int at_min;               /**< Target minute for --at (0..59). */
	int at_sec;               /**< Target second for --at (0..59). */
	int mode_photo;           /**< Non-zero if --photo was given. */
	int mode_map;             /**< Non-zero if --map was given. */
	int watch_mode;           /**< Non-zero if --watch was given. */
	int watch_interval_sec;   /**< Refresh interval in seconds (default 60). */
	int force_color;          /**< Non-zero if --color was given. */
	int no_color;             /**< Non-zero if --no-color was given. */

	int has_dx;               /**< Non-zero if --dx target was given. */
	double dx_lat;            /**< DX target latitude in degrees. */
	double dx_lon;            /**< DX target longitude in degrees. */
	char dx_grid[16];         /**< DX target Maidenhead grid locator. */
	double greyline_half_min; /**< Greyline half-window in minutes (default 30). */

	enum cli_format format;   /**< Output format. */
	int has_format;           /**< Non-zero if format was explicitly set. */
	int show_seconds;         /**< Non-zero if -s/--seconds was given. */
	int no_header;            /**< Non-zero if --no-header was given. */
	enum cli_col cols[CLI_MAX_COLS]; /**< Ordered output column list. */
	int num_cols;             /**< Number of active columns. */
	int has_cols;             /**< Non-zero if -C/--columns was given. */
};

/**
 * @brief Combined daily solar and optional lunar result row.
 */
struct cli_day_row {
	struct sunriset_result solar;     /**< Solar calculation result. */
	struct sunriset_result civil;     /**< Civil twilight result (for bar). */
	int has_civil;                    /**< Non-zero if @ref civil is populated. */
	double prev_daylight_sec;         /**< Previous day's daylight duration. */
	int has_prev_daylight;            /**< Non-zero if @ref prev_daylight_sec is valid. */
	struct sunriset_moon_result moon; /**< Lunar calculation result. */
	int has_moon;                     /**< Non-zero if @ref moon is populated. */
};

/**
 * @brief Parse a decimal or DMS coordinate string.
 * @param s Input coordinate string.
 * @param is_lat Non-zero for latitude (N/S, +-90), 0 for longitude (E/W, +-180).
 * @param out Output coordinate in decimal degrees.
 * @return 0 on success, -1 on error.
 */
int cli_parse_coord(const char *s, int is_lat, double *out);

/**
 * @brief Parse a non-negative height value with optional unit (m, k/km, ft, mi).
 * @param s Input height string.
 * @param out_m Output height in metres.
 * @return 0 on success, -1 on error.
 */
int cli_parse_height(const char *s, double *out_m);

/**
 * @brief Parse a UTC or DST offset string ([+-]HH[:MM] or [+-]HHMM).
 * @param s Input offset string.
 * @param allow_neg Non-zero to allow negative offsets.
 * @param min_sec Minimum allowed offset in seconds.
 * @param max_sec Maximum allowed offset in seconds.
 * @param out_sec Output offset in seconds.
 * @return 0 on success, -1 on error.
 */
int cli_parse_tz_offset(const char *s, int allow_neg, int min_sec,
			int max_sec, int *out_sec);

/**
 * @brief Parse or modify a comma-separated list of output column names.
 *
 * When @p s begins with '+' or '-', columns are added to or removed from the
 * existing @p cols array in place (a leading '+' or '-' applies to subsequent
 * unprefixed items until another '+' or '-' is encountered). Otherwise, @p cols
 * is replaced with the specified unique columns.
 *
 * @param s Input column list or modifier string.
 * @param cols Input/output column array.
 * @param num_cols Input/output column count.
 * @return 0 on success, -1 on error.
 */
int cli_parse_columns(const char *s, enum cli_col cols[CLI_MAX_COLS],
		      int *num_cols);

/**
 * @brief Apply a column list or +/- column modifier string to @p opts.
 *
 * If @p s begins with '+' or '-' and @p opts has no explicit columns yet,
 * initializes the column list from the current defaults before modifying it.
 *
 * @param opts Options structure to update.
 * @param s Input column list or modifier string.
 * @return 0 on success, -1 on error.
 */
int cli_apply_columns(struct cli_opts *opts, const char *s);

/**
 * @brief Load default options from config files and SUNRISET_* environment variables.
 * @param opts Options structure to populate with defaults.
 * @param config_path Optional explicit config file path (replaces standard config files).
 * @return 0 on success, -1 if @p config_path was specified and could not be opened.
 */
int cli_load_defaults(struct cli_opts *opts, const char *config_path);

/**
 * @brief Create a commented starter configuration file.
 * @param explicit_path Optional target path, or NULL for the standard XDG path.
 * @return 0 on success, -1 on error (message printed to stderr).
 */
int cli_create_config(const char *explicit_path);

/**
 * @brief Dump CLI parameters reproducing the active configuration file(s).
 * @param config_path Optional explicit config file path (replaces standard config files).
 * @return 0 on success, -1 if @p config_path was specified and could not be opened.
 */
int cli_query_config(const char *config_path);

/**
 * @brief Parse and validate command-line arguments.
 * @param argc Argument count from main().
 * @param argv Argument vector from main().
 * @param opts Output options structure.
 * @return 0 on success, -1 on error (message printed to stderr).
 */
int cli_parse(int argc, char **argv, struct cli_opts *opts);

/**
 * @brief Print CLI usage summary to stdout.
 */
void cli_print_usage(void);

/**
 * @brief Render calculated rows, seasonal events, and lunar phases.
 * @param opts Parsed CLI options.
 * @param rows Array of daily calculation rows.
 * @param nrows Number of rows in @p rows.
 * @param seasons Array of solstice/equinox events within the range.
 * @param nseasons Number of entries in @p seasons.
 * @param moon_phases Array of major lunar phase events within the range.
 * @param nmoon_phases Number of entries in @p moon_phases.
 * @return 0 on success.
 */
int format_output(const struct cli_opts *opts,
		  const struct cli_day_row *rows, size_t nrows,
		  const struct sunriset_season_event *seasons,
		  size_t nseasons,
		  const struct sunriset_moon_phase_event *moon_phases,
		  size_t nmoon_phases);

/**
 * @brief Render instantaneous sky snapshot (--now / --at).
 * @param opts Parsed CLI options.
 * @param utc_epoch Target UTC epoch timestamp.
 * @param local_dt Target local wall-clock datetime.
 * @param today_solar Solar result for target date.
 * @param prev_daylight_sec Previous day's daylight duration in seconds.
 * @param sun_pos Instantaneous solar position.
 * @param moon_pos Instantaneous lunar position.
 * @param today_moon Optional lunar result for target date.
 * @return 0 on success.
 */
int format_snapshot(const struct cli_opts *opts, int64_t utc_epoch,
		    const struct sunriset_datetime *local_dt,
		    const struct sunriset_result *today_solar,
		    double prev_daylight_sec,
		    const struct sunriset_sky_pos *sun_pos,
		    const struct sunriset_sky_pos *moon_pos,
		    const struct sunriset_moon_result *today_moon);

/**
 * @brief Render photography Golden Hour & Blue Hour summary (--photo).
 * @param opts Parsed CLI options.
 * @param dates Array of target dates.
 * @param ndates Number of dates.
 * @param params Base calculation parameters.
 * @return 0 on success.
 */
int format_photo(const struct cli_opts *opts,
		 const struct sunriset_date *dates, size_t ndates,
		 const struct sunriset_params *params);

/**
 * @brief Render dual-grid DX path and greyline overlap summary (--dx).
 * @param opts Parsed CLI options.
 * @param d Target calendar date.
 * @param p1 Origin QTH parameters.
 * @param p2 Target DX QTH parameters.
 * @return 0 on success.
 */
int format_dx(const struct cli_opts *opts, const struct sunriset_date *d,
	      const struct sunriset_params *p1,
	      const struct sunriset_params *p2);

/**
 * @brief Render an ASCII/Unicode world greyline map (--map).
 * @param opts Parsed CLI options.
 * @param utc_epoch Target UTC epoch timestamp.
 * @param local_dt Target local wall-clock datetime.
 * @return 0 on success.
 */
int render_world_map(const struct cli_opts *opts, int64_t utc_epoch,
		     const struct sunriset_datetime *local_dt);

#endif /* SUNRISET_CLI_H */
