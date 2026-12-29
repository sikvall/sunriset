/* SPDX-License-Identifier: MIT */
/**
 * @file grid.c
 * @brief Maidenhead grid locator decoding and encoding functions.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "sunriset.h"

/**
 * @brief Decode a 4-, 6-, or 8-character Maidenhead grid locator to center lat/lon.
 * @param grid Null-terminated Maidenhead locator (case-insensitive).
 * @param lat Output latitude in decimal degrees.
 * @param lon Output longitude in decimal degrees.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_grid_to_latlon(const char *grid, double *lat, double *lon)
{
	size_t len;
	int f_lon, f_lat, s_lon, s_lat;
	double out_lon, out_lat;
	double lon_step, lat_step;

	if (!grid || !lat || !lon)
		return SUNRISET_ERR_NULL;

	len = strlen(grid);
	if (len != 4 && len != 6 && len != 8)
		return SUNRISET_ERR_GRID;

	/* Field: A-R */
	f_lon = toupper((unsigned char)grid[0]) - 'A';
	f_lat = toupper((unsigned char)grid[1]) - 'A';
	if (f_lon < 0 || f_lon > 17 || f_lat < 0 || f_lat > 17)
		return SUNRISET_ERR_GRID;

	/* Square: 0-9 */
	if (!isdigit((unsigned char)grid[2]) ||
	    !isdigit((unsigned char)grid[3]))
		return SUNRISET_ERR_GRID;
	s_lon = grid[2] - '0';
	s_lat = grid[3] - '0';

	out_lon = -180.0 + f_lon * 20.0 + s_lon * 2.0;
	out_lat = -90.0 + f_lat * 10.0 + s_lat * 1.0;
	lon_step = 2.0;
	lat_step = 1.0;

	if (len >= 6) {
		int sub_lon, sub_lat;

		/* Subsquare: A-X */
		sub_lon = toupper((unsigned char)grid[4]) - 'A';
		sub_lat = toupper((unsigned char)grid[5]) - 'A';
		if (sub_lon < 0 || sub_lon > 23 ||
		    sub_lat < 0 || sub_lat > 23)
			return SUNRISET_ERR_GRID;

		lon_step = 2.0 / 24.0;
		lat_step = 1.0 / 24.0;
		out_lon += sub_lon * lon_step;
		out_lat += sub_lat * lat_step;
	}

	if (len == 8) {
		int ext_lon, ext_lat;

		/* Extended square: 0-9 */
		if (!isdigit((unsigned char)grid[6]) ||
		    !isdigit((unsigned char)grid[7]))
			return SUNRISET_ERR_GRID;
		ext_lon = grid[6] - '0';
		ext_lat = grid[7] - '0';

		lon_step /= 10.0;
		lat_step /= 10.0;
		out_lon += ext_lon * lon_step;
		out_lat += ext_lat * lat_step;
	}

	/* Center of the grid cell */
	*lon = out_lon + lon_step * 0.5;
	*lat = out_lat + lat_step * 0.5;
	return SUNRISET_OK;
}

/**
 * @brief Encode decimal latitude/longitude into a Maidenhead grid locator.
 * @param lat Latitude in degrees (-90..+90).
 * @param lon Longitude in degrees (-180..+180).
 * @param precision Output locator length: 4, 6, or 8 characters.
 * @param buf Destination string buffer.
 * @param buf_size Size of @p buf in bytes (must be >= precision + 1).
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_latlon_to_grid(double lat, double lon, int precision,
			    char *buf, size_t buf_size)
{
	double adj_lon, adj_lat;
	int f_lon, f_lat, s_lon, s_lat;

	if (!buf)
		return SUNRISET_ERR_NULL;
	if (precision != 4 && precision != 6 && precision != 8)
		return SUNRISET_ERR_INVALID;
	if (buf_size < (size_t)precision + 1)
		return SUNRISET_ERR_BUFFER;
	if (isnan(lat) || isnan(lon) ||
	    lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0)
		return SUNRISET_ERR_RANGE;

	adj_lon = lon + 180.0;
	adj_lat = lat + 90.0;
	/* Clamp +180E/+90N just below the upper bound so floor() stays in field 'R' */
	if (adj_lon >= 360.0)
		adj_lon = 359.999999;
	if (adj_lat >= 180.0)
		adj_lat = 179.999999;

	f_lon = (int)floor(adj_lon / 20.0);
	f_lat = (int)floor(adj_lat / 10.0);
	adj_lon -= f_lon * 20.0;
	adj_lat -= f_lat * 10.0;

	s_lon = (int)floor(adj_lon / 2.0);
	s_lat = (int)floor(adj_lat / 1.0);
	adj_lon -= s_lon * 2.0;
	adj_lat -= s_lat * 1.0;

	buf[0] = (char)('A' + f_lon);
	buf[1] = (char)('A' + f_lat);
	buf[2] = (char)('0' + s_lon);
	buf[3] = (char)('0' + s_lat);

	if (precision >= 6) {
		int sub_lon, sub_lat;

		adj_lon *= 12.0;	/* / (2.0 / 24.0) */
		adj_lat *= 24.0;	/* / (1.0 / 24.0) */
		sub_lon = (int)floor(adj_lon);
		sub_lat = (int)floor(adj_lat);
		if (sub_lon > 23)
			sub_lon = 23;
		if (sub_lat > 23)
			sub_lat = 23;
		adj_lon -= sub_lon;
		adj_lat -= sub_lat;

		buf[4] = (char)('a' + sub_lon);
		buf[5] = (char)('a' + sub_lat);

		if (precision == 8) {
			int ext_lon = (int)floor(adj_lon * 10.0);
			int ext_lat = (int)floor(adj_lat * 10.0);

			if (ext_lon > 9)
				ext_lon = 9;
			if (ext_lat > 9)
				ext_lat = 9;
			buf[6] = (char)('0' + ext_lon);
			buf[7] = (char)('0' + ext_lat);
		}
	}

	buf[precision] = '\0';
	return SUNRISET_OK;
}

/**
 * @brief Compute great-circle distance and bearings between two coordinates.
 * @param lat1 Origin latitude in degrees (-90..+90).
 * @param lon1 Origin longitude in degrees (-180..+180).
 * @param lat2 Destination latitude in degrees (-90..+90).
 * @param lon2 Destination longitude in degrees (-180..+180).
 * @param out Output great-circle path metrics.
 * @return SUNRISET_OK on success, or negative @ref sunriset_err.
 */
int sunriset_geodesic(double lat1, double lon1, double lat2, double lon2,
		      struct sunriset_path *out)
{
	const double deg2rad = 0.017453292519943295769236907684886;
	const double rad2deg = 57.295779513082320876798154814105;
	double phi1, phi2, dphi, dlam, sin_dp, sin_dl, a, c, y, x, brg;

	if (!out)
		return SUNRISET_ERR_NULL;
	if (isnan(lat1) || isnan(lon1) || isnan(lat2) || isnan(lon2) ||
	    lat1 < -90.0 || lat1 > 90.0 || lon1 < -180.0 || lon1 > 180.0 ||
	    lat2 < -90.0 || lat2 > 90.0 || lon2 < -180.0 || lon2 > 180.0)
		return SUNRISET_ERR_RANGE;

	phi1 = lat1 * deg2rad;
	phi2 = lat2 * deg2rad;
	dphi = (lat2 - lat1) * deg2rad;
	dlam = (lon2 - lon1) * deg2rad;

	sin_dp = sin(dphi * 0.5);
	sin_dl = sin(dlam * 0.5);
	/* Clamp haversine argument against floating-point overshoot at antipodes */
	a = sin_dp * sin_dp + cos(phi1) * cos(phi2) * sin_dl * sin_dl;
	if (a > 1.0)
		a = 1.0;
	if (a < 0.0)
		a = 0.0;
	c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));

	out->distance_km = (SUNRISET_EARTH_RADIUS_M / 1000.0) * c;
	out->distance_mi = out->distance_km / 1.609344;

	y = sin(dlam) * cos(phi2);
	x = cos(phi1) * sin(phi2) - sin(phi1) * cos(phi2) * cos(dlam);
	brg = fmod(atan2(y, x) * rad2deg + 360.0, 360.0);
	out->bearing_short_deg = brg;
	out->bearing_long_deg = fmod(brg + 180.0, 360.0);

	return SUNRISET_OK;
}
