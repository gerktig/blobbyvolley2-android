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
		MouseInputDevice(InputManager* inputMgr, PlayerSide player, int jumpbutton, float sensitivity);
		PlayerInputAbs transferInput() override;

	private:
		bool isTvJumpKeyPressed() const;
		PlayerSide mPlayer;
		int mJumpButton;
		float mMarkerX;
		bool mDelay; // The pressed button of the mainmenu must be ignored
		float mSensitivity;
};

// ********************************************************************************************************
// 		Class Implementation
// ********************************************************************************************************

// -------------------------------------------------------------------------------------------------
//		Creator Function
// -------------------------------------------------------------------------------------------------

std::unique_ptr<InputDevice> createMouseInput(InputManager* inputMgr, PlayerSide player, int jumpbutton, float s)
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

	return std::unique_ptr<InputDevice>{new MouseInputDevice(inputMgr, player, jumpbutton, sensitivity)};
}

// -------------------------------------------------------------------------------------------------
// 		Keyboard Input Device
// -------------------------------------------------------------------------------------------------
MouseInputDevice::MouseInputDevice(InputManager* inputMgr, PlayerSide player, int jumpbutton, float sensitivity)
	: InputDevice(inputMgr), mPlayer(player), mJumpButton(jumpbutton), mMarkerX(0), mSensitivity( sensitivity )
{
	if (SDL_GetMouseState(nullptr, nullptr) || isTvJumpKeyPressed())
		mDelay = true;
	else
		mDelay = false;

	assert(mInputManager->isMouseCaptured() == false);
	mInputManager->captureMouse( true );
}

MouseInputDevice::~MouseInputDevice()
{
	assert(mInputManager->isMouseCaptured() == true);
	mInputManager->captureMouse( false );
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

	if (mouseState == 0 && !keyJump)
		mDelay = false;

	if((((mouseState & SDL_BUTTON(mJumpButton)) != 0) || keyJump) && !mDelay)
		input.setJump( true );

	const int playerOffset = mPlayer == RIGHT_PLAYER ? 600 : 200;
	mMarkerX += deltaX * mSensitivity;

#if defined(__ANDROID__)
	// D-pad left/right act like a virtual mouse: they move the target at blobby speed
	const float dpadSpeed = 4.5f;
	if (mInputManager->isKeyPressed(SDLK_LEFT))
		mMarkerX -= dpadSpeed;
	if (mInputManager->isKeyPressed(SDLK_RIGHT))
		mMarkerX += dpadSpeed;
#endif

	mMarkerX = std::max(-200.f, std::min(200.f, mMarkerX));

	const int target = static_cast<int>(mMarkerX) + playerOffset;
	input.setTarget( target, mPlayer );

	mInputManager->setMouseMarker(target);

	return input;
}
