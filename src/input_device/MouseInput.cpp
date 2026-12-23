/*=============================================================================
Blobby Volley 2
Copyright (C) 2006 Jonathan Sieber (jonathan_sieber@yahoo.de)
Copyright (C) 2006 Daniel Knobe (daniel-knobe@web.de)

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
=============================================================================*/

/* header include */
#include "InputDevice.h"

/* includes */
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <SDL_keyboard.h>
#include <SDL_mouse.h>

#include "InputManager.h"

// ********************************************************************************************************
// 		Interface Definition
// ********************************************************************************************************

/*! \class MouseInputDevice
	\brief Ingame mouse control
*/
class MouseInputDevice : public InputDevice
{
	public:
		~MouseInputDevice() override;
		MouseInputDevice(InputManager* inputMgr, PlayerSide player, int jumpbutton, float sensitivity, bool relative);
		PlayerInputAbs transferInput() override;

	private:
		bool isTvJumpKeyPressed() const;
		PlayerSide mPlayer;
		int mJumpButton;
		float mMarkerX;
		bool mDelay; // The pressed button of the mainmenu must be ignored
		float mSensitivity;
		bool mRelative = false;   // Android: blobby runs while the air mouse moves (no absolute position)
		float mMotion = 0.f;      // low-pass filtered horizontal movement
		bool mKeyDelay;      // jump key held while the game started (e.g. OK used in the menu)
		int mLastPointerX;   // Android: absolute pointer position steers the blobby
};

// ********************************************************************************************************
// 		Class Implementation
// ********************************************************************************************************

// -------------------------------------------------------------------------------------------------
//		Creator Function
// -------------------------------------------------------------------------------------------------

std::unique_ptr<InputDevice> createMouseInput(InputManager* inputMgr, PlayerSide player, int jumpbutton, float s, bool relative)
{
	float maxFactor = 3;
	// mapping  [0:1]  -> [-1:1] 	: se = (s - 0.5) * 2
	// mapping  [-1:1] -> [1/m, m]
	//		exp(a) = m
	//		exp(-a) = 1/m
	//		exp(0) = 1
	//    => a =  ln(m)
	//	sensitivity = exp(ln(m) * se)
	float se = (s - 0.5) * 2;
	float sensitivity = std::exp(std::log(maxFactor) * se);

	return std::unique_ptr<InputDevice>{new MouseInputDevice(inputMgr, player, jumpbutton, sensitivity, relative)};
}

// -------------------------------------------------------------------------------------------------
// 		Keyboard Input Device
// -------------------------------------------------------------------------------------------------
MouseInputDevice::MouseInputDevice(InputManager* inputMgr, PlayerSide player, int jumpbutton, float sensitivity, bool relative)
	: InputDevice(inputMgr), mPlayer(player), mJumpButton(jumpbutton), mMarkerX(0), mSensitivity( sensitivity )
{
	if (SDL_GetMouseState(nullptr, nullptr))
		mDelay = true;
	else
		mDelay = false;

	mKeyDelay = isTvJumpKeyPressed();
	mRelative = relative;
#if defined(__ANDROID__)
	mInputManager->setWantRelativeMouse(mRelative);
#endif
	mLastPointerX = -1;
#if defined(__ANDROID__)
	SDL_GetMouseState(&mLastPointerX, nullptr);
#endif

	assert(mInputManager->isMouseCaptured() == false);
	mInputManager->captureMouse( true );
}

MouseInputDevice::~MouseInputDevice()
{
	assert(mInputManager->isMouseCaptured() == true);
	mInputManager->captureMouse( false );
#if defined(__ANDROID__)
	mInputManager->setWantRelativeMouse(false);
#endif
	mInputManager->setMouseMarker( -6 );
}

bool MouseInputDevice::isTvJumpKeyPressed() const
{
#if defined(__ANDROID__)
	// TV remote: OK button (D-pad center / Enter) and D-pad up make the blobby jump
	return mInputManager->isKeyPressed(SDLK_SELECT) || mInputManager->isKeyPressed(SDLK_RETURN) ||
	       mInputManager->isKeyPressed(SDLK_KP_ENTER) || mInputManager->isKeyPressed(SDLK_UP);
#else
	return false;
#endif
}

PlayerInputAbs MouseInputDevice::transferInput()
{
	PlayerInputAbs input = PlayerInputAbs();

	int deltaX;
	int mouseState = SDL_GetRelativeMouseState(&deltaX, nullptr);
	const bool keyJump = isTvJumpKeyPressed();

	// buttons of the mouse and the jump keys are tracked separately, so that a stuck mouse
	// button state can never block the OK key
	if (mouseState == 0)
		mDelay = false;
	if (!keyJump)
		mKeyDelay = false;

	if((((mouseState & SDL_BUTTON(mJumpButton)) != 0) && !mDelay) || (keyJump && !mKeyDelay))
		input.setJump( true );

	const int playerOffset = mPlayer == RIGHT_PLAYER ? 600 : 200;

#if defined(__ANDROID__)
	if (mRelative)
	{
		// Motion mode: the blobby runs in the direction the air mouse moves and stops when it stops.
		// Movement is low-pass filtered so that jitter is ignored but reversing is fast.
		mMotion = mMotion * 0.6f + static_cast<float>(deltaX);
		const float threshold = 6.f / mSensitivity;
		bool left = mMotion < -threshold;
		bool right = mMotion > threshold;
		left = left || mInputManager->isKeyPressed(SDLK_LEFT);
		right = right || mInputManager->isKeyPressed(SDLK_RIGHT);
		input.setLeft(left && !right);
		input.setRight(right && !left);
		mInputManager->setMouseMarker(-100.f);
		return input;
	}

	// Air mouse: the pointer position is mapped directly to the blobby position (no accumulated
	// movement = no inertia). Sensitivity decides how much of the screen width covers the court half.
	int px = 0;
	SDL_GetMouseState(&px, nullptr);
	bool pointerMoved = false;
	if (mLastPointerX < 0 || std::abs(px - mLastPointerX) > 4)  // small drift of the air mouse is ignored
	{
		pointerMoved = mLastPointerX >= 0;
		mLastPointerX = px;
	}

	if (pointerMoved)
	{
		int windowW = 800;
		if (SDL_Window* w = SDL_GetMouseFocus())
			SDL_GetWindowSize(w, &windowW, nullptr);
		if (windowW <= 0)
			windowW = 800;
		mMarkerX = (static_cast<float>(px) / windowW - 0.5f) * 400.f * mSensitivity;
	}
	else
	{
		// D-pad left/right move the target at blobby speed
		const float dpadSpeed = 4.5f;
		if (mInputManager->isKeyPressed(SDLK_LEFT))
			mMarkerX -= dpadSpeed;
		if (mInputManager->isKeyPressed(SDLK_RIGHT))
			mMarkerX += dpadSpeed;
	}
#else
	mMarkerX += deltaX * mSensitivity;
#endif

	mMarkerX = std::max(-200.f, std::min(200.f, mMarkerX));

	const int target = static_cast<int>(mMarkerX) + playerOffset;
	input.setTarget( target, mPlayer );

	mInputManager->setMouseMarker(target);

	return input;
}
