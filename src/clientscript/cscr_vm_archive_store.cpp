// clientscript/cscr_vm.cpp: save a suspended thread, restore its call frames and rebuild the local variable stack.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"

// 00844A60  clientscript/cscr_vm.cpp:3835 (14051A0D0). Code positions come from the saved frames
// and are packed as pointer table indices. localId walks up to the root thread while saving.
VariableStackBuffer *VM_ArchiveStack(scriptInstance_t inst, VariableValue *top, VariableValue *startTop,
                                     unsigned char *pos, unsigned int localVarCount, unsigned int *localId)
{
	const int size = (int)(top - startTop);
	const int bufLen = 20 + 5 * size;
	RefVector *nodes = store_memTreeNodes;
	auto *stack = (VariableStackBuffer *)&nodes[(unsigned short)MT_AllocIndex(bufLen)];
	stack->pos = pos;
	stack->waitTime = 0;
	stack->size = (unsigned short)size;
	stack->bufLen = (unsigned short)bufLen;
	stack->localId = *localId;
	scrVmPub_t *vm = &gScrVmPub[inst];
	vm->localVars -= localVarCount;
	unsigned char *buf = (unsigned char *)stack + bufLen;
	while (top != startTop)
	{
		unsigned int value;
		if (top->type == VAR_CODEPOS)
		{
			--vm->function_frame;
			--vm->function_count;
			value = Store_ScriptPointerIndex(vm->function_frame->fs.pos);
			vm->localVars -= vm->function_frame->fs.localVarCount;
			*localId = gScrVarGlob[inst].objectVariableValue[*localId].w.typeAndData >> VAR_NAME_LOW_SHIFT;
		}
		else
		{
			value = top->u.pointerValue;
		}
		buf -= 5;
		memcpy(buf + 1, &value, sizeof(value));
		*buf = (unsigned char)top->type;
		--top;
	}
	--vm->function_count;
	--vm->function_frame;
	AddRefToObject(inst, *localId);
	return stack;
}

// 00844CB0  clientscript/cscr_vm.cpp:4002 (14051A260)
int Scr_AddLocalVars(scriptInstance_t inst, unsigned int localId)
{
	const scrVarGlob_t *g = &gScrVarGlob[inst];
	unsigned int *locals = gScrVmPub[inst].localVars;
	int count = 0;
	for (unsigned int id = g->objectVariableChildren[localId].lastChild; id; id = g->childVariableValue[id].prevSibling)
		locals[++count] = id;
	gScrVmPub[inst].localVars += count;
	return count;
}

// 00844DC0  clientscript/cscr_vm.cpp:4022 (14051A2F0)
void VM_UnarchiveStack(scriptInstance_t inst, unsigned int startLocalId, const VariableStackBuffer *stackValue)
{
	scrVmPub_t *vm = &gScrVmPub[inst];
	VariableValue *top = vm->stack;
	vm->function_frame->fs.pos = stackValue->pos;
	++vm->function_count;
	++vm->function_frame;
	const unsigned char *buf = stackValue->buf;
	for (int i = 0; i < stackValue->size; ++i, buf += 5)
	{
		(++top)->type = *buf;
		unsigned int value;
		memcpy(&value, buf + 1, sizeof(value));
		if (top->type == VAR_CODEPOS)
		{
			vm->function_frame->fs.pos = (unsigned char *)Store_ScriptPointer(value);
			++vm->function_count;
			++vm->function_frame;
		}
		else
		{
			top->u.pointerValue = value;
		}
	}
	function_stack_t *fs = &gFs[inst];
	fs->pos = stackValue->pos;
	fs->top = top;
	fs->localId = stackValue->localId;
	SetObjectType(&gScrVarGlob[inst].objectVariableValue[startLocalId], VAR_THREAD);
	unsigned int id = fs->localId;
	function_frame_t *frames = vm->function_frame_start;
	frames[vm->function_count].fs.pos = stackValue->pos;
	frames[vm->function_count].fs.localId = id;
	for (int i = vm->function_count - 1; i; --i)
	{
		id = gScrVarGlob[inst].objectVariableValue[id].w.typeAndData >> VAR_NAME_LOW_SHIFT;
		frames[i].fs.localId = id;
	}
	for (int i = 1; i != vm->function_count; ++i)
		frames[i].fs.localVarCount = Scr_AddLocalVars(inst, frames[i].fs.localId);
	fs->localVarCount = Scr_AddLocalVars(inst, fs->localId);
	MT_FreeIndex((unsigned int)(((const RefVector *)stackValue) - store_memTreeNodes), stackValue->bufLen);
}
#endif
