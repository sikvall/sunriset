/* SPDX-License-Identifier: MIT */
/**
 * @file moon.c
 * @brief Meeus lunar phase, illumination, quarter, moonrise, and moonset calculations.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "sunriset.h"

#define DEG_TO_RAD	0.017453292519943295769236907684886
#define RAD_TO_DEG	57.295779513082320876798154814105

/**
 * @brief Normalize an angle in degrees to [0, 360).
 * @param deg Input angle in degrees.
 * @return Normalized angle in [0, 360).
 */
static double norm_deg(double deg)
{
	double r = fmod(deg, 360.0);

	if (r < 0.0)
		r += 360.0;
	return r;
}

/**
 * @brief Compute apparent solar ecliptic longitude in degrees.
 * @param jd Julian Day number.
 * @return Solar apparent ecliptic longitude in [0, 360) degrees.
 */
static double sun_ecliptic_lon(double jd)
{
	double t = (jd - 2451545.0) / 36525.0;
	double l0 = norm_deg(280.46646 + t * (36000.76983 + 0.0003032 * t));
	double m = (357.52911 + t * (35999.05029 - 0.0001537 * t)) * DEG_TO_RAD;
	double c = sin(m) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
		   sin(2.0 * m) * (0.019993 - 0.000101 * t) +
		   sin(3.0 * m) * 0.000289;
	double omega = (125.04 - 1934.136 * t) * DEG_TO_RAD;

	return norm_deg(l0 + c - 0.00569 - 0.00478 * sin(omega));
}

/**
 * @brief Compute lunar ecliptic longitude, equatorial RA/Dec, and parallax.
 * @param jd Julian Day number.
 * @param lon_deg Optional output ecliptic longitude in degrees.
 * @param ra_rad Optional output right ascension in radians.
 * @param dec_rad Optional output declination in radians.
 * @param parallax_deg Optional output horizontal parallax in degrees.
 */
static void moon_position(double jd, double *lon_deg, double *ra_rad,
			  double *dec_rad, double *parallax_deg)
{
	double t = (jd - 2451545.0) / 36525.0;
	double lp, d, m, mp, f;
	double lon, lat, eps;
	double lon_r, lat_r, eps_r;
	double sin_dec, y, x;

	/* Mean elements (degrees) */
	lp = norm_deg(218.3164477 + 481267.88123421 * t - 0.0015786 * t * t);
	d  = norm_deg(297.8501921 + 445267.1114034 * t - 0.0018819 * t * t);
	m  = norm_deg(357.5291092 + 35999.0502909 * t - 0.0001536 * t * t);
	mp = norm_deg(134.9633964 + 477198.8675055 * t + 0.0087414 * t * t);
	f  = norm_deg(93.2720950 + 483202.0175233 * t - 0.0036539 * t * t);

	d  *= DEG_TO_RAD;
	m  *= DEG_TO_RAD;
	mp *= DEG_TO_RAD;
	f  *= DEG_TO_RAD;

	/* Principal periodic terms in longitude (degrees) */
	lon = lp +
	      6.288774 * sin(mp) +
	      1.274027 * sin(2.0 * d - mp) +
	      0.658314 * sin(2.0 * d) +
	      0.213618 * sin(2.0 * mp) -
	      0.185116 * sin(m) -
	      0.114332 * sin(2.0 * f) +
	      0.058793 * sin(2.0 * d - 2.0 * mp) +
	      0.057066 * sin(2.0 * d - m - mp) +
	      0.053322 * sin(2.0 * d + mp) +
	      0.045758 * sin(2.0 * d - m) -
	      0.040923 * sin(m - mp) -
	      0.034720 * sin(d) -
	      0.030383 * sin(m + mp);
	lon = norm_deg(lon);

	/* Principal periodic terms in latitude (degrees) */
	lat = 5.128122 * sin(f) +
	      0.280602 * sin(mp + f) +
	      0.277693 * sin(mp - f) +
	      0.173237 * sin(2.0 * d - f) +
	      0.055413 * sin(2.0 * d - mp + f) +
	      0.046271 * sin(2.0 * d - mp - f) +
	      0.032573 * sin(2.0 * d + f) +
	      0.017198 * sin(2.0 * mp + f);

	/* Horizontal parallax (degrees) */
	if (parallax_deg) {
		*parallax_deg = 0.950724 +
				0.051818 * cos(mp) +
				0.009531 * cos(2.0 * d - mp) +
				0.007843 * cos(2.0 * d) +
				0.002824 * cos(2.0 * mp);
	}

	/* Mean obliquity of ecliptic (degrees) */
	eps = 23.4392911 - 0.0130042 * t;

	lon_r = lon * DEG_TO_RAD;
	lat_r = lat * DEG_TO_RAD;
	eps_r = eps * DEG_TO_RAD;

	sin_dec = sin(lat_r) * cos(eps_r) +
		  cos(lat_r) * sin(eps_r) * sin(lon_r);
	y = sin(lon_r) * cos(eps_r) - tan(lat_r) * sin(eps_r);
	x = cos(lon_r);

	if (lon_deg)
		*lon_deg = lon;
	if (ra_rad)
		*ra_rad = atan2(y, x);
	if (dec_rad)
		*dec_rad = asin(sin_dec);
}

/**
 * @brief Compute Greenwich Mean Sidereal Time in radians.
 * @param jd UTC Julian Day number.
 * @return GMST in radians.
 */
static double gmst_rad(double jd)
{
	double t = (jd - 2451545.0) / 36525.0;
	double gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0) +
		      0.000387933 * t * t - (t * t * t) / 38710000.0;

	return norm_deg(gmst) * DEG_TO_RAD;
}

/**
 * @brief Compute Moon altitude minus horizon crossing threshold in degrees.
 * @param jd_utc UTC Julian Day number.
 * @param lat_rad Observer latitude in radians.
 * @param lon_rad Observer longitude in radians.
 * @param dip_deg Geometric horizon dip in degrees.
 * @param no_refraction Non-zero to omit atmospheric refraction.
 * @return Apparent altitude minus threshold in degrees.
 */
static double moon_alt_minus_thresh(double jd_utc, double lat_rad,
				    double lon_rad, double dip_deg,
				    int no_refraction)
{
	double ra, dec, parallax_deg;
	double lst, ha, sin_alt, alt_deg, thresh_deg;

	moon_position(jd_utc, NULL, &ra, &dec, &parallax_deg);
	lst = gmst_rad(jd_utc) + lon_rad;
	ha = lst - ra;

	sin_alt = sin(lat_rad) * sin(dec) +
		  cos(lat_rad) * cos(dec) * cos(ha);
	if (sin_alt > 1.0)
		sin_alt = 1.0;
	if (sin_alt < -1.0)
		sin_alt = -1.0;
	alt_deg = asin(sin_alt) * RAD_TO_DEG;

	/*
	 * Upper-limb threshold:
	 *   +0.7275 * parallax (parallax - lunar semi-diameter)
	 *   -0.5667 deg (atmospheric refraction, unless no_refraction)
	 *   -dip_deg    (observer elevation dip)
	 */
	thresh_deg = 0.7275 * parallax_deg -
		     (no_refraction ? 0.0 : 0.5667) - dip_deg;

	return alt_deg - thresh_deg;
}

/**
 * @brief Classify an elongation phase angle into an eight-stage lunar phase.
 * @param phase_deg Phase angle in [0, 360) degrees (0=new, 180=full).
 * @return Corresponding @ref sunriset_moon_phase value.
 */
static enum sunriset_moon_phase classify_phase(double phase_deg)
{
	if (phase_deg < 11.25 || phase_deg >= 348.75)
		return SUNRISET_MOON_NEW;
	if (phase_deg < 78.75)
		return SUNRISET_MOON_WAXING_CRESCENT;
	if (phase_deg < 101.25)
		return SUNRISET_MOON_FIRST_QUARTER;
	if (phase_deg < 168.75)
		return SUNRISET_MOON_WAXING_GIBBOUS;
	if (phase_deg < 191.25)
		return SUNRISET_MOON_FULL;
	if (phase_deg < 258.75)
		return SUNRISET_MOON_WANING_GIBBOUS;
	if (phase_deg < 281.25)
		return SUNRISET_MOON_LAST_QUARTER;
	return SUNRISET_MOON_WANING_CRESCENT;
}

/**
 * @brief Return the full name of a lunar phase.
 * @param phase Lunar phase enum value.
 * @return Static null-terminated phase name.
 */
const char *sunriset_moon_phase_name(enum sunriset_moon_phase phase)
{
	switch (phase) {
	case SUNRISET_MOON_NEW:
		return "New Moon";
	case SUNRISET_MOON_WAXING_CRESCENT:
		return "Waxing Crescent";
	case SUNRISET_MOON_FIRST_QUARTER:
		return "First Quarter";
	case SUNRISET_MOON_WAXING_GIBBOUS:
		return "Waxing Gibbous";
	case SUNRISET_MOON_FULL:
		return "Full Moon";
	case SUNRISET_MOON_WANING_GIBBOUS:
		return "Waning Gibbous";
	case SUNRISET_MOON_LAST_QUARTER:
		return "Last Quarter";
	case SUNRISET_MOON_WANING_CRESCENT:
		return "Waning Crescent";
	default:
		return "Unknown";
	}
}

/**
 * @brief Return a compact label for a lunar phase.
 * @param phase Lunar phase enum value.
 * @return Static null-terminated short phase string.
 */
const char *sunriset_moon_phase_short(enum sunriset_moon_phase phase)
{
	switch (phase) {
	case SUNRISET_MOON_NEW:
		return "New";
	case SUNRISET_MOON_WAXING_CRESCENT:
		return "Wax Cr";
	case SUNRISET_MOON_FIRST_QUARTER:
		return "1st Qtr";
	case SUNRISET_MOON_WAXING_GIBBOUS:
		return "Wax Gb";
	case SUNRISET_MOON_FULL:
		return "Full";
	case SUNRISET_MOON_WANING_GIBBOUS:
		return "Wan Gb";
	case SUNRISET_MOON_LAST_QUARTER:
		return "3rd Qtr";
	case SUNRISET_MOON_WANING_CRESCENT:
		return "Wan Cr";
	default:
		return "?";
	}
}

/**
 * @brief Return a UTF-8 Moon phase glyph for a lunar phase.
 * @param phase Lunar phase enum value.
 * @return Static null-terminated UTF-8 Moon icon string.
 */
const char *sunriset_moon_phase_icon(enum sunriset_moon_phase phase)
{
	switch (phase) {
	case SUNRISET_MOON_NEW:
		return "\xf0\x9f\x8c\x91"; /* U+1F311 */
	case SUNRISET_MOON_WAXING_CRESCENT:
		return "\xf0\x9f\x8c\x92"; /* U+1F312 */
	case SUNRISET_MOON_FIRST_QUARTER:
		return "\xf0\x9f\x8c\x93"; /* U+1F313 */
	case SUNRISET_MOON_WAXING_GIBBOUS:
		return "\xf0\x9f\x8c\x94"; /* U+1F314 */
	case SUNRISET_MOON_FULL:
		return "\xf0\x9f\x8c\x95"; /* U+1F315 */
	case SUNRISET_MOON_WANING_GIBBOUS:
		return "\xf0\x9f\x8c\x96"; /* U+1F316 */
	case SUNRISET_MOON_LAST_QUARTER:
		return "\xf0\x9f\x8c\x97"; /* U+1F317 */
	case SUNRISET_MOON_WANING_CRESCENT:
		return "\xf0\x9f\x8c\x98"; /* U+1F318 */
	default:
		return "?";
	}
}

/**
 * @brief Populate a sunriset_time structure for a moonrise or moonset event.
 * @param out Destination time structure.
 * @param local_sec Local seconds since 00:00:00 of the requested date.
 * @param utc_sec UTC seconds since 00:00:00 of the requested date.
 */
static void fill_moon_time(struct sunriset_time *out, double local_sec,
			   double utc_sec)
{
	int total_sec = (int)llround(local_sec);
	int day_offset, day_sec;

	day_offset = total_sec / 86400;
	day_sec = total_sec % 86400;
	if (day_sec < 0) {
		day_sec += 86400;
		day_offset--;
	}

	out->valid = 1;
	out->utc_sec = utc_sec;
	out->local_sec = local_sec;
	out->day_offset = day_offset;
	out->hour = day_sec / 3600;
	out->min = (day_sec % 3600) / 60;
	out->sec = day_sec % 60;
}

/**
 * @brief Compute the UTC epoch of local 00:00:00 for a calendar date.
 * @param date_epoch_utc Unix epoch timestamp of 00:00:00 UTC of the date.
 * @param p Calculation parameters (timezone and DST).
 * @return UTC epoch timestamp corresponding to local midnight.
 */
static int64_t local_midnight_utc(int64_t date_epoch_utc,
				  const struct sunriset_params *p)
{
	int64_t t_std = date_epoch_utc - p->tz_offset_sec;

	if (p->dst.enabled) {
		/* If local 00:00 falls inside DST, UTC midnight is shifted by dst.offset_sec */
		int64_t t_dst = t_std - p->dst.offset_sec;

		if (sunriset_dst_offset_at(&p->dst, p->tz_offset_sec,
					   t_dst) != 0)
			return t_dst;
	}
	return t_std;
}

/**
 * @brief Calculate lunar illumination, quarter, phase, moonrise, and moonset.
 * @param d Target calendar date.
 * @param p Calculation parameters.
 * @param res Output lunar calculation result.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_moon_calc(const struct sunriset_date *d,
		       const struct sunriset_params *p,
		       struct sunriset_moon_result *res)
{
	struct sunriset_datetime dt0;
	int64_t date_epoch_utc, day_start_utc, day_end_utc, mid_utc_epoch;
	double lat_rad, lon_rad, dip_deg = 0.0;
	double moon_lon = 0.0, sun_lon, phase_deg;
	double span_sec, step_sec, prev_u, prev_f;
	int h, nsteps, err;

	if (!d || !p || !res)
		return SUNRISET_ERR_NULL;
	if (!sunriset_date_valid(d))
		return SUNRISET_ERR_DATE;
	if (p->lat < -90.0 || p->lat > 90.0 || isnan(p->lat) ||
	    p->lon < -180.0 || p->lon > 180.0 || isnan(p->lon))
		return SUNRISET_ERR_RANGE;
	if (p->height_m < 0.0 || isnan(p->height_m) || isinf(p->height_m))
		return SUNRISET_ERR_RANGE;
	if (p->tz_offset_sec < -43200 || p->tz_offset_sec > 50400)
		return SUNRISET_ERR_RANGE;

	err = sunriset_dst_validate(&p->dst, p->tz_offset_sec);
	if (err != SUNRISET_OK)
		return err;

	memset(res, 0, sizeof(*res));
	res->date = *d;

	dt0.year = d->year;
	dt0.month = d->month;
	dt0.day = d->day;
	dt0.hour = 0;
	dt0.min = 0;
	dt0.sec = 0;
	err = sunriset_datetime_to_epoch(&dt0, &date_epoch_utc);
	if (err != SUNRISET_OK)
		return err;

	lat_rad = p->lat * DEG_TO_RAD;
	lon_rad = p->lon * DEG_TO_RAD;

	if (p->height_m > 0.0) {
		double ratio = SUNRISET_EARTH_RADIUS_M /
			       (SUNRISET_EARTH_RADIUS_M + p->height_m);
		dip_deg = acos(ratio) * RAD_TO_DEG;
	}

	day_start_utc = local_midnight_utc(date_epoch_utc, p);
	day_end_utc = local_midnight_utc(date_epoch_utc + 86400, p);
	mid_utc_epoch = day_start_utc + (day_end_utc - day_start_utc) / 2;

	/* Compute phase & illumination at local midday of requested date */
	{
		double jd_noon = (double)mid_utc_epoch / 86400.0 + 2440587.5;

		moon_position(jd_noon, &moon_lon, NULL, NULL, NULL);
		sun_lon = sun_ecliptic_lon(jd_noon);
		phase_deg = norm_deg(moon_lon - sun_lon);
		res->phase_deg = phase_deg;
		res->quarter = (int)(phase_deg / 90.0) + 1;
		if (res->quarter > 4)
			res->quarter = 4;
		res->illumination_pct = 50.0 * (1.0 - cos(phase_deg * DEG_TO_RAD));
		res->phase = classify_phase(phase_deg);
	}

	/*
	 * Scan the local calendar day monotonically in UTC (~1-hour steps) to
	 * locate moonrise and moonset crossings, then bisect to < 1 second.
	 */
	span_sec = (double)(day_end_utc - day_start_utc);
	nsteps = (int)ceil(span_sec / 3600.0);
	if (nsteps < 1)
		nsteps = 1;
	step_sec = span_sec / (double)nsteps;

	prev_u = (double)day_start_utc;
	prev_f = moon_alt_minus_thresh(prev_u / 86400.0 + 2440587.5,
				       lat_rad, lon_rad, dip_deg,
				       p->no_refraction);

	for (h = 1; h <= nsteps; h++) {
		double cur_u = (double)day_start_utc + (double)h * step_sec;
		double cur_f = moon_alt_minus_thresh(cur_u / 86400.0 + 2440587.5,
						     lat_rad, lon_rad,
						     dip_deg,
						     p->no_refraction);

		if ((prev_f < 0.0 && cur_f >= 0.0) ||
		    (prev_f >= 0.0 && cur_f < 0.0)) {
			int rising = (prev_f < 0.0);
			double lo = prev_u;
			double hi = cur_u;
			double flo = prev_f;
			int iter;

			/* 14 bisections shrink the <=1 h bracket below 0.25 s */
			for (iter = 0; iter < 14; iter++) {
				double mid = 0.5 * (lo + hi);
				double fmid = moon_alt_minus_thresh(
					mid / 86400.0 + 2440587.5,
					lat_rad, lon_rad, dip_deg,
					p->no_refraction);

				if ((flo < 0.0 && fmid < 0.0) ||
				    (flo >= 0.0 && fmid >= 0.0)) {
					lo = mid;
					flo = fmid;
				} else {
					hi = mid;
				}
			}

			{
				double root_u = 0.5 * (lo + hi);
				int dst_r = sunriset_dst_offset_at(
					&p->dst, p->tz_offset_sec,
					(int64_t)llround(root_u));
				double root_utc = root_u -
						  (double)date_epoch_utc;
				double root_local = root_utc +
						    (double)p->tz_offset_sec +
						    (double)dst_r;

				if (rising && !res->moonrise.valid)
					fill_moon_time(&res->moonrise,
						       root_local, root_utc);
				else if (!rising && !res->moonset.valid)
					fill_moon_time(&res->moonset,
						       root_local, root_utc);
			}
		}

		prev_f = cur_f;
		prev_u = cur_u;
	}

	if (!res->moonrise.valid && !res->moonset.valid) {
		/* No horizon crossing today: check whether Moon stayed above or below */
		double jd_noon = (double)mid_utc_epoch / 86400.0 + 2440587.5;
		double f_noon = moon_alt_minus_thresh(jd_noon, lat_rad,
						      lon_rad, dip_deg,
						      p->no_refraction);
		res->status = (f_noon >= 0.0) ?
			SUNRISET_STATUS_POLAR_DAY :
			SUNRISET_STATUS_POLAR_NIGHT;
	} else {
		res->status = SUNRISET_STATUS_NORMAL;
	}

	return SUNRISET_OK;
}

/**
 * @brief Normalize an angle in degrees to [-180, 180).
 * @param deg Input angle in degrees.
 * @return Normalized angle in [-180, 180).
 */
static double wrap_deg_180(double deg)
{
	double r = fmod(deg + 180.0, 360.0);

	if (r < 0.0)
		r += 360.0;
	return r - 180.0;
}

/**
 * @brief Calculate instantaneous lunar azimuth, elevation, illumination, and sublunar point.
 * @param utc_epoch UTC Unix epoch timestamp in seconds.
 * @param lat Observer latitude in degrees (-90..+90).
 * @param lon Observer longitude in degrees (-180..+180).
 * @param out Output instantaneous sky position.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_moon_position(int64_t utc_epoch, double lat, double lon,
			   struct sunriset_sky_pos *out)
{
	double jd, moon_lon, ra, dec, gmst, lat_rad, lon_rad, ha;
	double sin_el, east, north, phase_deg;

	if (!out)
		return SUNRISET_ERR_NULL;
	if (isnan(lat) || isnan(lon) ||
	    lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0)
		return SUNRISET_ERR_RANGE;

	jd = (double)utc_epoch / 86400.0 + 2440587.5;
	moon_position(jd, &moon_lon, &ra, &dec, NULL);
	gmst = gmst_rad(jd);

	lat_rad = lat * DEG_TO_RAD;
	lon_rad = lon * DEG_TO_RAD;
	ha = gmst + lon_rad - ra;

	sin_el = sin(lat_rad) * sin(dec) +
		 cos(lat_rad) * cos(dec) * cos(ha);
	if (sin_el > 1.0)
		sin_el = 1.0;
	if (sin_el < -1.0)
		sin_el = -1.0;

	east = -cos(dec) * sin(ha);
	north = sin(dec) * cos(lat_rad) - cos(dec) * sin(lat_rad) * cos(ha);

	phase_deg = norm_deg(moon_lon - sun_ecliptic_lon(jd));

	memset(out, 0, sizeof(*out));
	out->elevation_deg = asin(sin_el) * RAD_TO_DEG;
	out->azimuth_deg = norm_deg(atan2(east, north) * RAD_TO_DEG);
	out->declination_deg = dec * RAD_TO_DEG;
	out->subpoint_lat = dec * RAD_TO_DEG;
	out->subpoint_lon = wrap_deg_180((ra - gmst) * RAD_TO_DEG);
	out->illumination_pct = 50.0 * (1.0 - cos(phase_deg * DEG_TO_RAD));
	return SUNRISET_OK;
}

/**
 * @brief Compute signed lunar elongation minus a target phase angle in [-180, 180).
 * @param utc_sec UTC epoch seconds.
 * @param target_deg Target elongation (0, 90, 180, or 270 deg).
 * @return Signed angular error in degrees.
 */
static double moon_phase_diff(double utc_sec, double target_deg)
{
	double jd = utc_sec / 86400.0 + 2440587.5;
	double moon_lon = 0.0, sun_lon;

	moon_position(jd, &moon_lon, NULL, NULL, NULL);
	sun_lon = sun_ecliptic_lon(jd);
	return wrap_deg_180(norm_deg(moon_lon - sun_lon) - target_deg);
}

/**
 * @brief Find major lunar phase instants (New, First Quarter, Full, Last Quarter) in a UTC range.
 * @param start_utc Range start (inclusive) in UTC epoch seconds.
 * @param end_utc Range end (inclusive) in UTC epoch seconds.
 * @param tz_offset_sec Base UTC offset in seconds.
 * @param dst Optional DST configuration (may be NULL).
 * @param out Output array of lunar phase events.
 * @param max_out Capacity of @p out array.
 * @param count Output number of events written.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_moon_phases_in_range(int64_t start_utc, int64_t end_utc,
				  int tz_offset_sec,
				  const struct sunriset_dst *dst,
				  struct sunriset_moon_phase_event *out,
				  size_t max_out, size_t *count)
{
	static const double targets[4] = { 0.0, 90.0, 180.0, 270.0 };
	static const enum sunriset_moon_phase phases[4] = {
		SUNRISET_MOON_NEW,
		SUNRISET_MOON_FIRST_QUARTER,
		SUNRISET_MOON_FULL,
		SUNRISET_MOON_LAST_QUARTER
	};
	const int64_t step = 21600; /* 6 hours */
	int64_t t;
	size_t n = 0;

	if (!out || !count)
		return SUNRISET_ERR_NULL;
	if (end_utc < start_utc)
		return SUNRISET_ERR_RANGE;
	if (tz_offset_sec < -43200 || tz_offset_sec > 50400)
		return SUNRISET_ERR_RANGE;
	if (dst && sunriset_dst_validate(dst, tz_offset_sec) != SUNRISET_OK)
		return SUNRISET_ERR_DST;

	*count = 0;
	for (t = start_utc; t < end_utc && n < max_out; ) {
		int64_t next_t = t + step;
		int k;

		if (next_t > end_utc)
			next_t = end_utc;

		for (k = 0; k < 4 && n < max_out; k++) {
			double d0 = moon_phase_diff((double)t, targets[k]);
			double d1 = moon_phase_diff((double)next_t, targets[k]);

			/* Guard (d1 - d0) < 90 deg to ignore the +/-180 deg wrap-around jump */
			if (d0 < 0.0 && d1 >= 0.0 && (d1 - d0) < 90.0) {
				double lo = (double)t;
				double hi = (double)next_t;
				double flo = d0;
				int iter;
				int64_t root_ep;
				int dst_off;

				/* 18 bisections shrink the 6 h bracket below 0.1 s */
				for (iter = 0; iter < 18; iter++) {
					double mid = 0.5 * (lo + hi);
					double fmid = moon_phase_diff(
						mid, targets[k]);

					if (fmid < 0.0 && flo < 0.0) {
						lo = mid;
						flo = fmid;
					} else {
						hi = mid;
					}
				}

				root_ep = (int64_t)llround(0.5 * (lo + hi));
				dst_off = dst ? sunriset_dst_offset_at(
					dst, tz_offset_sec, root_ep) : 0;

				out[n].phase = phases[k];
				out[n].utc_epoch = root_ep;
				sunriset_epoch_to_datetime(root_ep,
							   &out[n].utc);
				sunriset_epoch_to_datetime(
					root_ep + tz_offset_sec + dst_off,
					&out[n].local);
				n++;
			}
		}

		t = next_t;
	}

	*count = n;
	return SUNRISET_OK;
}
