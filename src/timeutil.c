/* SPDX-License-Identifier: MIT */
/**
 * @file timeutil.c
 * @brief Calendar, Julian day, timezone, and manual DST utility functions.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "sunriset.h"
#include "version.h"

/** @brief Number of days per month in a non-leap year. */
static const int days_per_month[12] = {
	31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

/**
 * @brief Return the libsunriset version string from version.h.
 * @return Static null-terminated version string.
 */
const char *sunriset_version(void)
{
	return SUNRISET_VERSION;
}

/**
 * @brief Return a human-readable message for a libsunriset error code.
 * @param err Error code from @ref sunriset_err.
 * @return Static error description string.
 */
const char *sunriset_strerror(int err)
{
	switch (err) {
	case SUNRISET_OK:
		return "success";
	case SUNRISET_ERR_NULL:
		return "null pointer argument";
	case SUNRISET_ERR_RANGE:
		return "value out of valid range";
	case SUNRISET_ERR_DATE:
		return "invalid date or time";
	case SUNRISET_ERR_GRID:
		return "invalid Maidenhead grid locator";
	case SUNRISET_ERR_DST:
		return "invalid DST configuration";
	case SUNRISET_ERR_INVALID:
		return "invalid parameter combination";
	case SUNRISET_ERR_BUFFER:
		return "output buffer too small";
	default:
		return "unknown error";
	}
}

/**
 * @brief Determine whether a Gregorian year is a leap year.
 * @param year Gregorian year.
 * @return 1 if leap year, 0 otherwise.
 */
int sunriset_is_leap_year(int year)
{
	return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

/**
 * @brief Return the number of days in a Gregorian month.
 * @param year Gregorian year.
 * @param month Month number (1..12).
 * @return Number of days, or 0 if @p month is out of range.
 */
int sunriset_days_in_month(int year, int month)
{
	if (month < 1 || month > 12)
		return 0;
	if (month == 2 && sunriset_is_leap_year(year))
		return 29;
	return days_per_month[month - 1];
}

/**
 * @brief Validate a Gregorian calendar date.
 * @param d Date structure to check.
 * @return 1 if valid, 0 otherwise.
 */
int sunriset_date_valid(const struct sunriset_date *d)
{
	int dim;

	if (!d)
		return 0;
	/* 1583 is the first full year of the Gregorian calendar */
	if (d->year < 1583 || d->year > 9999)
		return 0;
	if (d->month < 1 || d->month > 12)
		return 0;
	dim = sunriset_days_in_month(d->year, d->month);
	return d->day >= 1 && d->day <= dim;
}

/**
 * @brief Validate a Gregorian date and wall-clock time.
 * @param dt Datetime structure to check.
 * @return 1 if valid, 0 otherwise.
 */
int sunriset_datetime_valid(const struct sunriset_datetime *dt)
{
	struct sunriset_date d;

	if (!dt)
		return 0;
	d.year = dt->year;
	d.month = dt->month;
	d.day = dt->day;
	if (!sunriset_date_valid(&d))
		return 0;
	if (dt->hour < 0 || dt->hour > 23)
		return 0;
	if (dt->min < 0 || dt->min > 59)
		return 0;
	if (dt->sec < 0 || dt->sec > 59)
		return 0;
	return 1;
}

/**
 * @brief Compare two calendar dates.
 * @param a First date.
 * @param b Second date.
 * @return -1 if a < b, 0 if equal, +1 if a > b.
 */
int sunriset_date_cmp(const struct sunriset_date *a,
		      const struct sunriset_date *b)
{
	if (a->year != b->year)
		return (a->year < b->year) ? -1 : 1;
	if (a->month != b->month)
		return (a->month < b->month) ? -1 : 1;
	if (a->day != b->day)
		return (a->day < b->day) ? -1 : 1;
	return 0;
}

/**
 * @brief Advance a calendar date by one day.
 * @param d Date structure to increment in place.
 * @return SUNRISET_OK on success, or SUNRISET_ERR_DATE on error.
 */
int sunriset_date_next(struct sunriset_date *d)
{
	int dim;

	if (!sunriset_date_valid(d))
		return SUNRISET_ERR_DATE;

	dim = sunriset_days_in_month(d->year, d->month);
	if (d->day < dim) {
		d->day++;
	} else {
		d->day = 1;
		if (d->month < 12) {
			d->month++;
		} else {
			if (d->year >= 9999)
				return SUNRISET_ERR_DATE;
			d->month = 1;
			d->year++;
		}
	}
	return SUNRISET_OK;
}

/**
 * @brief Decrement a calendar date by one day.
 * @param d Date structure to decrement in place.
 * @return SUNRISET_OK on success, or SUNRISET_ERR_DATE on error.
 */
int sunriset_date_prev(struct sunriset_date *d)
{
	if (!sunriset_date_valid(d))
		return SUNRISET_ERR_DATE;

	if (d->day > 1) {
		d->day--;
	} else {
		if (d->month > 1) {
			d->month--;
			d->day = sunriset_days_in_month(d->year, d->month);
		} else {
			if (d->year <= 1583)
				return SUNRISET_ERR_DATE;
			d->year--;
			d->month = 12;
			d->day = 31;
		}
	}
	return SUNRISET_OK;
}

/**
 * @brief Convert a Gregorian civil date to days since 1970-01-01.
 *
 * Uses Howard Hinnant's proleptic Gregorian algorithm.
 *
 * @param y Year.
 * @param m Month (1..12).
 * @param d Day (1..31).
 * @return Signed day count relative to 1970-01-01.
 */
static int64_t days_from_civil(int y, int m, int d)
{
	int64_t era, yoe, doy, doe;

	/*
	 * Shift Jan/Feb to the end of the previous year so Feb 29 becomes the
	 * final day of the year. 719468 is the day count from 0000-03-01 to
	 * 1970-01-01; 146097 is the exact number of days in a 400-year era.
	 */
	if (m <= 2)
		y--;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = (int64_t)y - era * 400;
	doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + doe - 719468;
}

/**
 * @brief Convert days since 1970-01-01 back to a Gregorian civil date.
 * @param z Signed day count relative to 1970-01-01.
 * @param y Output year.
 * @param m Output month (1..12).
 * @param d Output day (1..31).
 */
static void civil_from_days(int64_t z, int *y, int *m, int *d)
{
	int64_t era, doe, yoe, doy, mp;

	z += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	*y = (int)(yoe + era * 400);
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	*d = (int)(doy - (153 * mp + 2) / 5 + 1);
	*m = (int)(mp + (mp < 10 ? 3 : -9));
	if (*m <= 2)
		(*y)++;
}

/**
 * @brief Compute the Julian Day at 00:00:00 UTC for a calendar date.
 * @param d Valid Gregorian date.
 * @return Julian Day number, or NAN if invalid.
 */
double sunriset_julian_day(const struct sunriset_date *d)
{
	int64_t days;

	if (!sunriset_date_valid(d))
		return NAN;
	/* 1970-01-01 00:00:00 UTC is JD 2440587.5 */
	days = days_from_civil(d->year, d->month, d->day);
	return (double)days + 2440587.5;
}

/**
 * @brief Convert a UTC datetime to Unix epoch seconds.
 * @param dt Input datetime.
 * @param epoch_sec Output seconds since 1970-01-01 00:00:00 UTC.
 * @return SUNRISET_OK on success, or negative error code.
 */
int sunriset_datetime_to_epoch(const struct sunriset_datetime *dt,
			       int64_t *epoch_sec)
{
	int64_t days;

	if (!dt || !epoch_sec)
		return SUNRISET_ERR_NULL;
	if (!sunriset_datetime_valid(dt))
		return SUNRISET_ERR_DATE;

	days = days_from_civil(dt->year, dt->month, dt->day);
	*epoch_sec = days * 86400 + (int64_t)dt->hour * 3600 +
		     (int64_t)dt->min * 60 + (int64_t)dt->sec;
	return SUNRISET_OK;
}

/**
 * @brief Convert Unix epoch seconds to a UTC datetime structure.
 * @param epoch_sec Seconds since 1970-01-01 00:00:00 UTC.
 * @param dt Output datetime structure.
 * @return SUNRISET_OK on success, or SUNRISET_ERR_NULL.
 */
int sunriset_epoch_to_datetime(int64_t epoch_sec,
			       struct sunriset_datetime *dt)
{
	int64_t days, rem;

	if (!dt)
		return SUNRISET_ERR_NULL;

	/*
	 * C integer division truncates toward zero; adjust negative remainders
	 * to floor division so pre-1970 timestamps keep time-of-day in [0, 86400).
	 */
	days = epoch_sec / 86400;
	rem = epoch_sec % 86400;
	if (rem < 0) {
		rem += 86400;
		days--;
	}

	civil_from_days(days, &dt->year, &dt->month, &dt->day);
	dt->hour = (int)(rem / 3600);
	dt->min = (int)((rem % 3600) / 60);
	dt->sec = (int)(rem % 60);
	return SUNRISET_OK;
}

/**
 * @brief Calculate geographical timezone offset in seconds from longitude.
 * @param lon Longitude in degrees (-180..+180).
 * @return Timezone offset in seconds (-43200..+43200).
 */
int sunriset_tz_from_lon(double lon)
{
	int tz_hours;

	if (isnan(lon))
		return 0;
	if (lon <= -180.0)
		return -12 * 3600;
	if (lon >= 180.0)
		return 12 * 3600;

	tz_hours = (int)floor((lon + 7.5) / 15.0);
	if (tz_hours < -12)
		tz_hours = -12;
	if (tz_hours > 12)
		tz_hours = 12;
	return tz_hours * 3600;
}

/**
 * @brief Validate a manual DST transition configuration.
 * @param dst DST configuration structure.
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @return SUNRISET_OK if valid, or negative error code.
 */
int sunriset_dst_validate(const struct sunriset_dst *dst, int base_tz_sec)
{
	int64_t start_utc, end_utc;
	int err;

	if (!dst)
		return SUNRISET_ERR_NULL;
	if (!dst->enabled)
		return SUNRISET_OK;

	if (dst->offset_sec < 60 || dst->offset_sec > 7200)
		return SUNRISET_ERR_DST;

	err = sunriset_datetime_to_epoch(&dst->start, &start_utc);
	if (err != SUNRISET_OK)
		return SUNRISET_ERR_DST;
	err = sunriset_datetime_to_epoch(&dst->end, &end_utc);
	if (err != SUNRISET_OK)
		return SUNRISET_ERR_DST;

	/* dst->start is in base standard time; dst->end is in active DST wall time */
	start_utc -= base_tz_sec;
	end_utc -= (base_tz_sec + dst->offset_sec);
	if (start_utc == end_utc)
		return SUNRISET_ERR_DST;

	return SUNRISET_OK;
}

/**
 * @brief Return the active manual DST offset at a given UTC epoch instant.
 * @param dst DST configuration structure.
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @param event_utc_epoch Event instant in UTC seconds since 1970-01-01.
 * @return Active DST offset in seconds, or 0 if standard time applies.
 */
int sunriset_dst_offset_at(const struct sunriset_dst *dst, int base_tz_sec,
			   int64_t event_utc_epoch)
{
	int64_t start_utc, end_utc;

	if (!dst || !dst->enabled)
		return 0;
	if (sunriset_datetime_to_epoch(&dst->start, &start_utc) != SUNRISET_OK)
		return 0;
	if (sunriset_datetime_to_epoch(&dst->end, &end_utc) != SUNRISET_OK)
		return 0;

	/* dst->start is in base standard time; dst->end is in active DST wall time */
	start_utc -= base_tz_sec;
	end_utc -= (base_tz_sec + dst->offset_sec);
	if (start_utc == end_utc)
		return 0;

	if (start_utc < end_utc) {
		/* Northern Hemisphere */
		if (event_utc_epoch >= start_utc && event_utc_epoch < end_utc)
			return dst->offset_sec;
	} else {
		/* Southern Hemisphere wrap-around */
		if (event_utc_epoch < end_utc || event_utc_epoch >= start_utc)
			return dst->offset_sec;
	}
	return 0;
}

/**
 * @brief Find the day-of-month of the last Sunday in a 31-day month.
 * @param year Gregorian year.
 * @param month Month with 31 days (e.g. 3 for March, 10 for October).
 * @return Day of month (25..31).
 */
static int last_sunday_31(int year, int month)
{
	int64_t days = days_from_civil(year, month, 31);
	/* 1970-01-01 was Thursday (4 with Sunday=0) */
	int dow = (int)((days + 4) % 7);

	if (dow < 0)
		dow += 7;
	return 31 - dow;
}

/**
 * @brief Populate standardized European Union DST rules for a given year.
 *
 * EU Summer Time begins on the last Sunday of March at 01:00 UTC and ends
 * on the last Sunday of October at 01:00 UTC (+01:00 offset).
 *
 * @param year Gregorian year (1583..9999).
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @param dst Output DST configuration structure.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_dst_eu(int year, int base_tz_sec, struct sunriset_dst *dst)
{
	struct sunriset_datetime start_u, end_u;
	int64_t start_ep, end_ep;
	int err;

	if (!dst)
		return SUNRISET_ERR_NULL;
	if (year < 1583 || year > 9999)
		return SUNRISET_ERR_RANGE;
	if (base_tz_sec < -43200 || base_tz_sec > 50400)
		return SUNRISET_ERR_RANGE;

	start_u = (struct sunriset_datetime){
		year, 3, last_sunday_31(year, 3), 1, 0, 0
	};
	end_u = (struct sunriset_datetime){
		year, 10, last_sunday_31(year, 10), 1, 0, 0
	};

	err = sunriset_datetime_to_epoch(&start_u, &start_ep);
	if (err != SUNRISET_OK)
		return err;
	err = sunriset_datetime_to_epoch(&end_u, &end_ep);
	if (err != SUNRISET_OK)
		return err;

	dst->enabled = 1;
	dst->offset_sec = 3600;
	/* Store start in standard time and end in DST wall time for sunriset_dst_offset_at() */
	sunriset_epoch_to_datetime(start_ep + base_tz_sec, &dst->start);
	sunriset_epoch_to_datetime(end_ep + base_tz_sec + dst->offset_sec,
				   &dst->end);
	return SUNRISET_OK;
}

/**
 * @brief Find the day-of-month of the nth Sunday (1-based) in a month.
 * @param year Gregorian year.
 * @param month Month (1..12).
 * @param nth 1 for first Sunday, 2 for second Sunday, etc.
 * @return Day of month (1..31).
 */
static int nth_sunday(int year, int month, int nth)
{
	int64_t days = days_from_civil(year, month, 1);
	int dow = (int)((days + 4) % 7);
	int first_sun;

	if (dow < 0)
		dow += 7;
	first_sun = 1 + ((7 - dow) % 7);
	return first_sun + (nth - 1) * 7;
}

/**
 * @brief Populate standardized US/North American DST rules for a given year.
 *
 * US DST begins on the 2nd Sunday of March at 02:00 local standard time
 * and ends on the 1st Sunday of November at 02:00 local DST time (+01:00).
 *
 * @param year Gregorian year (1583..9999).
 * @param base_tz_sec Base standard timezone offset in seconds.
 * @param dst Output DST configuration structure.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_dst_us(int year, int base_tz_sec, struct sunriset_dst *dst)
{
	if (!dst)
		return SUNRISET_ERR_NULL;
	if (year < 1583 || year > 9999)
		return SUNRISET_ERR_RANGE;
	if (base_tz_sec < -43200 || base_tz_sec > 50400)
		return SUNRISET_ERR_RANGE;

	dst->enabled = 1;
	dst->offset_sec = 3600;
	dst->start = (struct sunriset_datetime){
		year, 3, nth_sunday(year, 3, 2), 2, 0, 0
	};
	dst->end = (struct sunriset_datetime){
		year, 11, nth_sunday(year, 11, 1), 2, 0, 0
	};
	return SUNRISET_OK;
}
