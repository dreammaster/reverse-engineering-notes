/*
 * Software renderer for a QfG5 room view (640x416): the panorama seen through the PanoCamera (pano.h) as background, a depth buffer derived from the room's ZZZ depth map,
 * and textured, depth-tested 3-D models (model.h) in room coordinates (feet, z up).  Output is RGBA8.
 *
 * ASSUMPTIONS (unverified, see docs/formats.md): ZZZ byte -> distance is `rho = byte * depthScale` with depthScale = NodInfo.unknown38 / 255 (distance from the camera in feet,
 * measured horizontally); models are 12 units per foot with their local y mirrored to the panorama's world; shading is a fixed approximation of the engine's lookup-table shading.
 */
#ifndef QFG5_RENDER_H
#define QFG5_RENDER_H

#include "particles.h"
#include "gfx.h"
#include "water.h"
#include "model.h"
#include "pano.h"
#include <vector>

class Renderer {
public:
	Renderer(int w = 640, int h = 416);

	/* The room data must outlive the renderer. `zzz` may be 0 (no occlusion). */
	void setRoom(const NodInfo *nod, const ImgPano *pano, const std::vector<uint8_t> *zzz);
	void setHeading(double radians) {
		_cam.heading = radians;
	}
	void setZoom(double z) {
		_cam.zoom = z;
	}
	void setDepthScale(double s) {
		_depthScale = s;
	}
	PanoCamera &camera() {
		return _cam;
	}

	/* Room overlay sprites (GRA ids >= 200000, column-major, decoded with graDecode(..., true)). They are painted into the panorama itself: header x is mirrored
	   within the columns the panorama image has, so the first one covered is `columns - ((x - firstColumn) mod circumference) - w` of the image; y is the
	   panorama row. Sub-frames are animation frames. */
	void clearOverlays();
	void setOverlay(int slot, const GraImage *gra, uint32_t sub);   /* slot = any small integer; sub-frame index */
	/* Rippling water over the background and the overlays as it looks at time `ms`; NULL for none. setRoom clears it. */
	void setRipples(const std::vector<WaterRipple> *ripples, uint32_t ms);

	/* Clears the frame: draws the background and resets the depth buffer from the ZZZ map. */
	void beginFrame();

	/* Draws the model posed with anim frame `frame`, feet at (pos[0], pos[1], pos[2]), facing azimuth `yaw`. Returns the number of triangles rasterised. */
	size_t drawModel(const MdlModel &model, const AnmAnim &anim, uint32_t frame, const double pos[3], double yaw, double unitsPerFoot = 12.0, int onlyPart = -1, double tumble = 0, bool standing = true,
	                 double opacity = 1.0, uint64_t hidden = 0, const ModelTint &tint = ModelTint());

	/// One particle, as Particles_Draw does it: a dot, opaque, or a line or a glow added to the picture; nothing within 5 ft of the eye.
	void drawParticle(const Particle &p);

	int width() const {
		return _w;
	}
	int height() const {
		return _h;
	}
	const std::vector<uint8_t> &rgba() const {
		return _rgba;
	}

private:
	struct Vtx {
		float sx, sy, ow, uow, vow;
	};
	void triangle(const Vtx &a, const Vtx &b, const Vtx &c, const MdlTexture *tex, const uint8_t pal[256][3], const float shade[3]);

	int _w, _h;
	PanoCamera _cam;
	const NodInfo *_nod;
	const ImgPano *_pano;
	const std::vector<uint8_t> *_zzz;
	double _depthScale;
	std::vector<uint8_t> _rgba;
	struct Overlay {
		const GraImage *gra;
		uint32_t sub;
	};
	std::vector<Overlay> _overlays;
	std::vector<uint8_t> _bg;           /* panorama + overlays, RGB, [column * height + row] * 3 */
	std::vector<uint8_t> _depth;        ///< the ZZZ map with that of the overlays that bring their own, [row * columns + column]
	bool _bgDirty, _overlaysDirty;
	struct Rect {
		int x, y, w, h;   ///< in the panorama image
	};
	std::vector<Rect> _painted;         ///< what the overlays cover in _bg
	void backgroundPixel(int col, int row);
	/// Wrap `col` if the panorama goes all the way round; false if the pixel is outside it.
	bool cell(int &col, int row) const;
	void rebuildBackground();
	const std::vector<WaterRipple> *_ripples;
	uint32_t _rippleTime;
	std::vector<uint8_t> _water;        ///< _bg with the water moved
	bool _waterStale, _waterDirty;      ///< _bg changed; the water has to be redone
	int _near[256];                     ///< how much the water moves at each ZZZ depth, out of 256
	void drawRipples();
	/// Add `colour` * `weight` to a pixel that is nearer than what is there.
	void glow(int x, int y, float ow, const double colour[3], double weight);
	std::vector<float> _invDepth;   /* 1 / distance along the view axis; larger = nearer */
	int _pass = 0;                  ///< drawing a model that shows through: 1 its depth, 2 its colour
	float _opacity = 1;
};

#endif
