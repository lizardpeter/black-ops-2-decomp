// universal/com_expressions_eval.cpp, enhanced: the player card's name for the offline player (P0033; B0135; Store MP).
//
// The menus' player card (ui/t6/playercard.lua, top right of the main menu) shows UIExpression.GetSelfGamertag. The
// Store's (140451730, src/universal/com_expressions_eval.cpp) gives the controller's name only while its live user
// record's state is above 0 (connected to Xbox Live), and the empty string otherwise. The enhanced build's player has
// no Xbox user, so the record's state stays 0 and the card was blank although the record holds the player's name
// (P0025 keeps it as the `name` setting). Here a record that isn't connected still gives its name when it has one; an
// Xbox user's record is unchanged. A local client with no controller (-1) gets the empty string instead of the record
// before controller 0's.
#if defined(T6_STORE) && !defined(T6_STORE_ZM)
#define T6_SOURCE "universal/com_expressions_eval.cpp"
#include "universal/com_expressions.h"

ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum);  // qcommon/com_clients.cpp

extern int store_143051578;        // controller 0's live user record: its sign-in state (records 0x1170 bytes apart)
extern char store_143052692[32];   // ... and its name
static const unsigned LIVE_USER_RECORD_SIZE = 0x1170;

// src: 140451730 GetSelfGamertag. Enhanced (P0033, B0135): the record's name whenever it has one, connected or not.
void GetSelfGamertag(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	const long long controller = Com_LocalClient_GetControllerIndex(localClientNum);
	const char *name = "";
	if (controller >= 0 && controller < 4)
	{
		const char *record = reinterpret_cast<const char *>(&store_143051578) + controller * LIVE_USER_RECORD_SIZE;
		const char *recordName = store_143052692 + controller * LIVE_USER_RECORD_SIZE;
		if (*reinterpret_cast<const int *>(record) > 0 || recordName[0] != 0)
			name = recordName;
	}
	Operand result;
	result.dataType = VAL_STRING;
	result.internals.string = name;
	dataStack->stack[dataStack->numOperandLists].operands[0] = result;
	dataStack->stack[dataStack->numOperandLists].operandCount = 1;
	dataStack->stack[dataStack->numOperandLists].operands[1].dataType = VAL_INT;
	++dataStack->numOperandLists;
}
#endif
