/* SPDX-License-Identifier: MIT */
/**
 * @file solar.c
 * @brief NOAA / Jean Meeus solar sunrise, sunset, twilight, and season calculations.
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
 * @brief Normalize an angle in degrees to the range [0, 360).
 * @param deg Angle in degrees.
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
 * @brief Normalize an angle in degrees to [-180, 180).
 * @param deg Angle in degrees.
 * @return Normalized angle in [-180, 180).
 */
static double norm_lon_180(double deg)
{
	double r = fmod(deg + 180.0, 360.0);

	if (r < 0.0)
		r += 360.0;
	return r - 180.0;
}

/**
 * @brief Compute compass azimuth (0..360 deg from North) from lat, dec, and hour angle.
 * @param lat_rad Observer latitude in radians.
 * @param decl_rad Body declination in radians.
 * @param ha_rad Hour angle in radians (negative East/morning, positive West/afternoon).
 * @return Azimuth in degrees [0, 360).
 */
static double calc_azimuth_deg(double lat_rad, double decl_rad, double ha_rad)
{
	double east = -cos(decl_rad) * sin(ha_rad);
	double north = sin(decl_rad) * cos(lat_rad) -
		       cos(decl_rad) * sin(lat_rad) * cos(ha_rad);

	return norm_deg(atan2(east, north) * RAD_TO_DEG);
}

/**
 * @brief Compute apparent solar longitude, declination, and equation of time.
 * @param jd Julian Day number.
 * @param lambda_deg Optional output apparent solar longitude in degrees.
 * @param decl_rad Optional output solar declination in radians.
 * @param eq_time_min Optional output equation of time in minutes.
 */
static void solar_position_full(double jd, double *lambda_deg,
				double *decl_rad, double *eq_time_min)
{
	double t, l0, m, e, c, sun_true_lon, omega, lambda;
	double eps0, eps, y, l0_rad, m_rad;

	/* Julian centuries since J2000.0 (2000-01-01 12:00 TT) */
	t = (jd - 2451545.0) / 36525.0;

	/* Geometric mean longitude, mean anomaly, and Earth orbital eccentricity */
	l0 = norm_deg(280.46646 + t * (36000.76983 + 0.0003032 * t));
	m = 357.52911 + t * (35999.05029 - 0.0001537 * t);
	e = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);

	/* Equation of center and apparent longitude (aberration + lunar node nutation) */
	m_rad = m * DEG_TO_RAD;
	c = sin(m_rad) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
	    sin(2.0 * m_rad) * (0.019993 - 0.000101 * t) +
	    sin(3.0 * m_rad) * 0.000289;

	sun_true_lon = l0 + c;
	omega = 125.04 - 1934.136 * t;
	lambda = norm_deg(sun_true_lon - 0.00569 -
			  0.00478 * sin(omega * DEG_TO_RAD));

	/* Mean and nutation-corrected obliquity of the ecliptic */
	eps0 = 23.0 + (26.0 + (21.448 - t * (46.815 + t * (0.00059 -
	       0.001813 * t))) / 60.0) / 60.0;
	eps = eps0 + 0.00256 * cos(omega * DEG_TO_RAD);

	if (lambda_deg)
		*lambda_deg = lambda;
	if (decl_rad)
		*decl_rad = asin(sin(eps * DEG_TO_RAD) *
				 sin(lambda * DEG_TO_RAD));

	if (eq_time_min) {
		y = tan((eps * DEG_TO_RAD) * 0.5);
		y *= y;
		l0_rad = l0 * DEG_TO_RAD;

		*eq_time_min = 4.0 * RAD_TO_DEG *
			(y * sin(2.0 * l0_rad) -
			 2.0 * e * sin(m_rad) +
			 4.0 * e * y * sin(m_rad) * cos(2.0 * l0_rad) -
			 0.5 * y * y * sin(4.0 * l0_rad) -
			 1.25 * e * e * sin(2.0 * m_rad));
	}
}

/**
 * @brief Compute solar declination and equation of time for a Julian Day.
 * @param jd Julian Day number.
 * @param decl_rad Output solar declination in radians.
 * @param eq_time_min Output equation of time in minutes.
 */
static void solar_position(double jd, double *decl_rad, double *eq_time_min)
{
	solar_position_full(jd, NULL, decl_rad, eq_time_min);
}

/**
 * @brief Compute the effective solar zenith angle including height dip.
 * @param p Solar calculation parameters.
 * @param zenith_deg Output zenith angle in degrees.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_calc_zenith(const struct sunriset_params *p, double *zenith_deg)
{
	double base, dip = 0.0;

	if (!p || !zenith_deg)
		return SUNRISET_ERR_NULL;
	if (p->height_m < 0.0 || isnan(p->height_m) || isinf(p->height_m))
		return SUNRISET_ERR_RANGE;
	if (p->screening_height_m < 0.0 || isnan(p->screening_height_m) ||
	    isinf(p->screening_height_m))
		return SUNRISET_ERR_RANGE;
	if (p->screening_height_m > 0.0 && p->screening_height_m > p->height_m)
		return SUNRISET_ERR_INVALID;

	switch (p->event) {
	case SUNRISET_EVENT_OFFICIAL:
		base = p->no_refraction ?
			SUNRISET_ZENITH_NO_REFRACTION :
			SUNRISET_ZENITH_OFFICIAL;
		break;
	case SUNRISET_EVENT_CIVIL:
		if (p->height_m > 0.0 || p->screening_height_m > 0.0 ||
		    p->no_refraction)
			return SUNRISET_ERR_INVALID;
		*zenith_deg = SUNRISET_ZENITH_CIVIL;
		return SUNRISET_OK;
	case SUNRISET_EVENT_NAUTICAL:
		if (p->height_m > 0.0 || p->screening_height_m > 0.0 ||
		    p->no_refraction)
			return SUNRISET_ERR_INVALID;
		*zenith_deg = SUNRISET_ZENITH_NAUTICAL;
		return SUNRISET_OK;
	case SUNRISET_EVENT_ASTRONOMICAL:
		if (p->height_m > 0.0 || p->screening_height_m > 0.0 ||
		    p->no_refraction)
			return SUNRISET_ERR_INVALID;
		*zenith_deg = SUNRISET_ZENITH_ASTRONOMICAL;
		return SUNRISET_OK;
	case SUNRISET_EVENT_CUSTOM:
		if (p->no_refraction)
			return SUNRISET_ERR_INVALID;
		if (p->custom_angle_deg < -89.9 || p->custom_angle_deg > 89.9 ||
		    isnan(p->custom_angle_deg))
			return SUNRISET_ERR_RANGE;
		base = 90.0 - p->custom_angle_deg;
		break;
	default:
		return SUNRISET_ERR_INVALID;
	}

	if (p->height_m > 0.0) {
		/* Geometric dip for a ray tangent to screening_height_m (e.g. ozone layer) */
		double ratio = (SUNRISET_EARTH_RADIUS_M +
				p->screening_height_m) /
			       (SUNRISET_EARTH_RADIUS_M + p->height_m);
		if (ratio > 1.0)
			ratio = 1.0;
		dip = acos(ratio) * RAD_TO_DEG;
	}

	*zenith_deg = base + dip;
	return SUNRISET_OK;
}

/**
 * @brief Populate a sunriset_time structure from a UTC event time in seconds.
 * @param out Destination time structure.
 * @param utc_sec Seconds since 00:00:00 UTC of the requested calendar date.
 * @param date_epoch_utc Unix epoch timestamp of 00:00:00 UTC of the date.
 * @param p Calculation parameters (timezone and DST).
 */
static void fill_time(struct sunriset_time *out, double utc_sec,
		      int64_t date_epoch_utc, const struct sunriset_params *p)
{
	int64_t event_epoch;
	int dst_off;
	double local_sec, day_sec;
	int total_sec, day_offset;

	event_epoch = date_epoch_utc + (int64_t)llround(utc_sec);
	dst_off = sunriset_dst_offset_at(&p->dst, p->tz_offset_sec,
					 event_epoch);
	local_sec = utc_sec + (double)p->tz_offset_sec + (double)dst_off;

	total_sec = (int)llround(local_sec);
	if (total_sec >= 0) {
		day_offset = total_sec / 86400;
		day_sec = (double)(total_sec % 86400);
	} else {
		/* Floor-divide negative seconds so day_sec remains in [0, 86400) */
		day_offset = (total_sec - 86399) / 86400;
		day_sec = (double)(total_sec - day_offset * 86400);
	}

	out->valid = 1;
	out->utc_sec = utc_sec;
	out->local_sec = local_sec;
	out->day_offset = day_offset;
	out->hour = (int)day_sec / 3600;
	out->min = ((int)day_sec % 3600) / 60;
	out->sec = (int)day_sec % 60;
}

/**
 * @brief Solve the solar hour angle for a given latitude, declination, and zenith.
 * @param lat_rad Observer latitude in radians.
 * @param decl_rad Solar declination in radians.
 * @param zenith_rad Target zenith angle in radians.
 * @param ha_deg Output hour angle in degrees (when returning 0).
 * @return 0 on normal crossing, +1 on polar day, -1 on polar night.
 */
static int solve_hour_angle(double lat_rad, double decl_rad,
			    double zenith_rad, double *ha_deg)
{
	double num, den, cos_ha;

	num = cos(zenith_rad) - sin(lat_rad) * sin(decl_rad);
	den = cos(lat_rad) * cos(decl_rad);

	/* At the exact poles cos(lat) == 0; sign of num decides polar day vs night */
	if (fabs(den) <= 1e-12)
		return (num <= 0.0) ? 1 : -1;

	cos_ha = num / den;
	if (cos_ha < -1.0)
		return 1;	/* polar day */
	if (cos_ha > 1.0)
		return -1;	/* polar night */

	*ha_deg = acos(cos_ha) * RAD_TO_DEG;
	return 0;
}

/**
 * @brief Calculate sunrise, sunset, solar noon, and daylight/night durations.
 * @param d Target calendar date.
 * @param p Calculation parameters.
 * @param res Output solar calculation result.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_calc(const struct sunriset_date *d,
		  const struct sunriset_params *p,
		  struct sunriset_result *res)
{
	struct sunriset_datetime dt0;
	int64_t date_epoch_utc;
	double jd0, zenith_deg, zenith_rad, lat_rad;
	double decl, eot, noon_utc_min, noon_local_min;
	double day_shift_min = 0.0;
	double ha_deg = 0.0;
	double rise_utc_min, set_utc_min;
	int state, err, iter;

	if (!d || !p || !res)
		return SUNRISET_ERR_NULL;
	if (!sunriset_date_valid(d))
		return SUNRISET_ERR_DATE;
	if (p->lat < -90.0 || p->lat > 90.0 || isnan(p->lat) ||
	    p->lon < -180.0 || p->lon > 180.0 || isnan(p->lon))
		return SUNRISET_ERR_RANGE;
	if (p->tz_offset_sec < -43200 || p->tz_offset_sec > 50400)
		return SUNRISET_ERR_RANGE;

	err = sunriset_dst_validate(&p->dst, p->tz_offset_sec);
	if (err != SUNRISET_OK)
		return err;

	err = sunriset_calc_zenith(p, &zenith_deg);
	if (err != SUNRISET_OK)
		return err;

	memset(res, 0, sizeof(*res));
	res->date = *d;
	res->zenith_deg = zenith_deg;

	dt0.year = d->year;
	dt0.month = d->month;
	dt0.day = d->day;
	dt0.hour = 0;
	dt0.min = 0;
	dt0.sec = 0;
	err = sunriset_datetime_to_epoch(&dt0, &date_epoch_utc);
	if (err != SUNRISET_OK)
		return err;

	jd0 = sunriset_julian_day(d);
	lat_rad = p->lat * DEG_TO_RAD;

	/*
	 * Center the solar day on the solar noon that falls on the
	 * requested calendar date in the active output timezone
	 * (mean solar noon is 12:00 UTC minus 4 min per degree east).
	 */
	noon_utc_min = 720.0 - 4.0 * p->lon;
	noon_local_min = noon_utc_min + (double)p->tz_offset_sec / 60.0;
	while (noon_local_min < 0.0) {
		day_shift_min += 1440.0;
		noon_local_min += 1440.0;
	}
	while (noon_local_min >= 1440.0) {
		day_shift_min -= 1440.0;
		noon_local_min -= 1440.0;
	}

	/* Refine solar noon (2 passes) */
	noon_utc_min = 720.0 - 4.0 * p->lon + day_shift_min;
	for (iter = 0; iter < 2; iter++) {
		solar_position(jd0 + noon_utc_min / 1440.0, &decl, &eot);
		noon_utc_min = 720.0 - 4.0 * p->lon - eot + day_shift_min;
	}
	fill_time(&res->noon, noon_utc_min * 60.0, date_epoch_utc, p);
	res->noon_el_deg = 90.0 - fabs(p->lat - decl * RAD_TO_DEG);

	/* Guard extreme orbital heights where zenith >= 180 deg */
	if (zenith_deg >= 180.0) {
		res->status = SUNRISET_STATUS_POLAR_DAY;
		res->daylight_sec = 86400.0;
		res->night_sec = 0.0;
		return SUNRISET_OK;
	}

	zenith_rad = zenith_deg * DEG_TO_RAD;
	state = solve_hour_angle(lat_rad, decl, zenith_rad, &ha_deg);
	if (state > 0) {
		res->status = SUNRISET_STATUS_POLAR_DAY;
		res->daylight_sec = 86400.0;
		res->night_sec = 0.0;
		return SUNRISET_OK;
	}
	if (state < 0) {
		res->status = SUNRISET_STATUS_POLAR_NIGHT;
		res->daylight_sec = 0.0;
		res->night_sec = 86400.0;
		return SUNRISET_OK;
	}

	/* Refine sunrise (2 passes at estimated sunrise instant) */
	{
		double r_ha = ha_deg;
		double r_decl = decl;

		rise_utc_min = noon_utc_min - 4.0 * ha_deg;
		for (iter = 0; iter < 2; iter++) {
			solar_position(jd0 + rise_utc_min / 1440.0,
				       &r_decl, &eot);
			state = solve_hour_angle(lat_rad, r_decl,
						 zenith_rad, &r_ha);
			if (state != 0)
				break;
			rise_utc_min = 720.0 - 4.0 * (p->lon + r_ha) - eot +
				       day_shift_min;
		}
		if (state > 0) {
			res->status = SUNRISET_STATUS_POLAR_DAY;
			res->daylight_sec = 86400.0;
			res->night_sec = 0.0;
			return SUNRISET_OK;
		}
		if (state < 0) {
			res->status = SUNRISET_STATUS_POLAR_NIGHT;
			res->daylight_sec = 0.0;
			res->night_sec = 86400.0;
			return SUNRISET_OK;
		}
		res->sunrise_az_deg = calc_azimuth_deg(lat_rad, r_decl,
						       -r_ha * DEG_TO_RAD);
	}

	/* Refine sunset (2 passes at estimated sunset instant) */
	{
		double s_ha = ha_deg;
		double s_decl = decl;

		set_utc_min = noon_utc_min + 4.0 * ha_deg;
		for (iter = 0; iter < 2; iter++) {
			solar_position(jd0 + set_utc_min / 1440.0,
				       &s_decl, &eot);
			state = solve_hour_angle(lat_rad, s_decl,
						 zenith_rad, &s_ha);
			if (state != 0)
				break;
			set_utc_min = 720.0 - 4.0 * (p->lon - s_ha) - eot +
				      day_shift_min;
		}
		if (state > 0) {
			res->status = SUNRISET_STATUS_POLAR_DAY;
			res->daylight_sec = 86400.0;
			res->night_sec = 0.0;
			return SUNRISET_OK;
		}
		if (state < 0) {
			res->status = SUNRISET_STATUS_POLAR_NIGHT;
			res->daylight_sec = 0.0;
			res->night_sec = 86400.0;
			return SUNRISET_OK;
		}
		res->sunset_az_deg = calc_azimuth_deg(lat_rad, s_decl,
						      s_ha * DEG_TO_RAD);
	}

	res->status = SUNRISET_STATUS_NORMAL;
	fill_time(&res->sunrise, rise_utc_min * 60.0, date_epoch_utc, p);
	fill_time(&res->sunset, set_utc_min * 60.0, date_epoch_utc, p);

	res->daylight_sec = (set_utc_min - rise_utc_min) * 60.0;
	if (res->daylight_sec < 0.0)
		res->daylight_sec = 0.0;
	if (res->daylight_sec > 86400.0)
		res->daylight_sec = 86400.0;
	res->night_sec = 86400.0 - res->daylight_sec;

	return SUNRISET_OK;
}

/**
 * @brief Return the human-readable name for a solstice or equinox event.
 * @param s Season enum value.
 * @return Static null-terminated name string.
 */
const char *sunriset_season_name(enum sunriset_season s)
{
	switch (s) {
	case SUNRISET_SEASON_MARCH_EQUINOX:
		return "March Equinox";
	case SUNRISET_SEASON_JUNE_SOLSTICE:
		return "June Solstice";
	case SUNRISET_SEASON_SEPTEMBER_EQUINOX:
		return "September Equinox";
	case SUNRISET_SEASON_DECEMBER_SOLSTICE:
		return "December Solstice";
	default:
		return "None";
	}
}

/**
 * @brief Compute the UTC Julian Day of a solstice or equinox (Meeus Ch. 27).
 * @param year Gregorian year.
 * @param index Event index: 0=March, 1=June, 2=September, 3=December.
 * @return Approximate UTC Julian Day of the seasonal instant.
 */
static double calc_season_jd(int year, int index)
{
	static const double a_coeff[24] = {
		485, 203, 199, 182, 156, 136,  77,  74,
		 70,  58,  52,  50,  45,  44,  29,  18,
		 17,  16,  14,  12,  12,  12,   9,   8
	};
	static const double b_coeff[24] = {
		324.96, 337.23, 342.08,  27.85,  73.14, 171.52,
		222.54, 296.72, 243.58, 119.81, 297.17,  21.02,
		247.54, 325.15,  60.93, 155.12, 288.79, 198.04,
		199.76,  95.39, 287.11, 320.81, 227.73,  15.45
	};
	static const double c_coeff[24] = {
		 1934.136, 32964.467,    20.186, 445267.112, 45036.886,
		22518.443, 65928.934,  3034.906,   9037.513, 33718.147,
		  150.678,  2281.226, 29929.562,  31555.956,  4443.417,
		67555.328,  4562.452, 62894.029,  31436.921, 14577.848,
		31931.756, 34777.259,  1222.114,  16859.074
	};
	double y = ((double)year - 2000.0) / 1000.0;
	double y2 = y * y;
	double y3 = y2 * y;
	double y4 = y3 * y;
	double jde0, t, w, dl, s = 0.0;
	int i;

	switch (index) {
	case 0: /* March equinox */
		jde0 = 2451623.80984 + 365242.37404 * y + 0.05169 * y2 -
		       0.00411 * y3 - 0.00057 * y4;
		break;
	case 1: /* June solstice */
		jde0 = 2451716.56767 + 365241.62603 * y + 0.00325 * y2 +
		       0.00888 * y3 - 0.00030 * y4;
		break;
	case 2: /* September equinox */
		jde0 = 2451810.21715 + 365242.01767 * y - 0.11575 * y2 +
		       0.00337 * y3 + 0.00078 * y4;
		break;
	default: /* December solstice */
		jde0 = 2451900.05952 + 365242.74049 * y - 0.06223 * y2 -
		       0.00823 * y3 + 0.00032 * y4;
		break;
	}

	t = (jde0 - 2451545.0) / 36525.0;
	w = 35999.373 * t - 2.47;
	dl = 1.0 + 0.0334 * cos(w * DEG_TO_RAD) +
	     0.0007 * cos(2.0 * w * DEG_TO_RAD);

	for (i = 0; i < 24; i++)
		s += a_coeff[i] * cos((b_coeff[i] + c_coeff[i] * t) * DEG_TO_RAD);

	/* Convert TT (JDE) to approximate UTC using Delta-T (~69s near 2026) */
	return jde0 + (0.00001 * s) / dl - 69.0 / 86400.0;
}

/**
 * @brief Calculate all four solstices and equinoxes for a Gregorian year.
 * @param year Gregorian year (1583..9999).
 * @param tz_offset_sec Base UTC offset in seconds.
 * @param dst Optional manual DST configuration (may be NULL).
 * @param out Array of 4 @ref sunriset_season_event structures to fill.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_seasons_for_year(int year, int tz_offset_sec,
			      const struct sunriset_dst *dst,
			      struct sunriset_season_event out[4])
{
	static const enum sunriset_season types[4] = {
		SUNRISET_SEASON_MARCH_EQUINOX,
		SUNRISET_SEASON_JUNE_SOLSTICE,
		SUNRISET_SEASON_SEPTEMBER_EQUINOX,
		SUNRISET_SEASON_DECEMBER_SOLSTICE
	};
	int i;

	if (!out)
		return SUNRISET_ERR_NULL;
	if (year < 1583 || year > 9999)
		return SUNRISET_ERR_RANGE;
	if (tz_offset_sec < -43200 || tz_offset_sec > 50400)
		return SUNRISET_ERR_RANGE;
	if (dst && sunriset_dst_validate(dst, tz_offset_sec) != SUNRISET_OK)
		return SUNRISET_ERR_DST;

	for (i = 0; i < 4; i++) {
		double jd = calc_season_jd(year, i);
		int64_t epoch_utc = (int64_t)llround((jd - 2440587.5) * 86400.0);
		int dst_off = dst ? sunriset_dst_offset_at(dst, tz_offset_sec,
							   epoch_utc) : 0;

		out[i].type = types[i];
		out[i].utc_epoch = epoch_utc;
		sunriset_epoch_to_datetime(epoch_utc, &out[i].utc);
		sunriset_epoch_to_datetime(epoch_utc + tz_offset_sec + dst_off,
					   &out[i].local);
	}

	return SUNRISET_OK;
}

/**
 * @brief Calculate instantaneous solar azimuth, elevation, and subsolar point.
 * @param utc_epoch UTC Unix epoch timestamp in seconds.
 * @param lat Observer latitude in degrees (-90..+90).
 * @param lon Observer longitude in degrees (-180..+180).
 * @param out Output instantaneous sky position.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_solar_position(int64_t utc_epoch, double lat, double lon,
			    struct sunriset_sky_pos *out)
{
	double jd, decl_rad, eot_min, utc_min, tst, ha_deg, ha_rad, lat_rad;
	double sin_el;

	if (!out)
		return SUNRISET_ERR_NULL;
	if (isnan(lat) || isnan(lon) ||
	    lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0)
		return SUNRISET_ERR_RANGE;

	jd = (double)utc_epoch / 86400.0 + 2440587.5;
	solar_position(jd, &decl_rad, &eot_min);

	utc_min = fmod((double)utc_epoch / 60.0, 1440.0);
	if (utc_min < 0.0)
		utc_min += 1440.0;

	/* True solar time in minutes; subsolar longitude is where TST == 12:00 (720 min) */
	tst = utc_min + eot_min + 4.0 * lon;
	ha_deg = norm_lon_180(tst / 4.0 - 180.0);
	ha_rad = ha_deg * DEG_TO_RAD;
	lat_rad = lat * DEG_TO_RAD;

	sin_el = sin(lat_rad) * sin(decl_rad) +
		 cos(lat_rad) * cos(decl_rad) * cos(ha_rad);
	if (sin_el > 1.0)
		sin_el = 1.0;
	if (sin_el < -1.0)
		sin_el = -1.0;

	memset(out, 0, sizeof(*out));
	out->elevation_deg = asin(sin_el) * RAD_TO_DEG;
	out->azimuth_deg = calc_azimuth_deg(lat_rad, decl_rad, ha_rad);
	out->declination_deg = decl_rad * RAD_TO_DEG;
	out->subpoint_lat = decl_rad * RAD_TO_DEG;
	out->subpoint_lon = norm_lon_180((720.0 - utc_min - eot_min) / 4.0);
	return SUNRISET_OK;
}

/**
 * @brief Find overlapping greyline windows between two locations on a date.
 * @param d Target calendar date.
 * @param p1 Origin QTH parameters.
 * @param p2 Target DX QTH parameters.
 * @param half_window_min Half-width of each greyline band in minutes (> 0).
 * @param out Output array of up to 4 overlapping windows.
 * @param count Output count of overlaps found.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_greyline_overlap(const struct sunriset_date *d,
			      const struct sunriset_params *p1,
			      const struct sunriset_params *p2,
			      double half_window_min,
			      struct sunriset_greyline_window out[4],
			      size_t *count)
{
	struct sunriset_result r1;
	struct sunriset_datetime dt0;
	int64_t ep0, half_sec;
	int64_t ev1_t[2];
	int ev1_rise[2];
	int n1 = 0;
	int64_t ev2_t[6];
	int ev2_rise[6];
	int n2 = 0;
	int err, i, j, off;
	size_t found = 0;

	if (!d || !p1 || !p2 || !out || !count)
		return SUNRISET_ERR_NULL;
	if (isnan(half_window_min) || isinf(half_window_min) ||
	    half_window_min <= 0.0 || half_window_min > 360.0)
		return SUNRISET_ERR_RANGE;

	*count = 0;
	err = sunriset_calc(d, p1, &r1);
	if (err != SUNRISET_OK)
		return err;

	dt0 = (struct sunriset_datetime){ d->year, d->month, d->day, 0, 0, 0 };
	err = sunriset_datetime_to_epoch(&dt0, &ep0);
	if (err != SUNRISET_OK)
		return err;

	if (r1.status == SUNRISET_STATUS_NORMAL) {
		if (r1.sunrise.valid) {
			ev1_t[n1] = ep0 + (int64_t)llround(r1.sunrise.utc_sec);
			ev1_rise[n1++] = 1;
		}
		if (r1.sunset.valid) {
			ev1_t[n1] = ep0 + (int64_t)llround(r1.sunset.utc_sec);
			ev1_rise[n1++] = 0;
		}
	}

	/* Evaluate QTH2 across d-1, d, d+1 to cover any timezone shift */
	for (off = -1; off <= 1; off++) {
		struct sunriset_date d2 = *d;
		struct sunriset_result r2;
		int64_t ep2;

		if (off == -1 && sunriset_date_prev(&d2) != SUNRISET_OK)
			continue;
		if (off == 1 && sunriset_date_next(&d2) != SUNRISET_OK)
			continue;
		err = sunriset_calc(&d2, p2, &r2);
		if (err != SUNRISET_OK)
			return err;
		if (r2.status != SUNRISET_STATUS_NORMAL)
			continue;
		ep2 = ep0 + (int64_t)off * 86400;
		if (r2.sunrise.valid && n2 < 6) {
			ev2_t[n2] = ep2 + (int64_t)llround(r2.sunrise.utc_sec);
			ev2_rise[n2++] = 1;
		}
		if (r2.sunset.valid && n2 < 6) {
			ev2_t[n2] = ep2 + (int64_t)llround(r2.sunset.utc_sec);
			ev2_rise[n2++] = 0;
		}
	}

	half_sec = (int64_t)llround(half_window_min * 60.0);

	for (i = 0; i < n1; i++) {
		int64_t s1 = ev1_t[i] - half_sec;
		int64_t e1 = ev1_t[i] + half_sec;

		for (j = 0; j < n2; j++) {
			int64_t s2 = ev2_t[j] - half_sec;
			int64_t e2 = ev2_t[j] + half_sec;
			int64_t ov_s = (s1 > s2) ? s1 : s2;
			int64_t ov_e = (e1 < e2) ? e1 : e2;

			if (ov_e > ov_s && found < 4) {
				int dst_s = sunriset_dst_offset_at(
					&p1->dst, p1->tz_offset_sec, ov_s);
				int dst_e = sunriset_dst_offset_at(
					&p1->dst, p1->tz_offset_sec, ov_e);

				out[found].start_utc = ov_s;
				out[found].end_utc = ov_e;
				out[found].duration_sec = (int)(ov_e - ov_s);
				out[found].qth1_is_sunrise = ev1_rise[i];
				out[found].qth2_is_sunrise = ev2_rise[j];
				sunriset_epoch_to_datetime(
					ov_s + p1->tz_offset_sec + dst_s,
					&out[found].start_local);
				sunriset_epoch_to_datetime(
					ov_e + p1->tz_offset_sec + dst_e,
					&out[found].end_local);
				found++;
			}
		}
	}

	/* Sort chronologically by start_utc */
	for (i = 0; i < (int)found; i++) {
		for (j = i + 1; j < (int)found; j++) {
			if (out[j].start_utc < out[i].start_utc) {
				struct sunriset_greyline_window tmp = out[i];

				out[i] = out[j];
				out[j] = tmp;
			}
		}
	}

	*count = found;
	return SUNRISET_OK;
}
