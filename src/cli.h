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
#define CLI_MAX_COLS	10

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
	COL_MOONRISE, /**< Moonrise time. */
	COL_MOONSET,  /**< Moonset time. */
	COL_MOON,     /**< Moon illumination % and quarter. */
	COL_STATUS    /**< Polar day/night or normal status. */
};

/**
 * @brief Parsed and validated command-line options.
 */
struct cli_opts {
	int show_help;            /**< Non-zero if -h/--help was requested. */
	int show_version;         /**< Non-zero if -v/--version was requested. */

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
	struct sunriset_dst dst;  /**< Manual or EU DST configuration. */
	int eu_dst;               /**< Non-zero if --eu-dst was given. */
	int has_dst_start;        /**< Non-zero if --dst-start was given. */
	int has_dst_end;          /**< Non-zero if --dst-end was given. */
	int has_dst_offset;       /**< Non-zero if --dst-offset was given. */

	double height_m;          /**< Observer height in metres. */
	int has_height;           /**< Non-zero if -H/--height was given. */
	enum sunriset_event event;/**< Solar event or twilight preset. */
	int has_event;            /**< Non-zero if an event option was given. */
	double custom_angle_deg;  /**< Custom solar angle in degrees. */
	int no_refraction;        /**< Non-zero if --no-refraction was given. */
	int include_moon;         /**< Non-zero if lunar data should be computed. */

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
	struct sunriset_moon_result moon; /**< Lunar calculation result. */
	int has_moon;                     /**< Non-zero if @ref moon is populated. */
};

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
 * @brief Render calculated rows and seasonal events in the requested format.
 * @param opts Parsed CLI options.
 * @param rows Array of daily calculation rows.
 * @param nrows Number of rows in @p rows.
 * @param seasons Array of solstice/equinox events within the range.
 * @param nseasons Number of entries in @p seasons.
 * @return 0 on success.
 */
int format_output(const struct cli_opts *opts,
		  const struct cli_day_row *rows, size_t nrows,
		  const struct sunriset_season_event *seasons,
		  size_t nseasons);

#endif /* SUNRISET_CLI_H */
