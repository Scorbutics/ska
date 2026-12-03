#include <SDL3/SDL.h>
#include "KeyboardInputMapContext.h"

//TODO move to an SDL specific module
ska::KeyboardInputMapContext::KeyboardInputMapContext(ska::RawInputListener& ril) : KeyboardInputContext(ril) {
}

void ska::KeyboardInputMapContext::buildCodeMap(std::unordered_map<int, InputAction>& codeMap, std::unordered_map<int, InputToggle>& toggles) {
	
	codeMap[SDL_SCANCODE_ESCAPE] = Cancel;
	codeMap[SDL_SCANCODE_TAB] = Menu;
	codeMap[SDL_SCANCODE_M] = Menu;
	codeMap[SDL_SCANCODE_F3] = Debug;
	toggles[SDL_SCANCODE_LSHIFT] = Run;
	codeMap[SDL_SCANCODE_RETURN] = DoAction;
	codeMap[SDL_SCANCODE_SPACE] = Jump;

	toggles[SDL_SCANCODE_A] = MoveLeft;
	toggles[SDL_SCANCODE_W] = MoveUp;
	toggles[SDL_SCANCODE_S] = MoveDown;
	toggles[SDL_SCANCODE_D] = MoveRight;
	
	codeMap[SDL_SCANCODE_Z] = UseObject1;
	codeMap[SDL_SCANCODE_X] = UseObject2;
	codeMap[SDL_SCANCODE_C] = UseObject3;
	codeMap[SDL_SCANCODE_V] = UseObject4;
	codeMap[SDL_SCANCODE_B] = UseObject5;
	codeMap[SDL_SCANCODE_N] = UseObject6;
	// The same keys on the QWERTY and AZERTY keyboards
	codeMap[SDL_SCANCODE_E] = UseItem;
	codeMap[SDL_SCANCODE_R] = NextItem;
	codeMap[SDL_SCANCODE_F] = Special;
	codeMap[SDL_SCANCODE_T] = SwitchMember;

	codeMap[SDL_SCANCODE_1] = ShotSkill1;
	codeMap[SDL_SCANCODE_2] = ShotSkill2;
	codeMap[SDL_SCANCODE_3] = ShotSkill3;
	codeMap[SDL_SCANCODE_4] = ShotSkill4;


	/* Mouse click */
	/* Left */
	toggles[SDL_SCANCODE_COUNT + 0] = MoveTo;

	/* Right */
	codeMap[SDL_SCANCODE_COUNT + 1] = PathfindTo;
}

ska::KeyboardInputMapContext::~KeyboardInputMapContext() {
}
