/*
 * Panorama camera of a QfG5 room (see docs/formats.md, "Panorama camera").
 *
 * Recovered from the viewer class built by sub_49C550 -> sub_41B770 (state), sub_41BEE0 (per column tables) and sub_41C160 (draw):
 *  - the IMG is a cylinder, `ppr = 636.62` columns (= pixels) per radian, 400 rows, horizon at row 200;
 *    absolute column C looks along world azimuth  C / ppr - pi/2  (atan2(dy,dx); validated with RGD entry points, see docs);
 *  - the game view is a pinhole camera at the NOD position looking at azimuth `heading`:
 *        screen x = vw/2 * (1 + A * F * tan(theta)),   theta = azimuth(point) - heading  (screen right = increasing azimuth)
 *        screen y = vh/2 - vh/2 * (ppr * F / 200) * dz / depth,   depth = rho * cos(theta)
 *    with the 640x416 game view (g_app+0x120..0x12C), zoom F = 1 (QGPanoView+0x88),
 *    A = vh * K / vw and K = 4 / (3 sin(pi/8)) = 3.4846 (dbl_566568);
 *  - screen -> panorama: row = 200 + (sy - vh/2) / (vh/2) * 200 * cos(theta) / F (the engine's table 30/34 pair).
 * Unverified: handedness/heading against room scripts (needs the RGD entry points), the relation of ZZZ bytes to distance.
 */
#ifndef QFG5_PANO_H
#define QFG5_PANO_H

#include "gfx.h"
#include <math.h>

struct PanoCamera {
	/* panorama */
	const ImgPano *img;
	double cam[3];             /* NOD camera position (feet) */
	double ppr;                /* columns per radian */
	/* view */
	int vw, vh;
	double zoom;               /* F */
	double heading;            /* azimuth of the view centre, radians */

	PanoCamera() : img(0), ppr(4000.0 / (2 * M_PI)), vw(640), vh(416), zoom(1.0), heading(0) {
		cam[0] = cam[1] = cam[2] = 0;
	}

	double aspectA() const {
		return vh * (4.0 / (3.0 * sin(M_PI / 8))) / vw;
	}
	double focalX() const {
		return vw / 2.0 * aspectA() * zoom;
	}
	double focalY() const {
		return vh / 2.0 * ppr * zoom / 200.0;
	}

	/* azimuth (radians) of absolute cylinder column C (may be fractional) */
	double columnAzimuth(double C) const {
		return C / ppr - M_PI / 2;
	}
	double azimuthColumn(double az) const;   /* absolute column in [0, circ) */

	/* world point (feet) -> screen; returns false if behind the camera. depth = distance along the view axis. */
	bool project(const double w[3], double &sx, double &sy, double &depth) const;

	/* screen pixel -> absolute panorama column and row (row may be outside 0..399) */
	void screenToPano(double sx, double sy, double &col, double &row) const;
	/* inverse of screenToPano: absolute column (may be fractional) and row -> screen pixel; false if the column is more than 90 degrees off the view axis */
	bool panoToScreen(double col, double row, double &sx, double &sy) const;
};

#endif
