#include "vsplayer/TGObject.h"

#include "vsplayer/handlers/ConditionListener.h"

#include "vsplayer/main/AppGlobals.h"
#include "vsplayer/TGDetectInfo.h"
#include "vsplayer/TGScene.h"
#include "vscommon/scripting/lua.h"
#include "vscommon/scripting/particles.h"
#include "vstables/records.h"
#include "graphicslib/graphics.h"
#include "vsplayer/animationGame.h"
#include "vsplayer/control/gameControl.h"
#include "vstables/fieldIds.h"

namespace Visionnaire {
namespace Shared {

// TGameControl implements everything used from it here, but g_pGameControl is only
// declared as TMasterControl* (AppGlobals.h) - the same cast the other classes use.
static TGameControl *gameControl() {
	return static_cast<TGameControl *>(g_pGameControl);
}

// Confirmed (asm lines 259457-259625). The object starts inactive (TMObject), and is set
// active when the data says it is shown at the start (kObjectConditionNegate) and its
// condition is not met, or the other way round.
TGObject::TGObject(const TVisObjRef &ref) : TMObject(ref, true) {
	std::vector<wxPoint> polygon;

	_objRef.GetPoints(kObjectPolygon, polygon);
	SetPolygon(polygon);

	_bypassReachCheck = false;
	_skipFinalPostExecution = false;

	_position = *_objRef.GetPoint(kObjectPosition);
	_center = _objRef.GetInt(kObjectCenter);

	// the scroll factors are in percent; the object only scrolls on its own when one is not 100
	_scrollX = _objRef.GetInt(kObjectScrollFactorX);
	_scrollY = _objRef.GetInt(kObjectScrollFactorY);
	_scrolls = (_scrollX != 100 || _scrollY != 100);
	_scrollX -= 100;
	_scrollY -= 100;
	_sprite.SetParallax(_scrollX, _scrollY);

	_sprite.SetRotation(_objRef.GetFloat(kObjectRotation));
	_sprite.SetRotationCenter(*_objRef.GetPoint(kObjectRotationCenter));
	_sprite.SetScale(_objRef.GetFloat(kObjectScaleX), _objRef.GetFloat(kObjectScaleY));
	_sprite.SetMatrixId(_objRef.GetInt(kObjectMatrixId));
	_sprite.SetShader(_objRef.GetInt(kObjectShaderSet));

	_particleContainer = nullptr;
	_particlesFromScript = false;
	// (5.3: the field `ObjectParticleSystem` ends in project version 198, only TVisionaireGame::UpdateVersion looks at it; the particles of an object
	// are a component of it now, which is not reconstructed yet)
	if (g_engineVersion < EngineVersion::k53)
		_hasParticles = !_objRef.GetLink(kObjectParticleSystem).IsEmpty();
	else
		_hasParticles = false;
	_snoopAnimation = nullptr;

	SetActive(IsActiveWithValue(_objRef, kObjectCondition, kObjectConditionNegate, kObjectValue, kObjectValueInt, kObjectValueOperator));
}

// Confirmed (asm lines 258656-258702)
TGObject::~TGObject() {
	if (_snoopAnimation) {
		TGAnimation::HideAnimation(_snoopAnimation, this);
		_snoopAnimation = nullptr;
	}

	delete _particleContainer;
}

// Confirmed (asm lines 258158-258216)
void TGObject::ShowSnoopAnimation(bool show) {
	TVisObjRef animation = _objRef.GetLink(kObjectSnoopAnimation);

	if (!show) {
		if (_snoopAnimation) {
			TGAnimation::HideAnimation(_snoopAnimation, this);
			_snoopAnimation = nullptr;
		}
		return;
	}

	if (!animation.IsEmpty() && !_snoopAnimation)
		_snoopAnimation = TGAnimation::StartAnimation(animation, this, false, 100.0f, -1);
}

// Confirmed (asm lines 258229-258241)
int TGObject::GetCenter() const {
	return _center + _objRef.GetPoint(kObjectOffset)->y;
}

// Confirmed (asm lines 258252-258535). The particle effect is drawn through the backend's SetOffset() and
// Draw(TParticleSystem &) and the container's Draw(), which draw nothing here (the GL backend's). TODO (low priority,
// see /TODO.md): the particle drawing of the backend.
void TGObject::Draw() {
	// the colour is the scene's brightness
	float brightness = gameControl()->GetScene()->GetBrightness();

	_color = 0xFFFFFFFF;

	if (brightness != 1.0f) {
		unsigned int level = (unsigned char)(int)(brightness * 255.0f);

		_color = 0xFF000000 | level | (level << 8) | (level << 16);
	}

	// an object that is not shown through a matrix is drawn without them
	bool savedMatrices = false;

	if (_sprite.GetMatrixId() == 0) {
		savedMatrices = matricesActive;
		matricesActive = false;
	}

	// the shader of the object, or the default one when it has none (-1)
	int shader = _objRef.GetInt(kObjectShaderSet);

	if (defaultShader != 0 && shader == -1)
		shader = defaultShader;

	_sprite.SetShader(shader);
	ShaderCallback(shader, &_objRef);

	TManagedObject::Draw();

	if (_active && _hasParticles) {
		if (_particlesFromScript && _particleContainer) {
			_particleContainer->Update(false, vec2(), 0.016666668f, true);

			// moved by the scroll position of the scene, faster than it by the object's own percent
			const FloatPoint &scroll = gameControl()->GetScene()->GetFloatScrollPos();

			graphics->SetOffset(-((float)(_scrollX + 100) * scroll.x) / 100.0f, -((float)(_scrollY + 100) * scroll.y) / 100.0f);
			graphics->MultiplyByMatrix1();
			_particleContainer->Draw();
			graphics->SetOffset(0.0f, 0.0f);
		} else {
			long elapsed = _particleTimer.GetTime();

			if (elapsed > 24) {
				do {
					elapsed -= 25;
					_particleSystem.IncTime();
				} while (elapsed > 25);

				_particleTimer.SetTime();
				_particleTimer.AdjustTimer(-elapsed);
			}

			const wxPoint &scroll = gameControl()->GetScene()->GetScrollPos();

			_particleSystem._scrollX = (float)scroll.x;
			_particleSystem._scrollY = (float)-scroll.y;
			graphics->Draw(_particleSystem, false, true);
		}
	}

	if (_sprite.GetMatrixId() == 0)
		matricesActive = savedMatrices;
}

// Confirmed (asm lines 258546-258552)
bool TGObject::IsWalkable() const {
	return _objRef.GetBool(kObjectIsWalkable);
}

// Confirmed (asm lines 258563-258587)
wxPoint TGObject::GetPosition() const {
	return *_objRef.GetPoint(kObjectOffset) + _position;
}

// Confirmed (asm lines 258598-258621)
void TGObject::AlignCharacter(TVisObjRef &character) const {
	int direction = _objRef.GetInt(kObjectDirection);

	if (direction != -1)
		character.SetValue(kCharacterDirection, direction, TSendEventEnum::kSendEvent);
}

// Confirmed (asm lines 258632-258645)
void TGObject::AnimationStopped(TGAnimation *animation) {
	if (_snoopAnimation == animation)
		_snoopAnimation = nullptr;
	else
		TManagedObject::AnimationStopped(animation);
}

// Confirmed (asm lines 258763-258921). An object that is drawn through a matrix (kObjectMatrixId,
// while invMatrix1 is set) has the point moved back through it first - round the scroll position
// of the scene, so that the matrix works on the point as it is on the screen.
bool TGObject::IsInside(const wxPoint &position, const TGDetectInfo &info) const {
	if (!info.flagA)
		return false;

	wxPoint local = position - *_objRef.GetPoint(kObjectOffset);

	if (_sprite.GetMatrixId() != 0 && hasInverseMatrix()) {
		const wxPoint &scroll = gameControl()->GetScene()->GetScrollPos();

		local -= scroll;
		local = transformByInverseMatrix(local);
		local += gameControl()->GetScene()->GetScrollPos();
	}

	// an object that scrolls on its own is further along by that part of the scroll position
	if (_scrolls) {
		const wxPoint &scroll = gameControl()->GetScene()->GetScrollPos();

		local.x += scroll.x * _scrollX / 100;
		local.y += scroll.y * _scrollY / 100;
	}

	return TManagedObject::IsInside(local);
}

// Confirmed (asm lines 258931-259137). The animation of an object that is drawn through a matrix
// (kObjectMatrixId, while matrix1 is set) has its position moved through the matrix: the centre of
// the picture, less the scroll position, goes through it, and the position is got back from that.
void TGObject::DrawSnoopAnimation() {
	if (!_active || !_snoopAnimation || !_snoopAnimation->IsSpriteIndexValid())
		return;

	TGScene *scene = gameControl()->GetScene();
	wxPoint position = *_objRef.GetPoint(kObjectSnoopAnimationPos);

	if (_sprite.GetMatrixId() != 0 && hasMatrix()) {
		const wxPoint scroll = scene->GetScrollPos();
		TPictureIO *picture = _snoopAnimation->GetCurrentSprite();

		picture->RefreshSprite(false);

		int halfHeight = picture->GetHeight() / 2;
		int halfWidth = picture->GetWidth() / 2;
		wxPoint centre;

		centre.x = halfWidth - scroll.x + position.x;
		centre.y = halfHeight - scroll.y + position.y;

		idVec3 moved = transformByMatrix(centre);

		position.x = (int)((float)scroll.x + moved.x - (float)halfWidth);
		position.y = (int)((float)scroll.y + moved.y - (float)halfHeight);
	}

	if (_scrolls) {
		const wxPoint &scroll = scene->GetScrollPos();

		position.x -= scroll.x * _scrollX / 100;
		position.y -= scroll.y * _scrollY / 100;
	}

	// (drawn without the matrices)
	bool savedMatrices = matricesActive;

	matricesActive = false;
	_snoopAnimation->SetPosition(position, -1.0f);
	_snoopAnimation->Draw(scene->GetSnoopAnimAlpha(), 0xFFFFFFFF, -1);
	matricesActive = savedMatrices;
}

// Confirmed (asm lines 259145-259300). Switching on an object with particles: a script (field
// 0x326) builds the container ("return particleSystem:new(<script>)" through LuaDoString(),
// the container of the userdata it returns taken over), else a plain TGParticleSystem is
// initialised from the particle system the object links to.
void TGObject::SetActive(bool active) {
	if (_active == active)
		return;

	if (_hasParticles && active) {
		TVisObjRef particleSystem = _objRef.GetLink(kObjectParticleSystem);

		if (particleSystem.GetStrHolder(kParticleContainerSettings).size() != 0) {
			// the container from the script
			delete _particleContainer;
			_particleContainer = nullptr;

			std::string code = "return particleSystem:new(";

			code += particleSystem.GetStrHolder(kParticleContainerSettings).mb_str();
			code += ")";
			LuaDoString(code);
			_particleContainer = takeParticleContainer();
			_particlesFromScript = true;
		} else {
			_particleSystem.Init(particleSystem, wxString());

			int width = 0, height = 0;

			gameControl()->GetWindowSize(&width, &height);
			_particleSystem.SetWindowSize(width, height);
		}
	}

	TMObject::SetActive(active);

	if (_currentAnimation && _scrolls)
		_currentAnimation->SetParallax(_scrollX, _scrollY);
}

} // End of namespace Shared
} // End of namespace Visionnaire
