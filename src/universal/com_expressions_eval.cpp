// universal/com_expressions_eval.cpp (CoDMPServer_PC: com_expressions_eval.obj), Store build
//
// The menu expressions' functions (UIExpression.* in LUI). Only the Store's GetSelfGamertag and GetTempString so far.
#define T6_SOURCE "universal/com_expressions_eval.cpp"
#ifdef T6_STORE
#include "universal/com_expressions.h"

ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum);  // qcommon/com_clients.cpp

// The live user records, one per controller, 0x1170 bytes apart (layout not mapped): their sign-in state and name.
// Only controller 0's fields are identified (store_143051578, store_143052692); another controller's are the same
// field in its record.
extern int store_143051578;
extern char store_143052692[32];
static const unsigned LIVE_USER_RECORD_SIZE = 0x1170;

// 140451730  universal/com_expressions_eval.cpp (server 00745EC0 GetSelfGamertag; the Store's table of expression
// functions, 1409032B0, holds it at GetSelfGamertag's place in the names, 140902350, plus 6)
// The local client's controller's name while its record's state is above 0 (the server's Live_Base_IsConnected,
// inlined), otherwise the empty string, pushed as a string. B0135: the offline player (no Xbox user) is never
// connected, so the menus' player card shows no name; a local client with no controller (-1) reads the record before
// controller 0's.
void GetSelfGamertag(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	const long long controller = Com_LocalClient_GetControllerIndex(localClientNum);
	const char *record = reinterpret_cast<const char *>(&store_143051578) + controller * LIVE_USER_RECORD_SIZE;
	const char *name = *reinterpret_cast<const int *>(record) > 0 ? store_143052692 + controller * LIVE_USER_RECORD_SIZE : "";
	Operand result;  // built whole and stored whole, as the Store does (its padding with it)
	result.dataType = VAL_STRING;
	result.internals.string = name;
	dataStack->stack[dataStack->numOperandLists].operands[0] = result;
	dataStack->stack[dataStack->numOperandLists].operandCount = 1;
	dataStack->stack[dataStack->numOperandLists].operands[1].dataType = VAL_INT;
	++dataStack->numOperandLists;
}

extern int currentTempOperand;
extern char s_tempOperandValueAsString[32][256];

// 00742A50  universal/com_expressions_eval.cpp:366 (14043D1A0)
// The next of 32 buffers, used in turn, for a string an expression makes.
char *GetTempString()
{
	char *buffer = s_tempOperandValueAsString[currentTempOperand];
	currentTempOperand = (currentTempOperand + 1) % 32;
	return buffer;
}
#endif
