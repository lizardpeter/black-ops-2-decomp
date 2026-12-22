// Weapon delays that take exactly as long as they should, whatever the length of the movement steps (P0096, B0189,
// B0198).
//
// The host and the player's own prediction run the weapon's timer separately, so both have to count the same way or
// shots are predicted that the host doesn't fire. Two bits the original leaves unused say so:
// - the host sets POF_EXACT_WEAPON_TIME in every player's state: it can count exactly;
// - a client that sees it marks its commands with BUTTON_EXACT_WEAPON_TIME.
// Both sides run the same command, and count exactly if it is marked. A host or a client without this build leaves its
// bit clear, and both count as the original does.
#pragma once

#include "bgame/bg_public.h"

enum
{
	// playerState_s.otherFlags: no code of either Store exe or of the server tests or sets it, and it is one of the 15
	// bits sent
	POF_EXACT_WEAPON_TIME = 0x200,
	// usercmd_s.button_bits (sent whole): no code of the server tests or sets it
	BUTTON_EXACT_WEAPON_TIME = 61,
};
