// clientscript/cscr_vm.cpp: send an event to matching waittill, waittillmatch and endon threads.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"

#include "clientscript/cscr_memorytree_store.h"
#include "scr_const.h"

void Scr_EvalEquality(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);

namespace
{
constexpr unsigned char OP_waittillmatch = 0x54;

bool MatchArguments(scriptInstance_t inst, VariableStackBuffer *stack, const VariableValue *top)
{
	const int count = *stack->pos;
	const unsigned char *buf = stack->buf + (stack->size - count) * 5;
	for (int i = 0; i < count; ++i, buf += 5, --top)
	{
		if (top->type == VAR_PRECODEPOS)
			return false;
		VariableValue expected;
		expected.type = *buf;
		if (expected.type == VAR_PRECODEPOS)
			break;
		memcpy(&expected.u, buf + 1, sizeof(expected.u));
		AddRefToValue(inst, expected.type, expected.u.pointerValue);
		VariableValue actual = *top;
		AddRefToValue(inst, actual.type, actual.u.pointerValue);
		Scr_EvalEquality(inst, &expected, &actual);
		scrVarPub_t *var = &gScrVarPub[inst];
		if (var->error_message)
		{
			RuntimeError(inst, stack->pos, i + 4, var->error_message, gScrVmGlob[inst].dialog_error_message);
			gScrVmGlob[inst].dialog_error_message = nullptr;
			var->error_message = nullptr;
			var->error_index = 0;
			return false;
		}
		if (!expected.u.intValue)
			return false;
	}
	++stack->pos;
	return true;
}

// Append the arguments in call order. Only move the saved stack when it outgrows its allocation.
void AppendArguments(scriptInstance_t inst, VariableStackBuffer *stack, ChildVariableValue *saved, VariableValue *top)
{
	const int oldSize = stack->size;
	int size = oldSize;
	do
	{
		--top;
		++size;
	} while (top->type != VAR_PRECODEPOS);
	const int bytes = 20 + 5 * size;
	const int needed = MT_GetSize(bytes);
	if (MT_GetSize(stack->bufLen) < needed)
	{
		RefVector *nodes = store_memTreeNodes;
		auto *larger = (VariableStackBuffer *)&nodes[(unsigned short)MT_AllocIndex(bytes)];
		larger->bufLen = (unsigned short)bytes;
		larger->pos = stack->pos;
		larger->localId = stack->localId;
		larger->waitTime = stack->waitTime;
		memcpy(larger->buf, stack->buf, 5 * oldSize);
		MT_FreeIndex((unsigned int)((RefVector *)stack - store_memTreeNodes), stack->bufLen);
		stack = larger;
		saved->u.value = Store_ScriptPointerIndex(stack);
	}
	unsigned char *buf = stack->buf + 5 * oldSize;
	stack->size = (unsigned short)size;
	for (int i = oldSize; i < size; ++i, buf += 5)
	{
		++top;
		AddRefToValue(inst, top->type, top->u.pointerValue);
		*buf = (unsigned char)top->type;
		memcpy(buf + 1, &top->u, sizeof(top->u));
	}
}

void Unpause(scriptInstance_t inst, unsigned int pauseId, unsigned int key, unsigned int selfKey)
{
	RemoveVariable(inst, pauseId, key);
	if (!gScrVarGlob[inst].objectVariableValue[pauseId].u.f.next)
		RemoveVariable(inst, gScrVarPub[inst].pauseArrayId, selfKey);
}
}  // namespace

// 00846310  clientscript/cscr_vm.cpp:4714 (14051AF60). Cancellation can change the list. After
// consuming an entry, start again from its current tail. Mismatches only move to the previous entry.
void VM_Notify(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int stringValue, VariableValue *top)
{
	if (inst == SCRIPTINSTANCE_SERVER && (stringValue == scr_const.death || stringValue == scr_const.disconnect))
		VM_Notify(inst, notifyListOwnerId, scr_const.death_or_disconnect, top);
	if (auto listener = gScrVmPub[inst].notifyListeners[0])
		listener(notifyListOwnerId, stringValue);
	scrVarGlob_t *g = &gScrVarGlob[inst];
	scrVarPub_t *var = &gScrVarPub[inst];
	const unsigned int listIndex = FindVariable(inst, notifyListOwnerId, NOTIFY_LIST_NAME);
	if (!listIndex)
		return;
	const unsigned int list = g->childVariableValue[listIndex].u.value;
	const unsigned int nameIndex = FindVariable(inst, list, stringValue);
	if (!nameIndex)
		return;
	const unsigned int nameList = g->childVariableValue[nameIndex].u.value;
	AddRefToObject(inst, nameList);
	var->evaluate = true;
	unsigned int index = g->objectVariableChildren[nameList].lastChild;
	while (index)
	{
		const unsigned int key = ChildName(&g->childVariableValue[index]);
		const unsigned int threadId = key - OBJECT_KEY_BASE;
		const unsigned int self = g->objectVariableValue[threadId].u.f.next;
		const unsigned int selfKey = OBJECT_KEY_BASE + self;
		const unsigned int pauseId = FindObject(inst, var->pauseArrayId, selfKey);
		const ChildVariableValue *entry = &g->childVariableValue[index];
		if (entry->type == VAR_UNDEFINED)
		{
			VM_CancelNotifyInternal(inst, notifyListOwnerId, threadId, list, nameList, stringValue);
			ObjectVariableValue *thread = &g->objectVariableValue[threadId];
			Scr_FreeThread(inst, thread->u.f.next);
			SetObjectType(thread, VAR_DEAD_THREAD);
			Unpause(inst, pauseId, key, selfKey);
			Scr_TerminateThread(inst, self);
		}
		else
		{
			auto *stack = (VariableStackBuffer *)Store_ScriptPointer(entry->u.value);
			const bool match = stack->pos[-1] == OP_waittillmatch;
			if (match && !MatchArguments(inst, stack, top))
			{
				index = g->childVariableValue[index].prevSibling;
				continue;
			}
			const bool append = !match && top->type != VAR_PRECODEPOS;
			const unsigned int handle = Store_ScriptPointerIndex(stack);
			const unsigned int timeId = GetArray(inst, GetVariable(inst, var->timeArrayId, var->time));
			const unsigned int id = GetNewVariableIndexInternal2(inst, timeId, key, VariableBucket(inst, timeId, key),
			                                                    VariableMatch(timeId, key));
			ChildVariableValue *saved = &g->childVariableValue[id];
			saved->u.value = handle;
			saved->type = VAR_STACK;
			VM_CancelNotifyInternal(inst, notifyListOwnerId, threadId, list, nameList, stringValue);
			Unpause(inst, pauseId, key, selfKey);
			ObjectVariableValue *thread = &g->objectVariableValue[threadId];
			thread->w.typeAndData = (thread->w.typeAndData & VAR_HAS_CHILDREN) | var->time << VAR_NAME_LOW_SHIFT |
			                        VAR_TIME_THREAD;
			if (append)
				AppendArguments(inst, stack, saved, top);
		}
		index = g->objectVariableChildren[nameList].lastChild;
	}
	Scr_FreeThread(inst, (unsigned short)nameList);
	var->evaluate = false;
}
#endif
