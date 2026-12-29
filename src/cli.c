/* SPDX-License-Identifier: MIT */
/**
 * @file cli.c
 * @brief Custom CLI argument parser and input validation.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"
#include "version.h"

/**
 * @brief Case-insensitive ASCII string equality check.
 * @param a First string.
 * @param b Second string.
 * @return 1 if equal, 0 otherwise.
 */
static int str_eq_ci(const char *a, const char *b)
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
 * @brief Expand a two-digit year using the 00-69 -> 2000s / 70-99 -> 1900s pivot.
 * @param yy Two-digit year (0..99).
 * @return Four-digit Gregorian year.
 */
static int pivot_year(int yy)
{
	return (yy <= 69) ? (2000 + yy) : (1900 + yy);
}

/**
 * @brief Parse an exact-length unsigned decimal integer.
 * @param s Input character sequence.
 * @param len Number of digits to parse.
 * @param out Output integer value.
 * @return 0 on success, -1 on non-digit characters.
 */
static int parse_int_exact(const char *s, size_t len, int *out)
{
	int val = 0;
	size_t i;

	/* Cap at 9 digits to stay within signed 32-bit int without overflow */
	if (len == 0 || len > 9)
		return -1;
	for (i = 0; i < len; i++) {
		if (!isdigit((unsigned char)s[i]))
			return -1;
		val = val * 10 + (s[i] - '0');
	}
	*out = val;
	return 0;
}

/**
 * @brief Parse a date string in YYYY-MM-DD, YYYYMMDD, YYMMDD, DD-MM-YY, or MM/DD/YY format.
 * @param s Input date string.
 * @param d Output validated date structure.
 * @return 0 on success, -1 on parse or calendar validation error.
 */
static int parse_date(const char *s, struct sunriset_date *d)
{
	size_t len = strlen(s);
	int a, b, c;

	if (len == 10 && s[4] == '-' && s[7] == '-') {
		/* YYYY-MM-DD */
		if (parse_int_exact(s, 4, &a) ||
		    parse_int_exact(s + 5, 2, &b) ||
		    parse_int_exact(s + 8, 2, &c))
			return -1;
		d->year = a;
		d->month = b;
		d->day = c;
	} else if (len == 8 && s[2] == '-' && s[5] == '-') {
		/* DD-MM-YY */
		if (parse_int_exact(s, 2, &a) ||
		    parse_int_exact(s + 3, 2, &b) ||
		    parse_int_exact(s + 6, 2, &c))
			return -1;
		d->day = a;
		d->month = b;
		d->year = pivot_year(c);
	} else if (len == 8 && s[2] == '/' && s[5] == '/') {
		/* MM/DD/YY */
		if (parse_int_exact(s, 2, &a) ||
		    parse_int_exact(s + 3, 2, &b) ||
		    parse_int_exact(s + 6, 2, &c))
			return -1;
		d->month = a;
		d->day = b;
		d->year = pivot_year(c);
	} else if (len == 8) {
		/* YYYYMMDD */
		if (parse_int_exact(s, 4, &a) ||
		    parse_int_exact(s + 4, 2, &b) ||
		    parse_int_exact(s + 6, 2, &c))
			return -1;
		d->year = a;
		d->month = b;
		d->day = c;
	} else if (len == 6) {
		/* YYMMDD */
		if (parse_int_exact(s, 2, &a) ||
		    parse_int_exact(s + 2, 2, &b) ||
		    parse_int_exact(s + 4, 2, &c))
			return -1;
		d->year = pivot_year(a);
		d->month = b;
		d->day = c;
	} else {
		return -1;
	}

	return sunriset_date_valid(d) ? 0 : -1;
}

/**
 * @brief Parse a DST datetime string (YYYY-MM-DDTHH:MM[:SS] or space-separated).
 * @param s Input datetime string.
 * @param dt Output validated datetime structure.
 * @return 0 on success, -1 on invalid format or date/time.
 */
static int parse_datetime(const char *s, struct sunriset_datetime *dt)
{
	size_t len = strlen(s);
	int sec = 0;

	/* YYYY-MM-DDTHH:MM[:SS] or YYYY-MM-DD HH:MM[:SS] */
	if (len != 16 && len != 19)
		return -1;
	if (s[4] != '-' || s[7] != '-' ||
	    (s[10] != 'T' && s[10] != 't' && s[10] != ' ') ||
	    s[13] != ':')
		return -1;
	if (len == 19 && s[16] != ':')
		return -1;

	if (parse_int_exact(s, 4, &dt->year) ||
	    parse_int_exact(s + 5, 2, &dt->month) ||
	    parse_int_exact(s + 8, 2, &dt->day) ||
	    parse_int_exact(s + 11, 2, &dt->hour) ||
	    parse_int_exact(s + 14, 2, &dt->min))
		return -1;

	if (len == 19 && parse_int_exact(s + 17, 2, &sec))
		return -1;
	dt->sec = sec;

	return sunriset_datetime_valid(dt) ? 0 : -1;
}

/**
 * @brief Parse a single month token (1-12, 01-12, or JAN-DEC).
 * @param s Input month string.
 * @param out Output month number (1..12).
 * @return 0 on success, -1 on invalid month.
 */
static int parse_month(const char *s, int *out)
{
	static const char *const names[12] = {
		"jan", "feb", "mar", "apr", "may", "jun",
		"jul", "aug", "sep", "oct", "nov", "dec"
	};
	size_t len = strlen(s);
	int val, i;

	if ((len == 1 || len == 2) &&
	    parse_int_exact(s, len, &val) == 0 && val >= 1 && val <= 12) {
		*out = val;
		return 0;
	}
	for (i = 0; i < 12; i++) {
		if (str_eq_ci(s, names[i])) {
			*out = i + 1;
			return 0;
		}
	}
	return -1;
}

/**
 * @brief Parse a comma-separated list of unique months.
 * @param s Input comma-separated month list.
 * @param months Output array of month numbers (1..12).
 * @param num_months Output count of parsed months.
 * @return 0 on success, -1 on invalid or duplicate month.
 */
static int parse_month_list(const char *s, int months[12], int *num_months)
{
	int seen[13];
	int count = 0;
	const char *p = s;

	memset(seen, 0, sizeof(seen));
	if (!s || *s == '\0')
		return -1;

	while (*p) {
		const char *comma = strchr(p, ',');
		size_t len = comma ? (size_t)(comma - p) : strlen(p);
		char tok[16];
		int m;

		if (len == 0 || len >= sizeof(tok))
			return -1;
		memcpy(tok, p, len);
		tok[len] = '\0';

		if (parse_month(tok, &m) != 0 || seen[m] || count >= 12)
			return -1;
		seen[m] = 1;
		months[count++] = m;

		if (!comma)
			break;
		p = comma + 1;
		if (*p == '\0')
			return -1;
	}

	if (count == 0)
		return -1;
	*num_months = count;
	return 0;
}

/**
 * @brief Parse a 2- or 4-digit Gregorian year.
 * @param s Input year string.
 * @param out Output four-digit year (1583..9999).
 * @return 0 on success, -1 on invalid year.
 */
static int parse_year(const char *s, int *out)
{
	size_t len = strlen(s);
	int val;

	if (len != 2 && len != 4)
		return -1;
	if (parse_int_exact(s, len, &val) != 0)
		return -1;
	if (len == 2)
		val = pivot_year(val);
	if (val < 1583 || val > 9999)
		return -1;
	*out = val;
	return 0;
}

/**
 * @brief Parse a DMS coordinate (e.g. 60d30'00"N, 60°30'00"N, 60:30:00N).
 * @param s Input string.
 * @param is_lat Non-zero for latitude, 0 for longitude.
 * @param out Output decimal degrees.
 * @return 0 on success, -1 if not valid DMS.
 */
static int parse_dms_coord(const char *s, int is_lat, double *out)
{
	const char *p = s;
	char *end = NULL;
	int neg = 0, has_sign = 0;
	double deg, min = 0.0, sec = 0.0, val;
	double limit = is_lat ? 90.0 : 180.0;
	int found_sep = 0;

	if (*p == '-') {
		neg = 1;
		has_sign = 1;
		p++;
	} else if (*p == '+') {
		has_sign = 1;
		p++;
	}

	if (!isdigit((unsigned char)*p))
		return -1;
	errno = 0;
	deg = strtod(p, &end);
	if (errno != 0 || end == p || isnan(deg) || isinf(deg))
		return -1;
	p = end;

	/* Degree delimiter: d/D, ':', or UTF-8 degree sign U+00B0 (0xC2 0xB0) */
	if (*p == 'd' || *p == 'D' || *p == ':') {
		found_sep = 1;
		p++;
	} else if ((unsigned char)p[0] == 0xC2 && (unsigned char)p[1] == 0xB0) {
		found_sep = 1;
		p += 2;
	} else {
		return -1;
	}

	if (!found_sep)
		return -1;

	/* Optional minutes */
	if (isdigit((unsigned char)*p)) {
		errno = 0;
		min = strtod(p, &end);
		if (errno != 0 || end == p || min < 0.0 || min >= 60.0)
			return -1;
		p = end;
		if (*p == '\'' || *p == 'm' || *p == 'M' || *p == ':')
			p++;
	}

	/* Optional seconds */
	if (isdigit((unsigned char)*p)) {
		errno = 0;
		sec = strtod(p, &end);
		if (errno != 0 || end == p || sec < 0.0 || sec >= 60.0)
			return -1;
		p = end;
		if (*p == '"' || *p == 's' || *p == 'S')
			p++;
	}

	/* Optional compass suffix */
	if (*p != '\0') {
		char suf = (char)toupper((unsigned char)*p);

		if (p[1] != '\0' || has_sign)
			return -1;
		if (is_lat && (suf == 'N' || suf == 'S')) {
			if (suf == 'S')
				neg = 1;
		} else if (!is_lat && (suf == 'E' || suf == 'W')) {
			if (suf == 'W')
				neg = 1;
		} else {
			return -1;
		}
	}

	val = deg + min / 60.0 + sec / 3600.0;
	if (neg)
		val = -val;
	if (val < -limit || val > limit)
		return -1;
	*out = val;
	return 0;
}

/**
 * @brief Parse a decimal or DMS latitude/longitude with optional N/S/E/W suffix.
 * @param s Input coordinate string.
 * @param is_lat Non-zero for latitude (N/S, +-90), 0 for longitude (E/W, +-180).
 * @param out Output coordinate in decimal degrees.
 * @return 0 on success, -1 on invalid value or conflicting sign/suffix.
 */
int cli_parse_coord(const char *s, int is_lat, double *out)
{
	char *end = NULL;
	double val;
	double limit = is_lat ? 90.0 : 180.0;

	if (!s || *s == '\0' || isspace((unsigned char)*s))
		return -1;

	/* Try DMS format first if it contains degree markers */
	if (parse_dms_coord(s, is_lat, out) == 0)
		return 0;

	errno = 0;
	val = strtod(s, &end);
	if (errno != 0 || end == s || isnan(val) || isinf(val))
		return -1;

	if (*end != '\0') {
		char suf = (char)toupper((unsigned char)*end);

		if (end[1] != '\0' || s[0] == '-' || s[0] == '+' || val < 0.0)
			return -1;
		if (is_lat && (suf == 'N' || suf == 'S')) {
			if (suf == 'S')
				val = -val;
		} else if (!is_lat && (suf == 'E' || suf == 'W')) {
			if (suf == 'W')
				val = -val;
		} else {
			return -1;
		}
	}

	if (val < -limit || val > limit)
		return -1;
	*out = val;
	return 0;
}

/**
 * @brief Parse a non-negative height value with optional unit (m, k/km, ft, mi).
 * @param s Input height string.
 * @param out_m Output height converted to metres.
 * @return 0 on success, -1 on invalid number or unit.
 */
int cli_parse_height(const char *s, double *out_m)
{
	char *end = NULL;
	double val, factor = 1.0;

	if (!s || *s == '\0' || isspace((unsigned char)*s))
		return -1;

	errno = 0;
	val = strtod(s, &end);
	if (errno != 0 || end == s || isnan(val) || isinf(val) || val < 0.0)
		return -1;

	if (*end != '\0') {
		if (str_eq_ci(end, "m"))
			factor = 1.0;
		else if (str_eq_ci(end, "k") || str_eq_ci(end, "km"))
			factor = 1000.0;
		else if (str_eq_ci(end, "ft"))
			factor = 0.3048;
		else if (str_eq_ci(end, "mi"))
			factor = 1609.344;
		else
			return -1;
	}

	val *= factor;
	if (isnan(val) || isinf(val))
		return -1;

	*out_m = val;
	return 0;
}

/**
 * @brief Parse a UTC or DST offset string ([+-]HH[:MM] or [+-]HHMM).
 * @param s Input offset string.
 * @param allow_neg Non-zero to allow negative offsets.
 * @param min_sec Minimum allowed offset in seconds.
 * @param max_sec Maximum allowed offset in seconds.
 * @param out_sec Output offset in seconds.
 * @return 0 on success, -1 on invalid format or out-of-range value.
 */
int cli_parse_tz_offset(const char *s, int allow_neg, int min_sec,
			int max_sec, int *out_sec)
{
	int sign = 1;
	int hh = 0, mm = 0;
	size_t len;
	int total;

	if (!s || *s == '\0')
		return -1;
	if (*s == '+') {
		s++;
	} else if (*s == '-') {
		if (!allow_neg)
			return -1;
		sign = -1;
		s++;
	}

	len = strlen(s);
	if (len == 1 || len == 2) {
		if (parse_int_exact(s, len, &hh) != 0)
			return -1;
	} else if (len == 4 && s[1] == ':') {
		if (parse_int_exact(s, 1, &hh) ||
		    parse_int_exact(s + 2, 2, &mm))
			return -1;
	} else if (len == 5 && s[2] == ':') {
		if (parse_int_exact(s, 2, &hh) ||
		    parse_int_exact(s + 3, 2, &mm))
			return -1;
	} else if (len == 4) {
		if (parse_int_exact(s, 2, &hh) ||
		    parse_int_exact(s + 2, 2, &mm))
			return -1;
	} else {
		return -1;
	}

	if (mm < 0 || mm > 59 || hh > 23)
		return -1;

	total = sign * (hh * 3600 + mm * 60);
	if (total < min_sec || total > max_sec)
		return -1;

	*out_sec = total;
	return 0;
}

/**
 * @brief Parse a single output column name (case-insensitive).
 * @param tok Column name token without leading +/- prefix.
 * @param col Output column identifier.
 * @return 0 on success, -1 on unknown column name.
 */
static int parse_col_name(const char *tok, enum cli_col *col)
{
	if (!tok || *tok == '\0')
		return -1;
	if (str_eq_ci(tok, "date"))
		*col = COL_DATE;
	else if (str_eq_ci(tok, "sunrise") || str_eq_ci(tok, "dawn"))
		*col = COL_SUNRISE;
	else if (str_eq_ci(tok, "sunset") || str_eq_ci(tok, "dusk"))
		*col = COL_SUNSET;
	else if (str_eq_ci(tok, "noon"))
		*col = COL_NOON;
	else if (str_eq_ci(tok, "daylight"))
		*col = COL_DAYLIGHT;
	else if (str_eq_ci(tok, "night"))
		*col = COL_NIGHT;
	else if (str_eq_ci(tok, "moonrise"))
		*col = COL_MOONRISE;
	else if (str_eq_ci(tok, "moonset"))
		*col = COL_MOONSET;
	else if (str_eq_ci(tok, "moon"))
		*col = COL_MOON;
	else if (str_eq_ci(tok, "sunrise_az") || str_eq_ci(tok, "dawn_az"))
		*col = COL_SUNRISE_AZ;
	else if (str_eq_ci(tok, "sunset_az") || str_eq_ci(tok, "dusk_az"))
		*col = COL_SUNSET_AZ;
	else if (str_eq_ci(tok, "noon_el") || str_eq_ci(tok, "max_el"))
		*col = COL_NOON_EL;
	else if (str_eq_ci(tok, "delta"))
		*col = COL_DELTA;
	else if (str_eq_ci(tok, "bar"))
		*col = COL_BAR;
	else if (str_eq_ci(tok, "status"))
		*col = COL_STATUS;
	else
		return -1;
	return 0;
}

/**
 * @brief Populate the default output column list for the current options.
 * @param opts Parsed options (uses include_moon and format).
 * @param cols Output column array.
 * @param num_cols Output column count.
 */
static void cli_default_columns(const struct cli_opts *opts,
				enum cli_col cols[CLI_MAX_COLS], int *num_cols)
{
	int n = 0;

	cols[n++] = COL_DATE;
	cols[n++] = COL_SUNRISE;
	cols[n++] = COL_SUNSET;
	cols[n++] = COL_DAYLIGHT;
	cols[n++] = COL_NIGHT;
	if (opts->include_moon) {
		cols[n++] = COL_MOONRISE;
		cols[n++] = COL_MOONSET;
		cols[n++] = COL_MOON;
	}
	if (opts->format != FMT_TABLE)
		cols[n++] = COL_STATUS;
	*num_cols = n;
}

/**
 * @brief Parse or modify a comma-separated list of output column names.
 *
 * When @p s begins with '+' or '-', columns are added to or removed from the
 * existing @p cols array in place. A leading '+' or '-' applies to subsequent
 * unprefixed items until another '+' or '-' is specified. Without a leading
 * '+' or '-', @p cols is replaced with the listed unique columns.
 *
 * @param s Input column list or modifier string.
 * @param cols Input/output ordered array of @ref cli_col identifiers.
 * @param num_cols Input/output number of selected columns.
 * @return 0 on success, -1 on syntax error, unknown/duplicate column, or empty result.
 */
int cli_parse_columns(const char *s, enum cli_col cols[CLI_MAX_COLS],
		      int *num_cols)
{
	const char *p = s;

	if (!s || *s == '\0' || !cols || !num_cols)
		return -1;

	if (s[0] == '+' || s[0] == '-') {
		/* Modify a temporary copy so invalid tokens leave cols unchanged */
		enum cli_col tmp[CLI_MAX_COLS];
		int count = *num_cols;
		char op = s[0]; /* Sticky op applies to following unprefixed items */

		if (count < 0 || count > CLI_MAX_COLS)
			return -1;
		if (count > 0)
			memcpy(tmp, cols, (size_t)count * sizeof(tmp[0]));

		while (*p) {
			const char *comma = strchr(p, ',');
			size_t len = comma ? (size_t)(comma - p) : strlen(p);
			char tok[32];
			const char *name;
			enum cli_col col;
			int idx, found = -1;

			if (len == 0 || len >= sizeof(tok))
				return -1;
			memcpy(tok, p, len);
			tok[len] = '\0';

			if (tok[0] == '+' || tok[0] == '-') {
				op = tok[0];
				name = tok + 1;
			} else {
				name = tok;
			}

			if (parse_col_name(name, &col) != 0)
				return -1;

			for (idx = 0; idx < count; idx++) {
				if (tmp[idx] == col) {
					found = idx;
					break;
				}
			}

			if (op == '+') {
				if (found < 0) {
					if (count >= CLI_MAX_COLS)
						return -1;
					tmp[count++] = col;
				}
			} else {
				if (found >= 0) {
					for (idx = found; idx + 1 < count; idx++)
						tmp[idx] = tmp[idx + 1];
					count--;
				}
			}

			if (!comma)
				break;
			p = comma + 1;
			if (*p == '\0')
				return -1;
		}

		/* At least one output column must remain active */
		if (count == 0)
			return -1;
		memcpy(cols, tmp, (size_t)count * sizeof(cols[0]));
		*num_cols = count;
		return 0;
	}

	{
		int seen[CLI_MAX_COLS];
		int count = 0;

		memset(seen, 0, sizeof(seen));
		while (*p) {
			const char *comma = strchr(p, ',');
			size_t len = comma ? (size_t)(comma - p) : strlen(p);
			char tok[32];
			enum cli_col col;

			if (len == 0 || len >= sizeof(tok))
				return -1;
			memcpy(tok, p, len);
			tok[len] = '\0';

			if (parse_col_name(tok, &col) != 0)
				return -1;

			if (seen[col] || count >= CLI_MAX_COLS)
				return -1;
			seen[col] = 1;
			cols[count++] = col;

			if (!comma)
				break;
			p = comma + 1;
			if (*p == '\0')
				return -1;
		}

		/* At least one output column must remain active */
		if (count == 0)
			return -1;
		*num_cols = count;
		return 0;
	}
}

/**
 * @brief Apply a column list or +/- modifier string to @p opts.
 * @param opts Options structure to update.
 * @param s Input column list or modifier string.
 * @return 0 on success, -1 on error.
 */
int cli_apply_columns(struct cli_opts *opts, const char *s)
{
	enum cli_col base[CLI_MAX_COLS];
	int count;

	if (!opts || !s || *s == '\0')
		return -1;

	if (s[0] == '+' || s[0] == '-') {
		if (opts->has_cols) {
			count = opts->num_cols;
			if (count > 0)
				memcpy(base, opts->cols,
				       (size_t)count * sizeof(base[0]));
		} else {
			cli_default_columns(opts, base, &count);
		}
		if (cli_parse_columns(s, base, &count) != 0)
			return -1;
		memcpy(opts->cols, base, (size_t)count * sizeof(opts->cols[0]));
		opts->num_cols = count;
		opts->has_cols = 1;
		return 0;
	}

	if (cli_parse_columns(s, opts->cols, &opts->num_cols) != 0)
		return -1;
	opts->has_cols = 1;
	return 0;
}

/**
 * @brief Parse a time-of-day string (HH:MM or HH:MM:SS).
 * @param s Input string.
 * @param hh Output hour (0..23).
 * @param mm Output minute (0..59).
 * @param ss Output second (0..59).
 * @return 0 on success, -1 on error.
 */
static int parse_time_of_day(const char *s, int *hh, int *mm, int *ss)
{
	size_t len = strlen(s);
	int h = 0, m = 0, sec = 0;

	if (len != 5 && len != 8)
		return -1;
	if (s[2] != ':')
		return -1;
	if (len == 8 && s[5] != ':')
		return -1;
	if (parse_int_exact(s, 2, &h) != 0 ||
	    parse_int_exact(s + 3, 2, &m) != 0)
		return -1;
	if (len == 8 && parse_int_exact(s + 6, 2, &sec) != 0)
		return -1;
	if (h < 0 || h > 23 || m < 0 || m > 59 || sec < 0 || sec > 59)
		return -1;
	*hh = h;
	*mm = m;
	*ss = sec;
	return 0;
}

/**
 * @brief Parse a DX target string (Maidenhead grid or "lat,lon").
 * @param s Input target string.
 * @param lat Output latitude.
 * @param lon Output longitude.
 * @param grid Output 6-char grid buffer.
 * @param grid_sz Size of @p grid buffer.
 * @return 0 on success, -1 on error.
 */
static int parse_dx_target(const char *s, double *lat, double *lon,
			   char *grid, size_t grid_sz)
{
	const char *comma = strchr(s, ',');

	if (comma) {
		char lat_s[64];
		size_t llen = (size_t)(comma - s);

		if (llen == 0 || llen >= sizeof(lat_s))
			return -1;
		memcpy(lat_s, s, llen);
		lat_s[llen] = '\0';
		if (cli_parse_coord(lat_s, 1, lat) != 0 ||
		    cli_parse_coord(comma + 1, 0, lon) != 0)
			return -1;
		sunriset_latlon_to_grid(*lat, *lon, 6, grid, grid_sz);
		return 0;
	}

	if (strlen(s) >= grid_sz)
		return -1;
	if (sunriset_grid_to_latlon(s, lat, lon) != SUNRISET_OK)
		return -1;
	strcpy(grid, s);
	return 0;
}

/**
 * @brief Retrieve the value for a CLI option from either --opt=val or next argv.
 * @param argc Total argument count.
 * @param argv Argument vector.
 * @param idx Pointer to current argument index (incremented if next argv consumed).
 * @param eq Pointer to '=' inside current argument, or NULL.
 * @return Pointer to option value string, or NULL if missing.
 */
static const char *take_arg(int argc, char **argv, int *idx, const char *eq)
{
	if (eq)
		return eq + 1;
	if (*idx + 1 >= argc)
		return NULL;
	(*idx)++;
	return argv[*idx];
}

/**
 * @brief Print command-line usage instructions to stdout.
 */
void cli_print_usage(void)
{
	printf("Sunriset v%s\n"
	       "Usage:\n"
	       "  sunriset --lat <deg> --long <deg> [DATE OPTIONS] [OPTIONS]\n"
	       "  sunriset --grid <locator> [DATE OPTIONS] [OPTIONS]\n\n"
	       "Location options (or set ~/.config/sunriset/config / SUNRISET_GRID):\n"
	       "  --lat <deg>               Latitude (-90..90, N/S suffix, or DMS 60d30'00\"N)\n"
	       "  --long, --lon <deg>       Longitude (-180..180, E/W suffix, or DMS)\n"
	       "  -g, --grid <loc>          Maidenhead grid locator (4/6/8 chars)\n"
	       "  --dx <grid|lat,lon>       DX target for path bearings & greyline overlap\n"
	       "  --greyline-window <min>   Greyline half-window in minutes (default: 30)\n\n"
	       "Date options (default: today):\n"
	       "  -d, --date <date>         Single day (YYYY-MM-DD, YYYYMMDD, YYMMDD, DD-MM-YY, MM/DD/YY)\n"
	       "  --date-start <date>       Range start date\n"
	       "  --date-end <date>         Range end date (default: today)\n"
	       "  -m, --month [list]        Full month(s) (e.g. jan,feb,mar or 1-12; default: current)\n"
	       "  -y, --year [year]         Full year (YYYY or YY; default: current)\n\n"
	       "Time zone & DST options:\n"
	       "  -u, --utc                 Output in UTC\n"
	       "  -t, --tz <offset>         UTC offset ([+-]HH[:MM]) or \"local\"\n"
	       "  --eu-dst                  Apply EU DST (last Sun of Mar/Oct, 01:00 UTC)\n"
	       "  --us-dst                  Apply US DST (2nd Sun of Mar, 1st Sun of Nov)\n"
	       "  --dst-start <dt>          DST start (YYYY-MM-DDTHH:MM, standard time)\n"
	       "  --dst-end <dt>            DST end (YYYY-MM-DDTHH:MM, DST wall time)\n"
	       "  --dst-offset <off>        DST shift (default: +01:00)\n\n"
	       "Solar, lunar, ionospheric & height options:\n"
	       "  -H, --height <val>        Height above horizon (m, k/km, ft, mi)\n"
	       "  --screening-height <val>  Tangent screening altitude (e.g. 30km ozone layer)\n"
	       "  --layer <d|e|f2>          Ionospheric preset (d=80km, e=110km, f2=300km, no refr.)\n"
	       "  -c, --civil               Civil twilight (-6 deg)\n"
	       "  -n, --nautical            Nautical twilight (-12 deg)\n"
	       "  -a, --astronomical        Astronomical twilight (-18 deg)\n"
	       "  --twilight <type>         official, civil, nautical, astronomical\n"
	       "  --angle <deg>             Custom solar elevation angle (-89.9..89.9)\n"
	       "  --no-refraction           Omit 34' atmospheric refraction\n"
	       "  -M, --moon                Include moonrise, moonset, illumination, quarter & phases\n"
	       "  --moon-icons              Display Unicode Moon glyphs in table output\n\n"
	       "Special modes:\n"
	       "  --now                     Instant sky snapshot (Sun/Moon az/el, countdown)\n"
	       "  --at <HH:MM[:SS]>         Sky snapshot or map at a specific local time\n"
	       "  --photo                   Photography Golden Hour & Blue Hour windows\n"
	       "  --map                     ASCII/Unicode world greyline & terminator map\n"
	       "  --watch [min]             Continuously refresh output every N minutes (default: 1)\n\n"
	       "Output options:\n"
	       "  -f, --format <fmt>        Output format: table (default), csv, json\n"
	       "  -j, --json                JSON output (shorthand for --format json)\n"
	       "  -C, --columns <list>      Columns (or +col/-col to add/remove from current set):\n"
	       "                            date,sunrise,sunset,noon,daylight,night,\n"
	       "                            sunrise_az,sunset_az,noon_el,delta,bar,\n"
	       "                            moonrise,moonset,moon,status\n"
	       "  -s, --seconds             Show HH:MM:SS precision\n"
	       "  --no-header               Suppress table/CSV headers\n"
	       "  --color                   Force ANSI colors (e.g. for watch -c / pipes)\n"
	       "  --no-color                Disable ANSI colors\n\n"
	       "Configuration & info:\n"
	       "  --config <file>           Use alternate config file instead of standard paths\n"
	       "  --config-create           Create a starter config file (or at --config <file>)\n"
	       "  --query                   Dump CLI parameters recreating the active config file\n"
	       "  -h, --help                Show this help and exit\n"
	       "  -v, --version             Show version and exit\n",
	       SUNRISET_VERSION);
}

/**
 * @brief Parse and validate all command-line options into @p opts.
 * @param argc Argument count.
 * @param argv Argument vector.
 * @param opts Output parsed options structure.
 * @return 0 on success, -1 on error.
 */
int cli_parse(int argc, char **argv, struct cli_opts *opts)
{
	int i;
	/* Bitmask of mutually exclusive date groups: 1=-d, 2=start, 4=end, 8=-m, 16=-y */
	int date_flags = 0;
	int has_month = 0, has_year = 0;
	int cli_has_lat = 0, cli_has_lon = 0, cli_has_grid = 0;
	int cli_has_tz = 0, cli_has_utc = 0, cli_has_event = 0;
	const char *col_specs[64];
	int num_col_specs = 0;

	memset(opts, 0, sizeof(*opts));
	opts->dst.offset_sec = 3600;
	opts->greyline_half_min = 30.0;
	opts->watch_interval_sec = 60;

	/*
	 * Pre-scan so --config takes effect before cli_load_defaults(), and
	 * --help / --version / --config-create / --query can exit before validation.
	 */
	for (i = 1; i < argc; i++) {
		const char *arg = argv[i];

		if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
			opts->show_help = 1;
			return 0;
		} else if (strcmp(arg, "-v") == 0 ||
			   strcmp(arg, "--version") == 0) {
			opts->show_version = 1;
			return 0;
		} else if (strcmp(arg, "--config-create") == 0) {
			opts->config_create = 1;
		} else if (strcmp(arg, "--query") == 0) {
			opts->query_config = 1;
		} else if (strcmp(arg, "--config") == 0 ||
			   strncmp(arg, "--config=", 9) == 0) {
			const char *eq = strchr(arg, '=');
			const char *cval = take_arg(argc, argv, &i, eq);

			if (!cval || *cval == '\0') {
				fprintf(stderr,
					"sunriset: --config requires a file path\n");
				return -1;
			}
			if (strlen(cval) >= sizeof(opts->config_path)) {
				fprintf(stderr,
					"sunriset: --config path too long\n");
				return -1;
			}
			strcpy(opts->config_path, cval);
		}
	}

	if (opts->config_create || opts->query_config)
		return 0;

	if (cli_load_defaults(opts, opts->config_path[0] ?
			      opts->config_path : NULL) != 0)
		return -1;

	for (i = 1; i < argc; i++) {
		const char *arg = argv[i];
		const char *eq = NULL;
		const char *val = NULL;
		char name[64];

		/* Normalize --opt=val into arg="--opt" and eq="=val" for uniform matching */
		if (arg[0] == '-' && arg[1] == '-') {
			eq = strchr(arg, '=');
			if (eq) {
				size_t nlen = (size_t)(eq - arg);

				if (nlen >= sizeof(name)) {
					fprintf(stderr, "sunriset: unknown option '%s'\n", arg);
					return -1;
				}
				memcpy(name, arg, nlen);
				name[nlen] = '\0';
				arg = name;
			}
		}

		if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
			opts->show_help = 1;
			return 0;
		} else if (strcmp(arg, "-v") == 0 || strcmp(arg, "--version") == 0) {
			opts->show_version = 1;
			return 0;
		} else if (strcmp(arg, "--lat") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || cli_parse_coord(val, 1, &opts->lat) != 0) {
				fprintf(stderr, "sunriset: invalid latitude '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_lat = 1;
			cli_has_lat = 1;
		} else if (strcmp(arg, "--long") == 0 || strcmp(arg, "--lon") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || cli_parse_coord(val, 0, &opts->lon) != 0) {
				fprintf(stderr, "sunriset: invalid longitude '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_lon = 1;
			cli_has_lon = 1;
		} else if (strcmp(arg, "-g") == 0 || strcmp(arg, "--grid") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || strlen(val) >= sizeof(opts->grid) ||
			    sunriset_grid_to_latlon(val, &opts->lat, &opts->lon) != SUNRISET_OK) {
				fprintf(stderr, "sunriset: invalid Maidenhead grid '%s'\n",
					val ? val : "");
				return -1;
			}
			strcpy(opts->grid, val);
			opts->has_grid = 1;
			cli_has_grid = 1;
		} else if (strcmp(arg, "--dx") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_dx_target(val, &opts->dx_lat,
						    &opts->dx_lon,
						    opts->dx_grid,
						    sizeof(opts->dx_grid)) != 0) {
				fprintf(stderr, "sunriset: invalid --dx target '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_dx = 1;
		} else if (strcmp(arg, "--greyline-window") == 0) {
			char *end = NULL;

			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --greyline-window requires an argument\n");
				return -1;
			}
			errno = 0;
			opts->greyline_half_min = strtod(val, &end);
			if (errno != 0 || end == val || *end != '\0' ||
			    isnan(opts->greyline_half_min) ||
			    isinf(opts->greyline_half_min) ||
			    opts->greyline_half_min <= 0.0 ||
			    opts->greyline_half_min > 360.0) {
				fprintf(stderr, "sunriset: invalid --greyline-window '%s'\n",
					val);
				return -1;
			}
		} else if (strcmp(arg, "-d") == 0 || strcmp(arg, "--date") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_date(val, &opts->date_start) != 0) {
				fprintf(stderr, "sunriset: invalid date '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->date_mode = DATE_MODE_SINGLE;
			date_flags |= 1;
		} else if (strcmp(arg, "--date-start") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_date(val, &opts->date_start) != 0) {
				fprintf(stderr, "sunriset: invalid --date-start '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->date_mode = DATE_MODE_RANGE;
			date_flags |= 2;
		} else if (strcmp(arg, "--date-end") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_date(val, &opts->date_end) != 0) {
				fprintf(stderr, "sunriset: invalid --date-end '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_date_end = 1;
			date_flags |= 4;
		} else if (strcmp(arg, "-m") == 0 || strcmp(arg, "--month") == 0) {
			has_month = 1;
			date_flags |= 8;
			if (eq) {
				if (parse_month_list(eq + 1, opts->months,
						     &opts->num_months) != 0) {
					fprintf(stderr, "sunriset: invalid month '%s'\n",
						eq + 1);
					return -1;
				}
				opts->has_month_val = 1;
			} else if (i + 1 < argc && argv[i + 1][0] != '-') {
				/* Optional argument: treat a leading '-' token as the next option */
				if (parse_month_list(argv[i + 1], opts->months,
						     &opts->num_months) == 0) {
					opts->has_month_val = 1;
					i++;
				} else {
					fprintf(stderr, "sunriset: invalid month '%s'\n",
						argv[i + 1]);
					return -1;
				}
			}
		} else if (strcmp(arg, "-y") == 0 || strcmp(arg, "--year") == 0) {
			has_year = 1;
			date_flags |= 16;
			if (eq) {
				if (parse_year(eq + 1, &opts->year) != 0) {
					fprintf(stderr, "sunriset: invalid year '%s'\n",
						eq + 1);
					return -1;
				}
				opts->has_year_val = 1;
			} else if (i + 1 < argc && argv[i + 1][0] != '-') {
				/* Optional argument: treat a leading '-' token as the next option */
				if (parse_year(argv[i + 1], &opts->year) == 0) {
					opts->has_year_val = 1;
					i++;
				} else {
					fprintf(stderr, "sunriset: invalid year '%s'\n",
						argv[i + 1]);
					return -1;
				}
			}
		} else if (strcmp(arg, "-u") == 0 || strcmp(arg, "--utc") == 0) {
			if (cli_has_tz) {
				fprintf(stderr, "sunriset: --utc cannot be combined with --tz\n");
				return -1;
			}
			opts->tz_mode = TZ_MODE_UTC;
			opts->tz_offset_sec = 0;
			cli_has_utc = 1;
		} else if (strcmp(arg, "-t") == 0 || strcmp(arg, "--tz") == 0) {
			if (cli_has_utc) {
				fprintf(stderr, "sunriset: --tz cannot be combined with --utc\n");
				return -1;
			}
			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --tz requires an argument\n");
				return -1;
			}
			if (str_eq_ci(val, "local")) {
				opts->tz_mode = TZ_MODE_LOCAL;
			} else if (cli_parse_tz_offset(val, 1, -43200, 50400,
						       &opts->tz_offset_sec) == 0) {
				opts->tz_mode = TZ_MODE_OFFSET;
			} else {
				fprintf(stderr, "sunriset: invalid timezone '%s'\n", val);
				return -1;
			}
			cli_has_tz = 1;
		} else if (strcmp(arg, "--eu-dst") == 0) {
			opts->eu_dst = 1;
			opts->us_dst = 0;
		} else if (strcmp(arg, "--us-dst") == 0) {
			opts->us_dst = 1;
			opts->eu_dst = 0;
		} else if (strcmp(arg, "--dst-start") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_datetime(val, &opts->dst.start) != 0) {
				fprintf(stderr, "sunriset: invalid --dst-start '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_dst_start = 1;
		} else if (strcmp(arg, "--dst-end") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_datetime(val, &opts->dst.end) != 0) {
				fprintf(stderr, "sunriset: invalid --dst-end '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_dst_end = 1;
		} else if (strcmp(arg, "--dst-offset") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || cli_parse_tz_offset(val, 0, 60, 7200,
							&opts->dst.offset_sec) != 0) {
				fprintf(stderr, "sunriset: invalid --dst-offset '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_dst_offset = 1;
		} else if (strcmp(arg, "-H") == 0 || strcmp(arg, "--height") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || cli_parse_height(val, &opts->height_m) != 0) {
				fprintf(stderr, "sunriset: invalid height '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_height = 1;
		} else if (strcmp(arg, "--screening-height") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || cli_parse_height(val, &opts->screening_height_m) != 0) {
				fprintf(stderr, "sunriset: invalid --screening-height '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_screening_height = 1;
		} else if (strcmp(arg, "--layer") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --layer requires an argument (d, e, or f2)\n");
				return -1;
			}
			if (str_eq_ci(val, "d")) {
				opts->height_m = 80000.0;
			} else if (str_eq_ci(val, "e")) {
				opts->height_m = 110000.0;
			} else if (str_eq_ci(val, "f2") || str_eq_ci(val, "f")) {
				opts->height_m = 300000.0;
			} else {
				fprintf(stderr, "sunriset: unknown ionospheric layer '%s' (use d, e, or f2)\n",
					val);
				return -1;
			}
			opts->has_height = 1;
			opts->no_refraction = 1;
		} else if (strcmp(arg, "--config") == 0) {
			/* Already handled in pre-scan; consume its value here to skip it */
			(void)take_arg(argc, argv, &i, eq);
		} else if (strcmp(arg, "--config-create") == 0 ||
			   strcmp(arg, "--query") == 0) {
			/* handled in pre-scan */
		} else if (strcmp(arg, "-c") == 0 || strcmp(arg, "--civil") == 0) {
			if (cli_has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_CIVIL;
			opts->has_event = 1;
			cli_has_event = 1;
		} else if (strcmp(arg, "-n") == 0 || strcmp(arg, "--nautical") == 0) {
			if (cli_has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_NAUTICAL;
			opts->has_event = 1;
			cli_has_event = 1;
		} else if (strcmp(arg, "-a") == 0 || strcmp(arg, "--astronomical") == 0) {
			if (cli_has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_ASTRONOMICAL;
			opts->has_event = 1;
			cli_has_event = 1;
		} else if (strcmp(arg, "--twilight") == 0) {
			if (cli_has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --twilight requires an argument\n");
				return -1;
			}
			if (str_eq_ci(val, "official"))
				opts->event = SUNRISET_EVENT_OFFICIAL;
			else if (str_eq_ci(val, "civil"))
				opts->event = SUNRISET_EVENT_CIVIL;
			else if (str_eq_ci(val, "nautical"))
				opts->event = SUNRISET_EVENT_NAUTICAL;
			else if (str_eq_ci(val, "astronomical"))
				opts->event = SUNRISET_EVENT_ASTRONOMICAL;
			else {
				fprintf(stderr, "sunriset: unknown twilight '%s'\n", val);
				return -1;
			}
			opts->has_event = 1;
			cli_has_event = 1;
		} else if (strcmp(arg, "--angle") == 0) {
			char *end = NULL;

			if (cli_has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --angle requires an argument\n");
				return -1;
			}
			errno = 0;
			opts->custom_angle_deg = strtod(val, &end);
			if (errno != 0 || end == val || *end != '\0' ||
			    isnan(opts->custom_angle_deg) ||
			    isinf(opts->custom_angle_deg) ||
			    opts->custom_angle_deg < -89.9 ||
			    opts->custom_angle_deg > 89.9) {
				fprintf(stderr, "sunriset: invalid angle '%s'\n", val);
				return -1;
			}
			opts->event = SUNRISET_EVENT_CUSTOM;
			opts->has_event = 1;
			cli_has_event = 1;
		} else if (strcmp(arg, "--no-refraction") == 0) {
			opts->no_refraction = 1;
		} else if (strcmp(arg, "-M") == 0 || strcmp(arg, "--moon") == 0) {
			opts->include_moon = 1;
		} else if (strcmp(arg, "--moon-icons") == 0) {
			opts->moon_icons = 1;
			opts->include_moon = 1;
		} else if (strcmp(arg, "--now") == 0) {
			opts->mode_now = 1;
		} else if (strcmp(arg, "--at") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_time_of_day(val, &opts->at_hour,
						      &opts->at_min,
						      &opts->at_sec) != 0) {
				fprintf(stderr, "sunriset: invalid --at time '%s' (use HH:MM[:SS])\n",
					val ? val : "");
				return -1;
			}
			opts->has_at_time = 1;
		} else if (strcmp(arg, "--photo") == 0) {
			opts->mode_photo = 1;
		} else if (strcmp(arg, "--map") == 0) {
			opts->mode_map = 1;
		} else if (strcmp(arg, "--watch") == 0) {
			const char *wval = NULL;

			opts->watch_mode = 1;
			if (eq) {
				wval = eq + 1;
			} else if (i + 1 < argc &&
				   (isdigit((unsigned char)argv[i + 1][0]) ||
				    (argv[i + 1][0] == '.' &&
				     isdigit((unsigned char)argv[i + 1][1])))) {
				/* Optional numeric interval: only consume next arg if it starts like a number */
				wval = argv[++i];
			}
			if (wval) {
				char *end = NULL;
				double mins;

				errno = 0;
				mins = strtod(wval, &end);
				if (errno != 0 || end == wval || *end != '\0' ||
				    isnan(mins) || isinf(mins) ||
				    mins <= 0.0 || mins > 1440.0) {
					fprintf(stderr, "sunriset: invalid --watch interval '%s' (minutes > 0..1440)\n",
						wval);
					return -1;
				}
				opts->watch_interval_sec =
					(int)llround(mins * 60.0);
				if (opts->watch_interval_sec < 1)
					opts->watch_interval_sec = 1;
			}
		} else if (strcmp(arg, "--color") == 0) {
			opts->force_color = 1;
			opts->no_color = 0;
		} else if (strcmp(arg, "--no-color") == 0) {
			opts->no_color = 1;
			opts->force_color = 0;
		} else if (strcmp(arg, "-f") == 0 || strcmp(arg, "--format") == 0) {
			if (opts->has_format) {
				fprintf(stderr, "sunriset: duplicate format option\n");
				return -1;
			}
			val = take_arg(argc, argv, &i, eq);
			if (!val) {
				fprintf(stderr, "sunriset: --format requires an argument\n");
				return -1;
			}
			if (str_eq_ci(val, "table"))
				opts->format = FMT_TABLE;
			else if (str_eq_ci(val, "csv"))
				opts->format = FMT_CSV;
			else if (str_eq_ci(val, "json"))
				opts->format = FMT_JSON;
			else {
				fprintf(stderr, "sunriset: unknown format '%s'\n", val);
				return -1;
			}
			opts->has_format = 1;
		} else if (strcmp(arg, "-j") == 0 || strcmp(arg, "--json") == 0) {
			if (opts->has_format) {
				fprintf(stderr, "sunriset: --json cannot be combined with --format\n");
				return -1;
			}
			opts->format = FMT_JSON;
			opts->has_format = 1;
		} else if (strcmp(arg, "-C") == 0 || strcmp(arg, "--columns") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || *val == '\0') {
				fprintf(stderr, "sunriset: invalid --columns '%s'\n",
					val ? val : "");
				return -1;
			}
			if (num_col_specs >= 64) {
				fprintf(stderr, "sunriset: too many --columns options\n");
				return -1;
			}
			col_specs[num_col_specs++] = val;
		} else if (strcmp(arg, "-s") == 0 || strcmp(arg, "--seconds") == 0) {
			opts->show_seconds = 1;
		} else if (strcmp(arg, "--no-header") == 0) {
			opts->no_header = 1;
		} else {
			fprintf(stderr, "sunriset: unknown option '%s'\n", arg);
			return -1;
		}
	}

	/*
	 * Apply queued -C/--columns specs after parsing all options so +/-
	 * modifiers start from the final -M/--moon and -f/--format defaults.
	 */
	for (i = 0; i < num_col_specs; i++) {
		if (cli_apply_columns(opts, col_specs[i]) != 0) {
			fprintf(stderr, "sunriset: invalid --columns '%s'\n",
				col_specs[i]);
			return -1;
		}
	}

	/* If --at was given without --map, activate snapshot mode */
	if (opts->has_at_time && !opts->mode_map)
		opts->mode_now = 1;

	/* Validate location (CLI overrides config/env defaults) */
	if (cli_has_grid && (cli_has_lat || cli_has_lon)) {
		fprintf(stderr, "sunriset: --grid cannot be combined with --lat/--long\n");
		return -1;
	}
	if (cli_has_lat || cli_has_lon)
		opts->has_grid = 0;
	if (cli_has_grid) {
		opts->has_lat = 0;
		opts->has_lon = 0;
	}

	if (!opts->has_grid) {
		if (!opts->has_lat || !opts->has_lon) {
			fprintf(stderr, "sunriset: specify --lat and --long, or --grid\n");
			return -1;
		}
		sunriset_latlon_to_grid(opts->lat, opts->lon, 6,
					opts->grid, sizeof(opts->grid));
	}

	/* Validate date mode mutual exclusivity */
	if ((date_flags & 4) && !(date_flags & 2)) {
		fprintf(stderr, "sunriset: --date-end requires --date-start\n");
		return -1;
	}
	{
		int groups = 0;

		if (date_flags & 1)
			groups++;
		if (date_flags & (2 | 4))
			groups++;
		if (date_flags & (8 | 16))
			groups++;
		if (groups > 1) {
			fprintf(stderr, "sunriset: conflicting date selection options\n");
			return -1;
		}
	}
	if (has_month)
		opts->date_mode = DATE_MODE_MONTH;
	else if (has_year)
		opts->date_mode = DATE_MODE_YEAR;

	/* Validate DST */
	if ((opts->eu_dst || opts->us_dst) &&
	    (opts->has_dst_start || opts->has_dst_end ||
	     opts->has_dst_offset)) {
		fprintf(stderr, "sunriset: --eu-dst/--us-dst cannot be combined with --dst-start/--dst-end/--dst-offset\n");
		return -1;
	}
	if ((opts->eu_dst || opts->us_dst) &&
	    (opts->tz_mode == TZ_MODE_UTC || opts->tz_mode == TZ_MODE_LOCAL)) {
		fprintf(stderr, "sunriset: --eu-dst/--us-dst cannot be combined with --utc or --tz local\n");
		return -1;
	}
	if (opts->has_dst_start != opts->has_dst_end) {
		fprintf(stderr, "sunriset: --dst-start and --dst-end must be used together\n");
		return -1;
	}
	if (opts->has_dst_offset && !opts->has_dst_start) {
		fprintf(stderr, "sunriset: --dst-offset requires --dst-start and --dst-end\n");
		return -1;
	}
	if (opts->has_dst_start) {
		if (opts->tz_mode == TZ_MODE_UTC || opts->tz_mode == TZ_MODE_LOCAL) {
			fprintf(stderr, "sunriset: --dst-start/--dst-end cannot be combined with --utc or --tz local\n");
			return -1;
		}
		opts->dst.enabled = 1;
	}

	/* Validate screening height */
	if (opts->has_screening_height && opts->screening_height_m > 0.0 &&
	    opts->screening_height_m > opts->height_m) {
		fprintf(stderr, "sunriset: --screening-height must be <= --height\n");
		return -1;
	}

	/* Validate twilight + height / no-refraction */
	if (opts->event == SUNRISET_EVENT_CIVIL ||
	    opts->event == SUNRISET_EVENT_NAUTICAL ||
	    opts->event == SUNRISET_EVENT_ASTRONOMICAL) {
		if ((opts->has_height && opts->height_m > 0.0) ||
		    (opts->has_screening_height &&
		     opts->screening_height_m > 0.0)) {
			fprintf(stderr, "sunriset: --height/--screening-height cannot be combined with twilight presets\n");
			return -1;
		}
		if (opts->no_refraction) {
			fprintf(stderr, "sunriset: --no-refraction cannot be combined with twilight presets\n");
			return -1;
		}
	} else if (opts->event == SUNRISET_EVENT_CUSTOM && opts->no_refraction) {
		fprintf(stderr, "sunriset: --no-refraction cannot be combined with --angle\n");
		return -1;
	}

	/* Enable moon calculation if user explicitly selected moon columns */
	if (opts->has_cols) {
		for (i = 0; i < opts->num_cols; i++) {
			if (opts->cols[i] == COL_MOONRISE ||
			    opts->cols[i] == COL_MOONSET ||
			    opts->cols[i] == COL_MOON)
				opts->include_moon = 1;
		}
	} else {
		cli_default_columns(opts, opts->cols, &opts->num_cols);
	}

	return 0;
}
