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
 * @brief Parse a decimal latitude or longitude with optional N/S/E/W suffix.
 * @param s Input coordinate string.
 * @param is_lat Non-zero for latitude (N/S, +-90), 0 for longitude (E/W, +-180).
 * @param out Output coordinate in decimal degrees.
 * @return 0 on success, -1 on invalid value or conflicting sign/suffix.
 */
static int parse_coord(const char *s, int is_lat, double *out)
{
	char *end = NULL;
	double val;
	double limit = is_lat ? 90.0 : 180.0;

	if (!s || *s == '\0' || isspace((unsigned char)*s))
		return -1;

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
static int parse_height(const char *s, double *out_m)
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
static int parse_tz_offset(const char *s, int allow_neg, int min_sec,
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
 * @brief Parse a comma-separated list of unique output column names.
 * @param s Input column list string.
 * @param cols Output ordered array of @ref cli_col identifiers.
 * @param num_cols Output number of selected columns.
 * @return 0 on success, -1 on unknown or duplicate column name.
 */
static int parse_columns(const char *s, enum cli_col cols[CLI_MAX_COLS],
			 int *num_cols)
{
	int seen[CLI_MAX_COLS];
	int count = 0;
	const char *p = s;

	memset(seen, 0, sizeof(seen));
	if (!s || *s == '\0')
		return -1;

	while (*p) {
		const char *comma = strchr(p, ',');
		size_t len = comma ? (size_t)(comma - p) : strlen(p);
		char tok[32];
		enum cli_col col;

		if (len == 0 || len >= sizeof(tok))
			return -1;
		memcpy(tok, p, len);
		tok[len] = '\0';

		if (str_eq_ci(tok, "date"))
			col = COL_DATE;
		else if (str_eq_ci(tok, "sunrise") || str_eq_ci(tok, "dawn"))
			col = COL_SUNRISE;
		else if (str_eq_ci(tok, "sunset") || str_eq_ci(tok, "dusk"))
			col = COL_SUNSET;
		else if (str_eq_ci(tok, "noon"))
			col = COL_NOON;
		else if (str_eq_ci(tok, "daylight"))
			col = COL_DAYLIGHT;
		else if (str_eq_ci(tok, "night"))
			col = COL_NIGHT;
		else if (str_eq_ci(tok, "moonrise"))
			col = COL_MOONRISE;
		else if (str_eq_ci(tok, "moonset"))
			col = COL_MOONSET;
		else if (str_eq_ci(tok, "moon"))
			col = COL_MOON;
		else if (str_eq_ci(tok, "status"))
			col = COL_STATUS;
		else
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

	if (count == 0)
		return -1;
	*num_cols = count;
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
	       "Location options:\n"
	       "  --lat <deg>           Latitude (-90..90 or N/S suffix)\n"
	       "  --long, --lon <deg>   Longitude (-180..180 or E/W suffix)\n"
	       "  -g, --grid <loc>      Maidenhead grid locator (4/6/8 chars)\n\n"
	       "Date options (default: today):\n"
	       "  -d, --date <date>     Single day (YYYY-MM-DD, YYYYMMDD, YYMMDD, DD-MM-YY, MM/DD/YY)\n"
	       "  --date-start <date>   Range start date\n"
	       "  --date-end <date>     Range end date (default: today)\n"
	       "  -m, --month [list]    Full month(s) (e.g. jan,feb,mar or 1-12; default: current)\n"
	       "  -y, --year [year]     Full year (YYYY or YY; default: current)\n\n"
	       "Time zone & DST options:\n"
	       "  -u, --utc             Output in UTC\n"
	       "  -t, --tz <offset>     UTC offset ([+-]HH[:MM]) or \"local\"\n"
	       "  --eu-dst              Apply EU DST (last Sun of Mar/Oct, 01:00 UTC)\n"
	       "  --dst-start <dt>      DST start (YYYY-MM-DDTHH:MM, standard time)\n"
	       "  --dst-end <dt>        DST end (YYYY-MM-DDTHH:MM, DST wall time)\n"
	       "  --dst-offset <off>    DST shift (default: +01:00)\n\n"
	       "Solar, lunar & height options:\n"
	       "  -H, --height <val>    Height above horizon (m, k/km, ft, mi)\n"
	       "  -c, --civil           Civil twilight (-6 deg)\n"
	       "  -n, --nautical        Nautical twilight (-12 deg)\n"
	       "  -a, --astronomical    Astronomical twilight (-18 deg)\n"
	       "  --twilight <type>     official, civil, nautical, astronomical\n"
	       "  --angle <deg>         Custom solar elevation angle (-89.9..89.9)\n"
	       "  --no-refraction       Omit 34' atmospheric refraction\n"
	       "  -M, --moon            Include moonrise, moonset, illumination & quarter\n\n"
	       "Output options:\n"
	       "  -f, --format <fmt>    Output format: table (default), csv, json\n"
	       "  -j, --json            JSON output (shorthand for --format json)\n"
	       "  -C, --columns <list>  Columns: date,sunrise,sunset,noon,daylight,night,\n"
	       "                        moonrise,moonset,moon,status\n"
	       "  -s, --seconds         Show HH:MM:SS precision\n"
	       "  --no-header           Suppress table/CSV headers\n"
	       "  -h, --help            Show this help and exit\n"
	       "  -v, --version         Show version and exit\n",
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
	int date_flags = 0;
	int has_month = 0, has_year = 0;

	memset(opts, 0, sizeof(*opts));
	opts->dst.offset_sec = 3600;

	for (i = 1; i < argc; i++) {
		const char *arg = argv[i];
		const char *eq = NULL;
		const char *val = NULL;
		char name[64];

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
			if (!val || parse_coord(val, 1, &opts->lat) != 0) {
				fprintf(stderr, "sunriset: invalid latitude '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_lat = 1;
		} else if (strcmp(arg, "--long") == 0 || strcmp(arg, "--lon") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_coord(val, 0, &opts->lon) != 0) {
				fprintf(stderr, "sunriset: invalid longitude '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_lon = 1;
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
			if (opts->tz_mode != TZ_MODE_LON &&
			    opts->tz_mode != TZ_MODE_UTC) {
				fprintf(stderr, "sunriset: --utc cannot be combined with --tz\n");
				return -1;
			}
			opts->tz_mode = TZ_MODE_UTC;
			opts->tz_offset_sec = 0;
		} else if (strcmp(arg, "-t") == 0 || strcmp(arg, "--tz") == 0) {
			if (opts->tz_mode == TZ_MODE_UTC) {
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
			} else if (parse_tz_offset(val, 1, -43200, 50400,
						   &opts->tz_offset_sec) == 0) {
				opts->tz_mode = TZ_MODE_OFFSET;
			} else {
				fprintf(stderr, "sunriset: invalid timezone '%s'\n", val);
				return -1;
			}
		} else if (strcmp(arg, "--eu-dst") == 0) {
			opts->eu_dst = 1;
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
			if (!val || parse_tz_offset(val, 0, 60, 7200,
						    &opts->dst.offset_sec) != 0) {
				fprintf(stderr, "sunriset: invalid --dst-offset '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_dst_offset = 1;
		} else if (strcmp(arg, "-H") == 0 || strcmp(arg, "--height") == 0) {
			val = take_arg(argc, argv, &i, eq);
			if (!val || parse_height(val, &opts->height_m) != 0) {
				fprintf(stderr, "sunriset: invalid height '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_height = 1;
		} else if (strcmp(arg, "-c") == 0 || strcmp(arg, "--civil") == 0) {
			if (opts->has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_CIVIL;
			opts->has_event = 1;
		} else if (strcmp(arg, "-n") == 0 || strcmp(arg, "--nautical") == 0) {
			if (opts->has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_NAUTICAL;
			opts->has_event = 1;
		} else if (strcmp(arg, "-a") == 0 || strcmp(arg, "--astronomical") == 0) {
			if (opts->has_event) {
				fprintf(stderr, "sunriset: conflicting twilight/angle options\n");
				return -1;
			}
			opts->event = SUNRISET_EVENT_ASTRONOMICAL;
			opts->has_event = 1;
		} else if (strcmp(arg, "--twilight") == 0) {
			if (opts->has_event) {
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
		} else if (strcmp(arg, "--angle") == 0) {
			char *end = NULL;

			if (opts->has_event) {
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
		} else if (strcmp(arg, "--no-refraction") == 0) {
			opts->no_refraction = 1;
		} else if (strcmp(arg, "-M") == 0 || strcmp(arg, "--moon") == 0) {
			opts->include_moon = 1;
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
			if (!val || parse_columns(val, opts->cols,
						  &opts->num_cols) != 0) {
				fprintf(stderr, "sunriset: invalid --columns '%s'\n",
					val ? val : "");
				return -1;
			}
			opts->has_cols = 1;
		} else if (strcmp(arg, "-s") == 0 || strcmp(arg, "--seconds") == 0) {
			opts->show_seconds = 1;
		} else if (strcmp(arg, "--no-header") == 0) {
			opts->no_header = 1;
		} else {
			fprintf(stderr, "sunriset: unknown option '%s'\n", arg);
			return -1;
		}
	}

	/* Validate location */
	if (opts->has_grid) {
		if (opts->has_lat || opts->has_lon) {
			fprintf(stderr, "sunriset: --grid cannot be combined with --lat/--long\n");
			return -1;
		}
	} else {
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
	if (opts->eu_dst && (opts->has_dst_start || opts->has_dst_end ||
			     opts->has_dst_offset)) {
		fprintf(stderr, "sunriset: --eu-dst cannot be combined with --dst-start/--dst-end/--dst-offset\n");
		return -1;
	}
	if (opts->eu_dst && (opts->tz_mode == TZ_MODE_UTC ||
			     opts->tz_mode == TZ_MODE_LOCAL)) {
		fprintf(stderr, "sunriset: --eu-dst cannot be combined with --utc or --tz local\n");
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

	/* Validate twilight + height / no-refraction */
	if (opts->event == SUNRISET_EVENT_CIVIL ||
	    opts->event == SUNRISET_EVENT_NAUTICAL ||
	    opts->event == SUNRISET_EVENT_ASTRONOMICAL) {
		if (opts->has_height && opts->height_m > 0.0) {
			fprintf(stderr, "sunriset: --height cannot be combined with twilight presets\n");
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
		/* Default columns */
		int n = 0;

		opts->cols[n++] = COL_DATE;
		opts->cols[n++] = COL_SUNRISE;
		opts->cols[n++] = COL_SUNSET;
		opts->cols[n++] = COL_DAYLIGHT;
		opts->cols[n++] = COL_NIGHT;
		if (opts->include_moon) {
			opts->cols[n++] = COL_MOONRISE;
			opts->cols[n++] = COL_MOONSET;
			opts->cols[n++] = COL_MOON;
		}
		if (opts->format != FMT_TABLE)
			opts->cols[n++] = COL_STATUS;
		opts->num_cols = n;
	}

	return 0;
}
