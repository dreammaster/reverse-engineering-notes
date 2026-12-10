#include "pano.h"

static double wrapPi(double a) {
	while (a > M_PI) a -= 2 * M_PI;
	while (a <= -M_PI) a += 2 * M_PI;
	return a;
}

double PanoCamera::azimuthColumn(double az) const {
	double C = (3 * M_PI / 2 - az) * ppr, circ = 2 * M_PI * ppr;
	C = fmod(C, circ);
	return C < 0 ? C + circ : C;
}

bool PanoCamera::project(const double w[3], double &sx, double &sy, double &depth) const {
	double dx = w[0] - cam[0], dy = w[1] - cam[1], dz = w[2] - cam[2];
	double rho = sqrt(dx * dx + dy * dy);
	double theta = wrapPi(heading - atan2(dy, dx));
	depth = rho * cos(theta);
	if (depth < 0.05)
		return false;
	sx = vw / 2.0 + focalX() * tan(theta);
	sy = vh / 2.0 - focalY() * dz / depth;
	return true;
}

void PanoCamera::screenToPano(double sx, double sy, double &col, double &row) const {
	double theta = atan((sx - vw / 2.0) / focalX());
	col = azimuthColumn(heading - theta);
	row = 200.0 + (sy - vh / 2.0) / (vh / 2.0) * 200.0 * cos(theta) / zoom;
}
