/* SPDX-License-Identifier: MIT */
/**
 * @file sunriset.h
 * @brief Public API for libsunriset solar, twilight, seasonal, and lunar calculations.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#ifndef SUNRISET_H
#define SUNRISET_H

#include <stddef.h>
#include <stdint.h>

#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Earth mean radius in metres. */
#define SUNRISET_EARTH_RADIUS_M		6371000.0
/** @brief Official sunrise/sunset zenith angle (34' refraction + 16' semi-diameter). */
#define SUNRISET_ZENITH_OFFICIAL	90.83333333333333
/** @brief Upper-limb geometric sunrise/sunset zenith without atmospheric refraction. */
#define SUNRISET_ZENITH_NO_REFRACTION	90.26666666666667
/** @brief Civil twilight zenith angle (-6 deg solar depression). */
#define SUNRISET_ZENITH_CIVIL		96.0
/** @brief Nautical twilight zenith angle (-12 deg solar depression). */
#define SUNRISET_ZENITH_NAUTICAL	102.0
/** @brief Astronomical twilight zenith angle (-18 deg solar depression). */
#define SUNRISET_ZENITH_ASTRONOMICAL	108.0

/**
 * @brief Return status codes for libsunriset functions.
 */
enum sunriset_err {
	SUNRISET_OK		=  0, /**< Operation succeeded. */
	SUNRISET_ERR_NULL	= -1, /**< Required pointer argument was NULL. */
	SUNRISET_ERR_RANGE	= -2, /**< Numeric argument out of valid range. */
	SUNRISET_ERR_DATE	= -3, /**< Invalid calendar date or time. */
	SUNRISET_ERR_GRID	= -4, /**< Invalid Maidenhead grid locator. */
	SUNRISET_ERR_DST	= -5, /**< Invalid DST configuration. */
	SUNRISET_ERR_INVALID	= -6, /**< Conflicting or invalid parameter combination. */
	SUNRISET_ERR_BUFFER	= -7  /**< Output buffer too small. */
};

/**
 * @brief Solar event / twilight preset selector.
 */
enum sunriset_event {
	SUNRISET_EVENT_OFFICIAL = 0,  /**< Official sunrise/sunset (-0.833 deg). */
	SUNRISET_EVENT_CIVIL,         /**< Civil twilight (-6 deg). */
	SUNRISET_EVENT_NAUTICAL,      /**< Nautical twilight (-12 deg). */
	SUNRISET_EVENT_ASTRONOMICAL,  /**< Astronomical twilight (-18 deg). */
	SUNRISET_EVENT_CUSTOM         /**< Custom solar elevation angle. */
};

/**
 * @brief Horizon crossing status for a given date.
 */
enum sunriset_status {
	SUNRISET_STATUS_NORMAL = 0,   /**< Normal rise and/or set occurred. */
	SUNRISET_STATUS_POLAR_DAY,    /**< Body remains continuously above horizon. */
	SUNRISET_STATUS_POLAR_NIGHT   /**< Body remains continuously below horizon. */
};

/**
 * @brief Astronomical solstice or equinox event type.
 */
enum sunriset_season {
	SUNRISET_SEASON_NONE = 0,          /**< No seasonal event. */
	SUNRISET_SEASON_MARCH_EQUINOX,     /**< March (Vernal) Equinox. */
	SUNRISET_SEASON_JUNE_SOLSTICE,     /**< June Solstice. */
	SUNRISET_SEASON_SEPTEMBER_EQUINOX, /**< September (Autumnal) Equinox. */
	SUNRISET_SEASON_DECEMBER_SOLSTICE  /**< December Solstice. */
};

/**
 * @brief Eight-stage lunar phase classification.
 */
enum sunriset_moon_phase {
	SUNRISET_MOON_NEW = 0,        /**< New Moon. */
	SUNRISET_MOON_WAXING_CRESCENT,/**< Waxing Crescent. */
	SUNRISET_MOON_FIRST_QUARTER,  /**< First Quarter. */
	SUNRISET_MOON_WAXING_GIBBOUS, /**< Waxing Gibbous. */
	SUNRISET_MOON_FULL,           /**< Full Moon. */
	SUNRISET_MOON_WANING_GIBBOUS, /**< Waning Gibbous. */
	SUNRISET_MOON_LAST_QUARTER,   /**< Last Quarter. */
	SUNRISET_MOON_WANING_CRESCENT /**< Waning Crescent. */
};

/**
 * @brief Gregorian calendar date.
 */
struct sunriset_date {
	int year;  /**< Year (1583..9999). */
	int month; /**< Month (1..12). */
	int day;   /**< Day of month (1..31). */
};

/**
 * @brief Gregorian calendar date and wall-clock time.
 */
struct sunriset_datetime {
	int year;  /**< Year (1583..9999). */
	int month; /**< Month (1..12). */
	int day;   /**< Day of month (1..31). */
	int hour;  /**< Hour (0..23). */
	int min;   /**< Minute (0..59). */
	int sec;   /**< Second (0..59). */
};

/**
 * @brief Manual Daylight Saving Time transition window.
 */
struct sunriset_dst {
	int enabled;                   /**< Non-zero to apply manual DST. */
	struct sunriset_datetime start;/**< DST start in base standard time. */
	struct sunriset_datetime end;  /**< DST end in active DST wall-clock time. */
	int offset_sec;                /**< DST shift in seconds (60..7200, default 3600). */
};

/**
 * @brief Input parameters for solar and lunar calculations.
 */
struct sunriset_params {
	double lat;              /**< Latitude in degrees (-90..+90, North positive). */
	double lon;              /**< Longitude in degrees (-180..+180, East positive). */
	double height_m;         /**< Observer height above sea level in metres (>= 0). */
	enum sunriset_event event;/**< Solar event or twilight preset. */
	double custom_angle_deg; /**< Custom solar angle (-89.9..+89.9, EVENT_CUSTOM). */
	int no_refraction;       /**< Non-zero to omit 34' atmospheric refraction. */
	int tz_offset_sec;       /**< Base UTC offset in seconds (-43200..+50400). */
	struct sunriset_dst dst; /**< Optional manual DST transition rules. */
};

/**
 * @brief Calculated local and UTC time of a rise, set, or transit event.
 */
struct sunriset_time {
	int valid;        /**< Non-zero if the event occurred, 0 otherwise. */
	int hour;         /**< Local hour (0..23). */
	int min;          /**< Local minute (0..59). */
	int sec;          /**< Local second (0..59). */
	int day_offset;   /**< Day shift (-1, 0, +1) relative to requested date. */
	double utc_sec;   /**< Seconds since 00:00:00 UTC of requested date. */
	double local_sec; /**< Seconds since 00:00:00 local time of requested date. */
};

/**
 * @brief Result of a single-day solar calculation.
 */
struct sunriset_result {
	struct sunriset_date date;    /**< Requested calendar date. */
	enum sunriset_status status;  /**< Normal, polar day, or polar night. */
	double zenith_deg;            /**< Effective zenith angle in degrees. */
	struct sunriset_time sunrise; /**< Sunrise or dawn time. */
	struct sunriset_time sunset;  /**< Sunset or dusk time. */
	struct sunriset_time noon;    /**< Local solar noon time. */
	double daylight_sec;          /**< Daylight duration in seconds (0..86400). */
	double night_sec;             /**< Night duration in seconds (86400 - daylight). */
};

/**
 * @brief Calculated solstice or equinox instant.
 */
struct sunriset_season_event {
	enum sunriset_season type;     /**< Solstice or equinox type. */
	struct sunriset_datetime utc;  /**< Event instant in UTC. */
	struct sunriset_datetime local;/**< Event instant in active local time. */
	int64_t utc_epoch;             /**< Unix epoch timestamp in seconds (UTC). */
};

/**
 * @brief Result of a single-day lunar calculation.
 */
struct sunriset_moon_result {
	struct sunriset_date date;     /**< Requested calendar date. */
	double illumination_pct;       /**< Illuminated fraction (0.0..100.0%). */
	double phase_deg;              /**< Phase angle in degrees (0=new, 180=full). */
	int quarter;                   /**< Lunar quarter (1..4 for Q1..Q4). */
	enum sunriset_moon_phase phase;/**< Eight-stage lunar phase classification. */
	enum sunriset_status status;   /**< Normal, always up, or always down. */
	struct sunriset_time moonrise; /**< Moonrise time (valid=0 if absent). */
	struct sunriset_time moonset;  /**< Moonset time (valid=0 if absent). */
};

/**
 * @brief Return the libsunriset version string.
 * @return Static null-terminated semantic version string.
 */
const char *sunriset_version(void);

/**
 * @brief Return a human-readable description for a sunriset error code.
 * @param err Error code from @ref sunriset_err.
 * @return Static null-terminated error string.
 */
const char *sunriset_strerror(int err);

/**
 * @brief Test whether a Gregorian year is a leap year.
 * @param year Gregorian year.
 * @return 1 if @p year is a leap year, 0 otherwise.
 */
int sunriset_is_leap_year(int year);

/**
 * @brief Return the number of days in a given Gregorian month.
 * @param year Gregorian year.
 * @param month Month number (1..12).
 * @return Number of days (28..31), or 0 if @p month is invalid.
 */
int sunriset_days_in_month(int year, int month);

/**
 * @brief Validate a Gregorian calendar date (year 1583..9999).
 * @param d Pointer to date structure.
 * @return 1 if valid, 0 otherwise.
 */
int sunriset_date_valid(const struct sunriset_date *d);

/**
 * @brief Validate a Gregorian date and wall-clock time.
 * @param dt Pointer to datetime structure.
 * @return 1 if valid, 0 otherwise.
 */
int sunriset_datetime_valid(const struct sunriset_datetime *dt);

/**
 * @brief Compare two calendar dates chronologically.
 * @param a First date.
 * @param b Second date.
 * @return -1 if a < b, 0 if a == b, +1 if a > b.
 */
int sunriset_date_cmp(const struct sunriset_date *a,
		      const struct sunriset_date *b);

/**
 * @brief Advance a calendar date in place by one day.
 * @param d Date structure to advance.
 * @return SUNRISET_OK on success, or SUNRISET_ERR_DATE if invalid/overflow.
 */
int sunriset_date_next(struct sunriset_date *d);

/**
 * @brief Compute the Julian Day at 00:00:00 UTC for a calendar date.
 * @param d Pointer to valid calendar date.
 * @return Julian Day number, or NAN if @p d is invalid.
 */
double sunriset_julian_day(const struct sunriset_date *d);

/**
 * @brief Convert a UTC datetime to seconds since 1970-01-01 00:00:00 UTC.
 * @param dt Input datetime.
 * @param epoch_sec Output Unix epoch timestamp in seconds.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_datetime_to_epoch(const struct sunriset_datetime *dt,
			       int64_t *epoch_sec);

/**
 * @brief Convert a Unix epoch timestamp (UTC seconds) to a datetime struct.
 * @param epoch_sec Seconds since 1970-01-01 00:00:00 UTC.
 * @param dt Output datetime structure.
 * @return SUNRISET_OK on success, or SUNRISET_ERR_NULL.
 */
int sunriset_epoch_to_datetime(int64_t epoch_sec,
			       struct sunriset_datetime *dt);

/**
 * @brief Calculate the geographical timezone offset from longitude.
 *
 * Uses standard 15-degree zones centered on multiples of 15 deg
 * (UTC+0 covers [-7.5, +7.5), UTC+1 covers [+7.5, +22.5), etc.).
 *
 * @param lon Longitude in degrees (-180..+180).
 * @return Timezone offset in seconds (multiple of 3600, clamped to [-12h, +12h]).
 */
int sunriset_tz_from_lon(double lon);

/**
 * @brief Validate a manual DST configuration.
 * @param dst DST configuration structure.
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_dst_validate(const struct sunriset_dst *dst, int base_tz_sec);

/**
 * @brief Return the active DST shift in seconds at a given UTC epoch instant.
 * @param dst DST configuration structure.
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @param event_utc_epoch Event instant in UTC seconds since 1970-01-01.
 * @return DST offset in seconds if active, or 0 otherwise.
 */
int sunriset_dst_offset_at(const struct sunriset_dst *dst, int base_tz_sec,
			   int64_t event_utc_epoch);

/**
 * @brief Populate standardized European Union DST rules for a given year.
 *
 * EU Summer Time begins on the last Sunday of March at 01:00 UTC and ends
 * on the last Sunday of October at 01:00 UTC (+01:00 offset), expressed in
 * the appropriate local times for @p base_tz_sec.
 *
 * @param year Gregorian year (1583..9999).
 * @param base_tz_sec Base standard timezone offset in seconds (-43200..+50400).
 * @param dst Output DST configuration structure.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_dst_eu(int year, int base_tz_sec, struct sunriset_dst *dst);

/**
 * @brief Decode a 4-, 6-, or 8-character Maidenhead grid locator to center lat/lon.
 * @param grid Null-terminated Maidenhead locator string (case-insensitive).
 * @param lat Output latitude in decimal degrees.
 * @param lon Output longitude in decimal degrees.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_grid_to_latlon(const char *grid, double *lat, double *lon);

/**
 * @brief Encode decimal latitude/longitude into a Maidenhead grid locator.
 * @param lat Latitude in degrees (-90..+90).
 * @param lon Longitude in degrees (-180..+180).
 * @param precision Locator length: 4, 6, or 8 characters.
 * @param buf Output string buffer.
 * @param buf_size Size of @p buf in bytes (must be >= precision + 1).
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_latlon_to_grid(double lat, double lon, int precision,
			    char *buf, size_t buf_size);

/**
 * @brief Compute the effective solar zenith angle for the given parameters.
 * @param p Calculation parameters.
 * @param zenith_deg Output zenith angle in degrees.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_calc_zenith(const struct sunriset_params *p, double *zenith_deg);

/**
 * @brief Calculate sunrise, sunset, solar noon, and daylight/night length.
 * @param d Target calendar date.
 * @param p Calculation parameters (location, height, event, timezone, DST).
 * @param res Output solar calculation result.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_calc(const struct sunriset_date *d,
		  const struct sunriset_params *p,
		  struct sunriset_result *res);

/**
 * @brief Return the display name for a solstice or equinox event.
 * @param s Season enum value.
 * @return Static null-terminated event name.
 */
const char *sunriset_season_name(enum sunriset_season s);

/**
 * @brief Calculate all four solstices and equinoxes for a given year.
 * @param year Gregorian year (1583..9999).
 * @param tz_offset_sec Base UTC offset in seconds.
 * @param dst Optional manual DST configuration (may be NULL).
 * @param out Array of 4 @ref sunriset_season_event structures to populate.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_seasons_for_year(int year, int tz_offset_sec,
			      const struct sunriset_dst *dst,
			      struct sunriset_season_event out[4]);

/**
 * @brief Return the full display name for a lunar phase.
 * @param phase Lunar phase enum value.
 * @return Static null-terminated phase name.
 */
const char *sunriset_moon_phase_name(enum sunriset_moon_phase phase);

/**
 * @brief Return a short display abbreviation for a lunar phase.
 * @param phase Lunar phase enum value.
 * @return Static null-terminated short phase label.
 */
const char *sunriset_moon_phase_short(enum sunriset_moon_phase phase);

/**
 * @brief Calculate lunar illumination, quarter, phase, moonrise, and moonset.
 * @param d Target calendar date.
 * @param p Calculation parameters (location, height, timezone, DST).
 * @param res Output lunar calculation result.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_moon_calc(const struct sunriset_date *d,
		       const struct sunriset_params *p,
		       struct sunriset_moon_result *res);

#ifdef __cplusplus
}
#endif

#endif /* SUNRISET_H */
