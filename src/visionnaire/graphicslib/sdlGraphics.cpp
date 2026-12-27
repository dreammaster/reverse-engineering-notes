#ifdef USE_REAL_SDL

#include "graphicslib/sdlGraphics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <list>

#include "vsplayer/main/AppGlobals.h"
#include "vsplayer/actions/TGAction.h"
#include "vsplayer/managed/TMSavegame.h"
#include "graphicslib/TSpriteHandle.h"
#include "datastruct/vlist.h"
#include "vsplayer/control/gameControl.h"
#include "vstables/visionaireGame.h"
#include "graphicslib/glBackend.h"
#include "vscommon/scripting/visLua.h"
#include "soundengine/audioMixer.h"

namespace Visionnaire {
namespace Shared {

TSdlGraphics::TSdlGraphics(const TGraphicsStartup &startup) : _startup(startup) {
	// DEPONIA_SHOTS=<directory>:<every>:<count>
	if (const char *shots = std::getenv("DEPONIA_SHOTS")) {
		std::string text(shots);
		size_t last = text.rfind(':');
		size_t middle = last == std::string::npos ? std::string::npos : text.rfind(':', last - 1);

		if (middle != std::string::npos) {
			_shotDirectory = text.substr(0, middle);
			_shotEvery = std::atoi(text.substr(middle + 1, last - middle - 1).c_str());
			_shotsLeft = std::atoi(text.substr(last + 1).c_str());
		}
	}

	// DEPONIA_CLICKS=<frame>:<x>:<y>[:<button>];... (the button 4 turns the wheel up, 5 down)
	if (const char *clicks = std::getenv("DEPONIA_CLICKS")) {
		std::string text(clicks);
		size_t at = 0;

		while (at < text.size()) {
			size_t end = text.find(';', at);
			std::string item = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
			Click click = {0, 0, 0, 1};

			if (std::sscanf(item.c_str(), "%d:%d:%d:%d", &click.frame, &click.x, &click.y, &click.button) >= 3)
				_clicks.push_back(click);

			if (end == std::string::npos)
				break;

			at = end + 1;
		}
	}

	// DEPONIA_ACTIONS=<frame>:<id of the action (table 7)>;... (an id below 0 loads the savegame of the slot -id - 1)
	if (const char *actions = std::getenv("DEPONIA_ACTIONS")) {
		std::string text(actions);
		size_t at = 0;

		while (at < text.size()) {
			size_t end = text.find(';', at);
			std::string item = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
			int frame = 0;
			int id = 0;

			if (std::sscanf(item.c_str(), "%d:%d", &frame, &id) == 2)
				_actions.push_back(std::make_pair(frame, id));

			if (end == std::string::npos)
				break;

			at = end + 1;
		}
	}
}

TSdlGraphics::~TSdlGraphics() {
	destroyReleased();

	for (auto &entry : _sprites) {
		if (entry.second.texture)
			SDL_DestroyTexture(entry.second.texture);
	}

	for (SDL_Texture *frame : _frames) {
		if (frame)
			SDL_DestroyTexture(frame);
	}

	if (_renderer)
		SDL_DestroyRenderer(_renderer);
}

// The part of the window that has the proportions of the game's picture, in the middle.
void TSdlGraphics::CalculateDisplayedArea(const wxSize &windowSize, const wxSize &renderSize, wxRect *displayedArea) {
	if (renderSize.width <= 0 || renderSize.height <= 0 || windowSize.width <= 0 || windowSize.height <= 0) {
		displayedArea->x = 0;
		displayedArea->y = 0;
		displayedArea->width = windowSize.width;
		displayedArea->height = windowSize.height;
		return;
	}

	double scale = std::min(static_cast<double>(windowSize.width) / renderSize.width, static_cast<double>(windowSize.height) / renderSize.height);

	displayedArea->width = static_cast<int>(renderSize.width * scale);
	displayedArea->height = static_cast<int>(renderSize.height * scale);
	displayedArea->x = (windowSize.width - displayedArea->width) / 2;
	displayedArea->y = (windowSize.height - displayedArea->height) / 2;
}

bool TSdlGraphics::InitGraphics(const wxSize &windowSize, wxSize &renderSize, wxRect *displayedArea) {
	if (!VSPlayerWindow)
		return false;

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, _startup.nearestNeighbor ? "0" : "1");

	// (the shaders of the scripts need OpenGL: SDL's OpenGL renderer is asked for first, unless DEPONIA_GL=0)
	const char *wantGl = std::getenv("DEPONIA_GL");

	if (!wantGl || std::strcmp(wantGl, "0") != 0)
		SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");

	_renderer = SDL_CreateRenderer(VSPlayerWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

	if (!_renderer)
		_renderer = SDL_CreateRenderer(VSPlayerWindow, -1, SDL_RENDERER_SOFTWARE);

	if (!_renderer)
		return false;

	// premultiplied alpha: the colour already has the alpha in it (dst = src + dst * (1 - src alpha)); the software renderer of SDL has no
	// custom blend modes (it would copy the pictures without their alpha): there the pixels are made straight again and SDL's own blend is used
	SDL_RendererInfo info;

	_premultiplied = !(SDL_GetRendererInfo(_renderer, &info) == 0 && info.name && std::strcmp(info.name, "software") == 0);
	_blend = _premultiplied ? SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
	                                                     SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD)
	                       : SDL_BLENDMODE_BLEND;
	_renderSize = renderSize;
	SetSize(renderSize.width, renderSize.height);
	SetSurfaceSize(windowSize.width, windowSize.height);

	// (a renderer that cannot draw into textures draws into the window as before, and has no last frame to read)
	if (SDL_RenderTargetSupported(_renderer)) {
		for (SDL_Texture *&frame : _frames)
			frame = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, renderSize.width, renderSize.height);

		_overlay = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, renderSize.width, renderSize.height);

		if (_overlay)
			SDL_SetTextureBlendMode(_overlay, _blend);

		if (!_frames[0] || !_frames[1]) {
			for (SDL_Texture *&frame : _frames) {
				if (frame)
					SDL_DestroyTexture(frame);

				frame = nullptr;
			}
		}
	}

	// the backend of the shaders, when the renderer is the OpenGL one (the context is SDL's)
	if (SDL_GetRendererInfo(_renderer, &info) == 0 && info.name && std::strcmp(info.name, "opengl") == 0) {
		TSubSysGL *subSys = new TSubSysGL(_renderer);

		if (subSys->IsReady()) {
			g_subSys = subSys;
			VSPlayerContext = SDL_GL_GetCurrentContext();
		} else {
			delete subSys;
		}
	}

	SDL_GetWindowSize(VSPlayerWindow, &_windowWidth, &_windowHeight);
	fitToWindow();
	*displayedArea = _area;

	SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
	SDL_RenderClear(_renderer);

	if (_frames[0]) {
		SDL_SetRenderTarget(_renderer, _frames[_current]);
		SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_NONE);
		SDL_RenderClear(_renderer);
	}

	return true;
}

// The picture of the game goes to the part of the window that keeps its proportions: the scale makes the game's coordinates the pixels there.
void TSdlGraphics::fitToWindow() {
	wxSize window;

	window.width = _windowWidth;
	window.height = _windowHeight;
	CalculateDisplayedArea(window, _renderSize, &_area);

	g_displayedArea = _area;
	SetSurfaceSize(_windowWidth, _windowHeight);

	// (the frame is a texture of the game's size: the game's coordinates are its pixels, and the window gets it scaled at Swap())
	if (_frames[0])
		return;

	SDL_Rect viewport;

	viewport.x = _area.x;
	viewport.y = _area.y;
	viewport.w = _area.width;
	viewport.h = _area.height;
	SDL_RenderSetViewport(_renderer, &viewport);
	SDL_RenderSetScale(_renderer, static_cast<float>(_area.width) / static_cast<float>(_renderSize.width),
	                   static_cast<float>(_area.height) / static_cast<float>(_renderSize.height));
}

void TSdlGraphics::ToggleWindowMode() {
	if (!VSPlayerWindow)
		return;

	Uint32 flags = SDL_GetWindowFlags(VSPlayerWindow);

	SDL_SetWindowFullscreen(VSPlayerWindow, (flags & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
}

bool TSdlGraphics::SetWindowSize(int width, int height) {
	if (!VSPlayerWindow)
		return false;

	SDL_SetWindowSize(VSPlayerWindow, width, height);
	return true;
}

bool TSdlGraphics::IsFullscreen() {
	return VSPlayerWindow && (SDL_GetWindowFlags(VSPlayerWindow) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0;
}

// Only the pixels are kept (the preloader's threads make sprites too: the renderer is for the thread of the game).
bool TSdlGraphics::CreateSprite(TSpriteHandle **sprite, const char *data, int width, int height, int bytesPerPixel, int pitch, bool flag) {
	if (!TGraphicsInterface::CreateSprite(sprite, data, width, height, bytesPerPixel, pitch, flag))
		return false;

	Sprite made;

	made.width = width;
	made.height = height;
	made.pixels.assign(static_cast<size_t>(width) * height * 4, 0);

	if (data) {
		for (int y = 0; y < height; y++) {
			const unsigned char *line = reinterpret_cast<const unsigned char *>(data) + static_cast<size_t>(y) * pitch;
			unsigned char *out = &made.pixels[static_cast<size_t>(y) * width * 4];

			for (int x = 0; x < width; x++) {
				if (bytesPerPixel >= 4) {
					std::memcpy(out + x * 4, line + x * bytesPerPixel, 4);
				} else if (bytesPerPixel == 3) {
					std::memcpy(out + x * 4, line + x * 3, 3);
					out[x * 4 + 3] = 255;
				}
			}
		}
	}

	std::lock_guard<std::mutex> lock(_spritesLock);

	_sprites[*sprite] = std::move(made);
	return true;
}

void TSdlGraphics::OnSpriteHandleReleased(TSpriteHandle *handle) {
	{
		std::lock_guard<std::mutex> lock(_spritesLock);
		auto found = _sprites.find(handle);

		if (found != _sprites.end()) {
			if (found->second.texture)
				_released.push_back(found->second.texture);

			_sprites.erase(found);
		}
	}

	TGraphicsInterface::OnSpriteHandleReleased(handle);
}

void TSdlGraphics::destroyReleased() {
	std::vector<SDL_Texture *> textures;

	{
		std::lock_guard<std::mutex> lock(_spritesLock);

		textures.swap(_released);
	}

	for (SDL_Texture *texture : textures)
		SDL_DestroyTexture(texture);
}

SDL_Texture *TSdlGraphics::textureOf(Sprite &sprite) {
	if (sprite.texture)
		return sprite.texture;

	if (sprite.width <= 0 || sprite.height <= 0)
		return nullptr;

	SDL_Texture *texture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, sprite.width, sprite.height);

	if (!texture) {
		static int reported = 0;

		if (reported++ < 5 && wxLog::loglevel >= 0)
			wxLog::logexpanded(L"SDL_CreateTexture %dx%d failed: %s", sprite.width, sprite.height, wxString(SDL_GetError()).wc_str());

		return nullptr;
	}

	if (!_premultiplied) {
		// (straight colours for SDL's own blend: the colour goes back up by the alpha)
		for (size_t i = 0; i + 3 < sprite.pixels.size(); i += 4) {
			unsigned alpha = sprite.pixels[i + 3];

			if (alpha != 0 && alpha != 255) {
				for (int channel = 0; channel < 3; channel++)
					sprite.pixels[i + channel] = static_cast<unsigned char>(std::min(255u, sprite.pixels[i + channel] * 255u / alpha));
			}
		}
	}

	SDL_UpdateTexture(texture, nullptr, sprite.pixels.data(), sprite.width * 4);
	SDL_SetTextureBlendMode(texture, _blend);
	sprite.texture = texture;
	sprite.pixels.clear();
	sprite.pixels.shrink_to_fit();
	return texture;
}

void TSdlGraphics::SetOffset(float x, float y) {
	_offsetX = x;
	_offsetY = y;
}

// A picture with its tint and alpha, turned and scaled about the centre as the other backends do (the scale first, then the turn).
void TSdlGraphics::Draw(TSpriteHandle *sprite, const wxRect &sourceRect, const FloatRect &destRect, float alpha, bool mirrored,
                        const unsigned int &color, int /*shader*/, float rotation, const wxPoint &rotationCenter, float scaleX, float scaleY,
                        int matrixId) {
	if (!_renderer || destRect.width <= 0.0f || destRect.height <= 0.0f)
		return;

	SDL_Texture *texture = nullptr;

	{
		std::lock_guard<std::mutex> lock(_spritesLock);
		auto found = _sprites.find(sprite);

		if (found == _sprites.end())
			return;

		texture = textureOf(found->second);
	}

	if (!texture)
		return;

	float dx = destRect.x + _offsetX;
	float dy = destRect.y + _offsetY;
	float centerX = rotationCenter.x < 0 ? dx + destRect.width / 2.0f : static_cast<float>(rotationCenter.x) + _offsetX;
	float centerY = rotationCenter.y < 0 ? dy + destRect.height / 2.0f : static_cast<float>(rotationCenter.y) + _offsetY;
	float scaleXs = scaleX == 0.0f ? 1.0f : scaleX;
	float scaleYs = scaleY == 0.0f ? 1.0f : scaleY;

	SDL_FRect destination;

	destination.x = centerX + (dx - centerX) * scaleXs;
	destination.y = centerY + (dy - centerY) * scaleYs;
	destination.w = destRect.width * scaleXs;
	destination.h = destRect.height * scaleYs;

	SDL_Rect source;

	source.x = sourceRect.x;
	source.y = sourceRect.y;
	source.w = sourceRect.width;
	source.h = sourceRect.height;

	// the tint and the alpha: the picture is premultiplied, so its colour goes down with the alpha too (the top byte of the colour
	// is not used, as in TGraphicsOGL::Draw: the data has colours like 00ABAFB1 for the text)
	float tintAlpha = alpha;

	tintAlpha = std::max(0.0f, std::min(1.0f, tintAlpha));
	float colorScale = _premultiplied ? tintAlpha : 1.0f;

	SDL_SetTextureColorMod(texture, static_cast<Uint8>((color & 0xFF) * colorScale), static_cast<Uint8>(((color >> 8) & 0xFF) * colorScale),
	                       static_cast<Uint8>(((color >> 16) & 0xFF) * colorScale));
	SDL_SetTextureAlphaMod(texture, static_cast<Uint8>(tintAlpha * 255.0f));

	_dirty = true;

	// Confirmed (TGraphicsOGL::Draw, asm 1214131): with the matrices on, `matrix1` set (9 numbers) and a matrix id other than 0, the drawing's
	// matrix is multiplied by matrix1, a 3 x 3 on the pixels of the picture (the camera of the Shader Toolkit: zoom, turn and pan of the
	// scene). Here the four corners are moved through it and the picture is drawn as two triangles.
	if (matricesActive && matrixId != 0 && matrix1.size() == 9) {
		int textureWidth = 0;
		int textureHeight = 0;

		SDL_QueryTexture(texture, nullptr, nullptr, &textureWidth, &textureHeight);

		if (textureWidth > 0 && textureHeight > 0) {
			const std::vector<float> &m = matrix1;
			float angle = rotation;
			float cosine = std::cos(angle);
			float sine = std::sin(angle);

			float corners[4][2] = {{destination.x, destination.y},
			                       {destination.x + destination.w, destination.y},
			                       {destination.x + destination.w, destination.y + destination.h},
			                       {destination.x, destination.y + destination.h}};
			float u0 = static_cast<float>(source.x) / textureWidth;
			float u1 = static_cast<float>(source.x + source.w) / textureWidth;
			float v0 = static_cast<float>(source.y) / textureHeight;
			float v1 = static_cast<float>(source.y + source.h) / textureHeight;

			if (mirrored)
				std::swap(u0, u1);

			float uvs[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
			SDL_Vertex vertices[4];

			for (int i = 0; i < 4; i++) {
				float x = corners[i][0];
				float y = corners[i][1];

				if (angle != 0.0f) {
					float relativeX = x - centerX;
					float relativeY = y - centerY;

					x = centerX + relativeX * cosine - relativeY * sine;
					y = centerY + relativeX * sine + relativeY * cosine;
				}

				float w = m[2] * x + m[5] * y + m[8];

				if (w == 0.0f)
					w = 1.0f;

				vertices[i].position.x = (m[0] * x + m[3] * y + m[6]) / w;
				vertices[i].position.y = (m[1] * x + m[4] * y + m[7]) / w;
				vertices[i].color.r = vertices[i].color.g = vertices[i].color.b = vertices[i].color.a = 255;
				vertices[i].tex_coord.x = uvs[i][0];
				vertices[i].tex_coord.y = uvs[i][1];
			}

			static const int indices[6] = {0, 1, 2, 0, 2, 3};

			if (SDL_RenderGeometry(_renderer, texture, vertices, 4, indices, 6) != 0) {
				static int reported = 0;

				if (reported++ < 5 && wxLog::loglevel >= 0)
					wxLog::logexpanded(L"SDL_RenderGeometry failed: %s", wxString(SDL_GetError()).wc_str());
			}
			return;
		}
	}

	SDL_FPoint center;

	center.x = centerX - destination.x;
	center.y = centerY - destination.y;
	if (SDL_RenderCopyExF(_renderer, texture, &source, &destination, static_cast<double>(rotation) * 180.0 / 3.14159265358979323846, &center,
	                      mirrored ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE) != 0) {
		static int reported = 0;

		if (reported++ < 5 && wxLog::loglevel >= 0)
			wxLog::logexpanded(L"SDL_RenderCopy failed: %s", wxString(SDL_GetError()).wc_str());
	}
}

// The opacity of a box or a line is the argument `alpha` alone, the colour gives only red, green and blue (TGraphicsOGL::DrawBox
// and DrawLine in both Deponia executables do the same): the fades of the scene changes draw their black boxes with the
// colour 0.
void TSdlGraphics::DrawBox(const wxRect &rect, unsigned int color, float alpha) {
	if (!_renderer)
		return;

	float a = alpha; // (the top byte of the colour is not read: see the comment above DrawBox())

	a = std::max(0.0f, std::min(1.0f, a));
	float scale = _premultiplied ? a : 1.0f;

	SDL_SetRenderDrawBlendMode(_renderer, _blend);
	SDL_SetRenderDrawColor(_renderer, static_cast<Uint8>((color & 0xFF) * scale), static_cast<Uint8>(((color >> 8) & 0xFF) * scale),
	                       static_cast<Uint8>(((color >> 16) & 0xFF) * scale), static_cast<Uint8>(a * 255.0f));

	SDL_FRect box;

	box.x = static_cast<float>(rect.x) + _offsetX;
	box.y = static_cast<float>(rect.y) + _offsetY;
	box.w = static_cast<float>(rect.width);
	box.h = static_cast<float>(rect.height);
	_dirty = true;
	SDL_RenderFillRectF(_renderer, &box);
}

void TSdlGraphics::DrawLine(const wxPoint &from, const wxPoint &to, unsigned int color, float alpha) {
	if (!_renderer)
		return;

	float a = alpha; // (the top byte of the colour is not read: see the comment above DrawBox())

	a = std::max(0.0f, std::min(1.0f, a));
	float scale = _premultiplied ? a : 1.0f;

	SDL_SetRenderDrawBlendMode(_renderer, _blend);
	SDL_SetRenderDrawColor(_renderer, static_cast<Uint8>((color & 0xFF) * scale), static_cast<Uint8>(((color >> 8) & 0xFF) * scale),
	                       static_cast<Uint8>(((color >> 16) & 0xFF) * scale), static_cast<Uint8>(a * 255.0f));
	_dirty = true;
	SDL_RenderDrawLineF(_renderer, static_cast<float>(from.x) + _offsetX, static_cast<float>(from.y) + _offsetY, static_cast<float>(to.x) + _offsetX,
	                    static_cast<float>(to.y) + _offsetY);
}

// The frame is shown (once: a transition shows its frames with AfterDrawScene(true, true), the master control's frame calls Swap() after it).
// Confirmed in shape (TGraphicsOGL::AfterDrawScene(bool, bool), asm 1222775 on): the engine calls it with `runPasses` where the scene, the
// interfaces or the texts are done (kGameShaderExclude) and at the end of the frame, and the passes of the render configuration are run over
// what was drawn so far. Here they make their picture (in OpenGL) from the frame, and the rest of the frame goes into a transparent
// texture that is put over it at Swap().
void TSdlGraphics::AfterDrawScene(bool a, bool runPasses) {
	if (a && runPasses) {
		Swap();
		return;
	}

	TSubSysGL *glSubSys = dynamic_cast<TSubSysGL *>(g_subSys);

	if (!runPasses || !glSubSys || !_frames[0] || !_overlay || _passesDone)
		return;

	if (!glSubSys->RunPasses(_frames[_current], _renderSize.width, _renderSize.height))
		return;

	_passesDone = true;
	SDL_SetRenderTarget(_renderer, _overlay);
	SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_NONE);
	SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 0);
	SDL_RenderClear(_renderer);
}

void TSdlGraphics::Swap() {
	if (!_renderer)
		return;

	if (!_dirty)
		PushClicks();

	if (_dirty) {
		std::string windowShot;   // (the window as the passes of the shaders drew it: a shot beside the one of the game's picture)

		if (_shotsLeft > 0 && _shotEvery > 0 && _shown % _shotEvery == 0) {
			SaveShot(_shotDirectory + "/shot_" + std::to_string(_shown) + ".bmp");
			_shotsLeft--;
			windowShot = _shotDirectory + "/window_" + std::to_string(_shown) + ".bmp";
		}

		// (not in the original: DEPONIA_LUA=<frame>:<file> runs the Lua file in the game once, at that frame, for looking at the state of a game)
		static const char *luaSetting = std::getenv("DEPONIA_LUA");
		static bool luaDone = false;

		static const bool luaRepeat = std::getenv("DEPONIA_LUA_EVERY") != nullptr;

		if (luaSetting && (!luaDone || luaRepeat) &&
		    (luaRepeat ? (_shown >= std::atoi(luaSetting) && _shown % std::atoi(std::getenv("DEPONIA_LUA_EVERY")) == 0) : _shown == std::atoi(luaSetting))) {
			const char *colon = std::strchr(luaSetting, ':');
			std::FILE *file = colon ? std::fopen(colon + 1, "rb") : nullptr;

			luaDone = true;

			if (file) {
				std::string code;
				char buffer[4096];
				size_t count;

				while ((count = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
					code.append(buffer, count);

				std::fclose(file);
				LuaDoString(code);
			}
		}

		// (not in the original: DEPONIA_ACTIONS=<every> prints the actions that run, with the part each is at, every that many frames)
		static const int actionsEvery = std::getenv("DEPONIA_ACTIONS") ? std::atoi(std::getenv("DEPONIA_ACTIONS")) : 0;

		if (actionsEvery > 0 && _shown % actionsEvery == 0) {
			std::list<wxString> lines;

			TGAction::PrintRunningActions(lines);

			for (const wxString &line : lines)
				std::fprintf(stderr, "ACTIONS@%d: %ls\n", _shown, line.c_str());
		}

		_shown++;

		if (_frames[0]) {
			// the frame goes to the part of the window that keeps its proportions (the rest of the window is black)
			SDL_SetRenderTarget(_renderer, nullptr);
			SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_NONE);
			SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
			SDL_RenderClear(_renderer);

			SDL_Rect where;

			where.x = _area.x;
			where.y = _area.y;
			where.w = _area.width;
			where.h = _area.height;

			// the passes of the shaders (the Shader Toolkit of the scripts) made their picture from the game's in AfterDrawScene(); what was
			// drawn after them goes over it. Without passes the picture is copied.
			TSubSysGL *glSubSys = dynamic_cast<TSubSysGL *>(g_subSys);

			if (_passesDone && glSubSys) {
				glSubSys->DrawOutput(_area, _windowHeight);

				if (!std::getenv("DEPONIA_NOOVERLAY"))
					SDL_RenderCopy(_renderer, _overlay, nullptr, &where);
			} else if (glSubSys && glSubSys->RunPasses(_frames[_current], _renderSize.width, _renderSize.height)) {
				glSubSys->DrawOutput(_area, _windowHeight);
			} else {
				SDL_RenderCopy(_renderer, _frames[_current], nullptr, &where);
			}

			_passesDone = false;
		}

		if (!windowShot.empty()) {
			int width = 0;
			int height = 0;

			SDL_GetWindowSize(VSPlayerWindow, &width, &height);

			std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

			if (SDL_RenderReadPixels(_renderer, nullptr, SDL_PIXELFORMAT_ABGR8888, pixels.data(), width * 4) == 0) {
				SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(), width, height, 32, width * 4, SDL_PIXELFORMAT_ABGR8888);

				if (surface) {
					SDL_SaveBMP(surface, windowShot.c_str());
					SDL_FreeSurface(surface);
				}
			}
		}

		SDL_RenderPresent(_renderer);

		if (std::getenv("DEPONIA_FPS")) {
			unsigned now = SDL_GetTicks();

			if (_fpsStart == 0)
				_fpsStart = now;

			_fpsFrames++;

			if (now - _fpsStart >= 5000) {
				std::fprintf(stderr, "fps: %.1f (%s renderer), audio frames rendered %lld\n", _fpsFrames * 1000.0 / (now - _fpsStart), _premultiplied ? "hardware" : "software", soundengine::AudioMixer::Get().GetRenderedFrames());
				_fpsStart = now;
				_fpsFrames = 0;
			}
		}

		PushClicks();
		_dirty = false;

		// the next frame starts black (the bars round the game's picture too), in the other texture: this one is the last frame
		if (_frames[0]) {
			_hasLast = true;
			_current ^= 1;
			SDL_SetRenderTarget(_renderer, _frames[_current]);
		} else {
			SDL_RenderSetViewport(_renderer, nullptr);
			SDL_RenderSetScale(_renderer, 1.0f, 1.0f);
		}

		SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_NONE);
		SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
		SDL_RenderClear(_renderer);
		destroyReleased();

		// a window that was resized: the picture is put in the new one
		int width = 0, height = 0;

		SDL_GetWindowSize(VSPlayerWindow, &width, &height);

		if (width != _windowWidth || height != _windowHeight) {
			_windowWidth = width;
			_windowHeight = height;
		}

		fitToWindow();
	}

	_offsetX = 0.0f;
	_offsetY = 0.0f;
	SetFadeDrawn(false);
}

// The mouse of a test: a move, the button down and the button up, at the place of the window that the game's place has.
void TSdlGraphics::PushClicks() {
	for (const std::pair<int, int> &action : _actions) {
		if (action.first != _shown)
			continue;

		// a negative id is the savegame of the slot -id - 1, loaded as the menu does in a running game
		if (action.second < 0) {
			TMSavegame save(false, -action.second - 1, 0, 0, static_cast<TGameControl *>(g_pGameControl)->GetVisionaire());

			save.CheckVisPaths();
			static_cast<TGameControl *>(g_pGameControl)->LoadGame(&save);
			continue;
		}

		TVList actions;

		g_traceFlags |= 0xFF;
		static_cast<TGameControl *>(g_pGameControl)->GetVisionaire()->GetList(7, actions, false);

		for (TVisionaireObject *object : actions) {
			if (object->GetId24() == action.second) {
				TVisObjRef ref(object);

				TGAction::AddRunningAction(ref);
			}
		}
	}

	// (the newer engines' tests count the frames that were swapped, drawn again or not)
	_swaps++;

	for (Click &click : _clicks) {
		if (click.done || (g_engineVersion >= EngineVersion::k503 ? _swaps < click.frame : click.frame != _shown))
			continue;

		click.done = true;

		int x = _area.x + click.x * _area.width / std::max(1, _renderSize.width);
		int y = _area.y + click.y * _area.height / std::max(1, _renderSize.height);
		SDL_Event event;

		SDL_zero(event);
		event.type = SDL_MOUSEMOTION;
		event.motion.x = x;
		event.motion.y = y;
		SDL_PushEvent(&event);

		// the buttons 4 and 5 are the wheel turned up and down
		if (click.button == 4 || click.button == 5) {
			SDL_zero(event);
			event.type = SDL_MOUSEWHEEL;
			event.wheel.y = click.button == 4 ? 1 : -1;
			SDL_PushEvent(&event);
			continue;
		}

		for (int down = 1; down >= 0; down--) {
			SDL_zero(event);
			event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
			event.button.button = static_cast<Uint8>(click.button);
			event.button.state = down ? SDL_PRESSED : SDL_RELEASED;
			event.button.clicks = 1;
			event.button.x = x;
			event.button.y = y;
			SDL_PushEvent(&event);
		}
	}
}

void TSdlGraphics::SaveShot(const std::string &path) {
	std::vector<unsigned char> pixels;
	int width = 0, height = 0;

	if (!ReadFrame(pixels, width, height))
		return;

	SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(), width, height, 32, width * 4, SDL_PIXELFORMAT_ABGR8888);

	if (surface) {
		SDL_SaveBMP(surface, path.c_str());
		SDL_FreeSurface(surface);
	}
}

// What is drawn so far (the game's picture: the whole frame when it is drawn into a texture, else the window).
bool TSdlGraphics::ReadFrame(std::vector<unsigned char> &rgba, int &width, int &height) {
	if (!_renderer)
		return false;

	if (_frames[0]) {
		width = _renderSize.width;
		height = _renderSize.height;
	} else {
		SDL_GetWindowSize(VSPlayerWindow, &width, &height);
	}

	rgba.resize(static_cast<size_t>(width) * height * 4);
	return SDL_RenderReadPixels(_renderer, nullptr, SDL_PIXELFORMAT_ABGR8888, rgba.data(), width * 4) == 0;
}

// The frame that was shown last (the texture that was drawn into before this one; the first frame has none: what is drawn so far).
bool TSdlGraphics::ReadScreen(std::vector<unsigned char> &rgb, int &width, int &height) {
	if (!_renderer || !_frames[0])
		return false;

	std::vector<unsigned char> rgba;

	if (_hasLast)
		SDL_SetRenderTarget(_renderer, _frames[_current ^ 1]);

	bool read = ReadFrame(rgba, width, height);

	if (_hasLast)
		SDL_SetRenderTarget(_renderer, _frames[_current]);

	if (!read)
		return false;

	rgb.resize(static_cast<size_t>(width) * height * 3);

	for (size_t i = 0; i < static_cast<size_t>(width) * height; i++) {
		rgb[i * 3] = rgba[i * 4];
		rgb[i * 3 + 1] = rgba[i * 4 + 1];
		rgb[i * 3 + 2] = rgba[i * 4 + 2];
	}

	return true;
}

} // End of namespace Shared
} // End of namespace Visionnaire
#endif // USE_REAL_SDL
