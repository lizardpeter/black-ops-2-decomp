// clientscript/cscr_variable.cpp, Store build: the script variables, one by one. An object's children are a list and
// a hash bucket each; an object is freed when the last reference to it goes.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

#include <stdio.h>
#include <string.h>

#include "database/db_registry.h"
#include "qcommon/qcommon.h"

extern "C" int sprintf(char *buffer, const char *format, ...);

// names made up (static in the server's Alloc functions): the last entry each instance was given
extern unsigned int store_lastChildVariable[SCRIPT_INSTANCE_MAX];
extern unsigned short store_lastObjectVariable[SCRIPT_INSTANCE_MAX];

ChildVariableValue *AllocChildVariable(scriptInstance_t inst, unsigned int &index);
void Scr_SetClassMap(scriptInstance_t inst, unsigned int classnum);
void ClearObjectInternal(scriptInstance_t inst, unsigned int parentId);
void FreeChildValuePart1(scriptInstance_t inst, ChildVariableValue *entry, unsigned int index, ObjectVariableValue *parentValue);
unsigned int Scr_NewTempObject(scriptInstance_t inst);
void Scr_EvalSizeValue(scriptInstance_t inst, VariableValue *value);
void Scr_UnmatchingTypesError(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);
const char *Scr_GetSourceFile_FastFile(const char *filename);
bool SetEntityFieldValue(scriptInstance_t inst, unsigned int classnum, int entnum, LocalClientNum_t clientNum,
                         unsigned int offset, VariableValue *value);
const char *XAnimGetAnimDebugName(const XAnim_s *anims, unsigned int animIndex);

namespace
{
// The object functions of cscr_variable.cpp, inlined
unsigned int AllocObjectOfType(scriptInstance_t inst, unsigned int type)
{
	unsigned int id;
	ObjectVariableValue *object = AllocVariable(inst, id);
	object->w.typeAndData = type;
	object->u.f.prev = 0;
	return id;
}
unsigned int Scr_AllocArray(scriptInstance_t inst)
{
	unsigned int id;
	ObjectVariableValue *object = AllocVariable(inst, id);
	object->w.typeAndData = VAR_ARRAY;
	object->u.f.prev = 0;
	object->u.f.next = 0;
	return id;
}
unsigned int ObjectType(scriptInstance_t inst, unsigned int id)
{
	return gScrVarGlob[inst].objectVariableValue[id].w.typeAndData & VAR_MASK;
}

// The end of both Alloc functions when there is nothing left: the variables are dumped, and the error is terminal
void OutOfVariables(scriptInstance_t inst, const char *format)
{
	Scr_TerminalError(inst, va(format, inst == SCRIPTINSTANCE_SERVER ? "server" : "client"));
}
}  // namespace

// 008390B0  clientscript/cscr_variable.cpp:1274 (14050C440). The Store looks for a free entry among the eight
// around the last one it gave out before it takes the free list's first.
ChildVariableValue *AllocChildVariable(scriptInstance_t inst, unsigned int &index)
{
	const unsigned int first = store_lastChildVariable[inst] & ~7u;
	ChildVariableValue *variables = gScrVarGlob[inst].childVariableValue;
	unsigned int newIndex = 0;
	for (unsigned int i = first ? 0 : 1; i < 8; ++i)  // entry 0 is the free list's head
	{
		if (variables[first + i].type == VAR_FREE)
		{
			newIndex = first + i;
			break;
		}
	}
	if (!newIndex)
	{
		newIndex = variables[0].u.f.next;
		if (!newIndex)
			OutOfVariables(inst, "exceeded maximum number of child %s script variables");
	}
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[newIndex];
	const unsigned int prev = entry->u.f.prev;
	const unsigned int next = entry->u.f.next;
	store_lastChildVariable[inst] = newIndex;
	index = newIndex;
	gScrVarGlob[inst].childVariableValue[prev].u.f.next = next;
	gScrVarGlob[inst].childVariableValue[next].u.f.prev = prev;
	return entry;
}

// 008392F0  clientscript/cscr_variable.cpp:1423 (14050C5D0): a new child in its bucket. An array counts its children
// and holds a reference to each key: a string's number, an object's from 0x10000 on or an int's around 0x800000.
unsigned int GetNewVariableIndexInternal3(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	unsigned int index;
	ChildVariableValue *entry = AllocChildVariable(inst, index);
	entry->next = *bucket;
	*bucket = index;
	entry->type = 0;
	entry->k = k;
	entry->name_lo = (unsigned char)name;
	ObjectVariableValue *parent = &gScrVarGlob[inst].objectVariableValue[parentId];
	if ((parent->w.typeAndData & VAR_MASK) == VAR_ARRAY)
	{
		++parent->u.f.next;
		if (name < 0x10000)
			AddRefToValue(inst, VAR_STRING, name & 0xFFFF);
		else if (name < 0x18000)
			AddRefToValue(inst, VAR_POINTER, name - 0x10000);
		else
			AddRefToValue(inst, VAR_INTEGER, name - MAX_ARRAYINDEX);
	}
	return index;
}

// 008393E0  clientscript/cscr_variable.cpp:1462 (14050C6A0): the new child is its parent's first
unsigned int GetNewVariableIndexInternal2(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	const unsigned int index = GetNewVariableIndexInternal3(inst, parentId, name, bucket, k);
	const scrVarGlob_t &glob = gScrVarGlob[inst];
	ObjectVariableChildren *children = &glob.objectVariableChildren[parentId];
	ChildVariableValue *entry = &glob.childVariableValue[index];
	const unsigned int nextSibling = children->firstChild;
	children->firstChild = index;
	entry->prevSibling = 0;
	entry->nextSibling = nextSibling;
	if (nextSibling)
	{
		glob.childVariableValue[nextSibling].prevSibling = index;
		return index;
	}
	children->lastChild = index;
	glob.objectVariableValue[parentId].w.typeAndData |= VAR_HAS_CHILDREN;
	return index;
}

// clientscript/cscr_variable.cpp (14050CA40; the server's FreeValue 0083AA30 ends with it): the entry goes to the front of the free list
void FreeChildValue(scriptInstance_t inst, ChildVariableValue *entry, unsigned int id)
{
	RemoveRefToValue(inst, entry->type, entry->u.value);
	entry->type = VAR_FREE;
	ChildVariableValue *variables = gScrVarGlob[inst].childVariableValue;
	const unsigned int newIndex = variables[0].u.f.next;
	entry->u.f.next = newIndex;
	entry->u.f.prev = 0;
	variables[newIndex].u.f.prev = id;
	variables[0].u.f.next = id;
}

// 0083A330  clientscript/cscr_variable.cpp:2071 (14050CEE0): as AllocChildVariable, for the objects
ObjectVariableValue *AllocVariable(scriptInstance_t inst, unsigned int &id)
{
	const unsigned int first = store_lastObjectVariable[inst] & 0xFFF8;
	ObjectVariableValue *variables = gScrVarGlob[inst].objectVariableValue;
	unsigned int newIndex = 0;
	for (unsigned int i = first ? 0 : 1; i < 8; ++i)
	{
		if ((variables[first + i].w.typeAndData & VAR_MASK) == VAR_FREE)
		{
			newIndex = first + i;
			break;
		}
	}
	if (!newIndex)
	{
		newIndex = variables[0].u.f.next;
		if (!newIndex)
			OutOfVariables(inst, "exceeded maximum number of parent %s script variables");
	}
	ObjectVariableValue *entry = &gScrVarGlob[inst].objectVariableValue[newIndex];
	const unsigned short prev = entry->u.f.prev;
	const unsigned short next = entry->u.f.next;
	store_lastObjectVariable[inst] = (unsigned short)newIndex;
	gScrVarGlob[inst].objectVariableValue[prev].u.f.next = next;
	gScrVarGlob[inst].objectVariableValue[next].u.f.prev = prev;
	id = newIndex;
	return entry;
}

// clientscript/cscr_variable.cpp (140513180; name made up, ClearVariableValue and GetObject in one): the instance's temporary
// variable emptied and given a new object
unsigned int Scr_NewTempObject(scriptInstance_t inst)
{
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[gScrVarPub[inst].tempVariable];
	RemoveRefToValue(inst, entry->type, entry->u.value);  // ClearVariableValue
	entry->type = 0;
	// GetObject, inlined
	entry = &gScrVarGlob[inst].childVariableValue[gScrVarPub[inst].tempVariable];
	if (entry->type)
		return entry->u.value;
	entry->type = VAR_POINTER;
	const unsigned int id = AllocObjectOfType(inst, VAR_OBJECT);
	entry->u.value = id;
	return id;
}

// 0083C940  clientscript/cscr_variable.cpp:4288 (140510090)
void Scr_SetClassMap(scriptInstance_t inst, unsigned int classnum)
{
	const unsigned int entArrayId = Scr_AllocArray(inst);
	gScrClassMap[inst][classnum].entArrayId = entArrayId;
	const unsigned int id = Scr_AllocArray(inst);
	gScrClassMap[inst][classnum].id = id;
}

// 0083CD90  clientscript/cscr_variable.cpp:4411 (1405104B0): the object that stands for an entity, made when a script
// first meets it
unsigned int Scr_GetEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t localClientNum)
{
	int entNumber = entnum;
	if (localClientNum && inst == SCRIPTINSTANCE_CLIENT)
		entNumber += localClientNum * ENTITIES_PER_CLIENT;
	const unsigned int index = GetVariable(inst, gScrClassMap[inst][classnum].entArrayId, ArrayName(entNumber));
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[index];
	if (entry->type)
		return entry->u.value;
	unsigned int id;
	ObjectVariableValue *object = AllocVariable(inst, id);  // AllocEntity
	object->u.f.next = (unsigned short)(localClientNum << 14 | (unsigned short)entnum);
	object->w.typeAndData = classnum << VAR_NAME_LOW_SHIFT | VAR_ENTITY;
	object->u.f.prev = 0;
	entry->u.value = id;
	entry->type = VAR_POINTER;
	return id;
}

// 0083AF60  clientscript/cscr_variable.cpp:2567 (14050D1C0): the field's variable, made if it isn't there. An entity's
// field with no variable of its own is left to SetVariableEntityFieldValue: 0, and which one in the instance's scrVarPub.
unsigned int Scr_GetVariableFieldIndex(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	const unsigned int typeAndData = gScrVarGlob[inst].objectVariableValue[parentId].w.typeAndData;
	const unsigned int type = typeAndData & VAR_MASK;
	if (type <= VAR_OBJECT)
		return GetVariable(inst, parentId, name);
	if (type == VAR_ENTITY)
	{
		if (typeAndData & VAR_HAS_CHILDREN)
		{
			if (const unsigned int id = FindVariable(inst, parentId, name))
				return id;
		}
		gScrVarPub[inst].entId = parentId;
		gScrVarPub[inst].entFieldName = name;
		return 0;
	}
	Scr_Error(inst, va("cannot set field of %s", var_typename[type]));
	return 0;
}

// 0083BA00  clientscript/cscr_variable.cpp:2907 (14050D3C0): a field the code knows is set there, any other becomes a
// variable of the entity's
void SetVariableEntityFieldValue(scriptInstance_t inst, unsigned int entId, unsigned int fieldName, VariableValue *value)
{
	const ObjectVariableValue *object = &gScrVarGlob[inst].objectVariableValue[entId];
	const unsigned int classnum = object->w.typeAndData >> VAR_NAME_LOW_SHIFT;
	const unsigned int fieldIndex = FindVariable(inst, gScrClassMap[inst][classnum].id, ArrayName((int)fieldName));
	if (fieldIndex)
	{
		const unsigned short entnum = object->u.f.next;
		if (SetEntityFieldValue(inst, classnum, entnum & 0x3FFF, (LocalClientNum_t)(entnum >> 14),
		                        gScrVarGlob[inst].childVariableValue[fieldIndex].u.value, value))
			return;
	}
	const unsigned int index = GetNewVariableIndexInternal2(inst, entId, fieldName, VariableBucket(inst, entId, fieldName),
	                                                        VariableMatch(entId, fieldName));
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[index];
	entry->type = (unsigned char)value->type;
	entry->u.value = value->u.pointerValue;
}

// 0083B6D0  clientscript/cscr_variable.cpp:2835 (14050D2A0): arrays inside are copied too, every other object is shared
void CopyArray(scriptInstance_t inst, unsigned int parentId, unsigned int newParentId)
{
	unsigned int id = gScrVarGlob[inst].objectVariableChildren[parentId].firstChild;
	while (id)
	{
		const ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[id];
		const unsigned char type = entry->type;
		const unsigned int name = (unsigned int)(unsigned short)entry->k << VAR_NAME_LOW_SHIFT | entry->name_lo;
		const unsigned int newIndex = GetNewVariableIndexReverseInternal(inst, newParentId, name);
		ChildVariableValue *newEntry = &gScrVarGlob[inst].childVariableValue[newIndex];
		newEntry->type = type;
		if (type == VAR_POINTER)
		{
			if (ObjectType(inst, entry->u.value) == VAR_ARRAY)
			{
				const unsigned int newArray = Scr_AllocArray(inst);
				newEntry->u.value = newArray;
				CopyArray(inst, entry->u.value, newArray);
			}
			else
			{
				newEntry->u.value = entry->u.value;
				AddRefToObject(inst, entry->u.value);
			}
		}
		else
		{
			newEntry->u = entry->u;
			AddRefToValue(inst, type, entry->u.value);
		}
		id = entry->nextSibling;
	}
}

// 0048AEA0  clientscript/scr_variable.h (140129B10)
void RemoveRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	switch (type)
	{
	case VAR_POINTER:
		Scr_FreeThread(inst, (unsigned short)value);  // RemoveRefToObject: the same code (14050D080)
		break;
	case VAR_STRING:
	case VAR_ISTRING:
		SL_RemoveRefToString(value);
		break;
	case VAR_VECTOR:
		RemoveRefToVector((const float *)Store_ScriptPointer(value));
		break;
	}
}

// 00840430  clientscript/cscr_variable.cpp:3089 (14050D5A0): `.size`: an array's elements, a string's characters, 1
// for any other object
void Scr_EvalSizeValue(scriptInstance_t inst, VariableValue *value)
{
	if (value->type == VAR_POINTER)
	{
		const unsigned int id = value->u.pointerValue;
		const ObjectVariableValue *object = &gScrVarGlob[inst].objectVariableValue[id];
		value->type = VAR_INTEGER;
		value->u.intValue = (object->w.typeAndData & VAR_MASK) == VAR_ARRAY ? object->u.f.next : 1;
		Scr_FreeThread(inst, (unsigned short)id);
		return;
	}
	if (value->type == VAR_STRING)
	{
		const unsigned int stringValue = value->u.stringValue;
		value->type = VAR_INTEGER;
		value->u.intValue = (int)strlen(SL_ConvertToString(stringValue));
		SL_RemoveRefToString(stringValue);
		return;
	}
	const char *error = va("size cannot be applied to %s", var_typename[value->type]);
	ClearValue(inst, value);
	Scr_Error(inst, error);
}

// 0083C350  clientscript/cscr_variable.cpp:3259 (14050D7B0): false, the message left for the caller, for a value with
// no text
bool Scr_CastString(scriptInstance_t inst, VariableValue *value)
{
	switch (value->type)
	{
	case VAR_STRING:
		return true;
	case VAR_INTEGER:
		value->type = VAR_STRING;
		value->u.stringValue = SL_GetStringForInt(value->u.intValue);
		return true;
	case VAR_FLOAT:
	{
		char tempString[128];
		value->type = VAR_STRING;
		sprintf(tempString, "%g", (double)value->u.floatValue);  // SL_GetStringForFloat
		value->u.stringValue = SL_GetString(tempString);
		return true;
	}
	case VAR_VECTOR:
	{
		const unsigned int index = value->u.pointerValue;
		value->type = VAR_STRING;
		const float *vectorValue = (const float *)Store_ScriptPointer(index);
		value->u.stringValue = SL_GetStringForVector(vectorValue);
		RemoveRefToVector(vectorValue);
		return true;
	}
	default:
		gScrVarPub[inst].error_message = va("cannot cast %s to string", var_typename[value->type]);
		ClearValue(inst, value);
		return false;
	}
}

// 00840530  clientscript/cscr_variable.cpp:3296 (14050D980): any value as text for a message: its type's name when it
// has none of its own
void Scr_CastDebugString(scriptInstance_t inst, VariableValue *value)
{
	const char *string;
	switch (value->type)
	{
	case VAR_STRING:
	case VAR_VECTOR:
	case VAR_FLOAT:
	case VAR_INTEGER:
		Scr_CastString(inst, value);
		return;
	case VAR_ISTRING:
		value->type = VAR_STRING;
		return;
	case VAR_ANIMATION:  // its tree above its index; always the server's trees
		string = XAnimGetAnimDebugName(gScrAnimPub[SCRIPTINSTANCE_SERVER].xanim_lookup[1][value->u.pointerValue >> 16].anims,
		                               value->u.pointerValue & 0xFFFF);
		break;
	case VAR_POINTER:
		string = var_typename[ObjectType(inst, value->u.pointerValue)];
		break;
	default:
		string = var_typename[value->type];
		break;
	}
	const unsigned int stringValue = SL_GetString(string);
	RemoveRefToValue(inst, value->type, value->u.pointerValue);
	value->u.stringValue = stringValue;
	value->type = VAR_STRING;
}

// 00840780  clientscript/cscr_variable.cpp:3417 (14050DAA0)
void Scr_UnmatchingTypesError(scriptInstance_t inst, VariableValue *value1, VariableValue *value2)
{
	const char *error_message = nullptr;
	if (!gScrVarPub[inst].error_message)
	{
		const int type1 = value1->type;
		const int type2 = value2->type;
		Scr_CastDebugString(inst, value1);
		Scr_CastDebugString(inst, value2);
		error_message = va("pair '%s' and '%s' has unmatching types '%s' and '%s'", SL_ConvertToString(value1->u.stringValue),
		                   SL_ConvertToString(value2->u.stringValue), var_typename[type1], var_typename[type2]);
	}
	ClearValue(inst, value1);
	ClearValue(inst, value2);
	Scr_Error(inst, error_message);
}

// 0083E0F0  clientscript/cscr_variable.cpp:5228 (140511AF0). The original goes on to read the missing file's text
// should Com_Error return.
const char *Scr_GetSourceFile_FastFile(const char *filename)
{
	const RawFile *rawfile = (const RawFile *)DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, filename, true, -1).data;
	if (!rawfile)
		Com_Error(ERR_DROP, "\x15" "cannot find '%s'", filename);
	return rawfile->buffer;
}
// 00838BD0  clientscript/cscr_variable.cpp:1150 (inlined): a child's index, 0 without one. One found below its bucket's first
// goes to the front.
static unsigned int FindVariableIndexInternal2(scriptInstance_t inst, unsigned int *bucket, unsigned int k)
{
	ChildVariableValue *variables = gScrVarGlob[inst].childVariableValue;
	unsigned int first = *bucket;
	if (!first)
		return 0;
	if (variables[first].k == k)
		return first;
	ChildVariableValue *prev = &variables[first];
	for (unsigned int index = prev->next; index; index = prev->next)
	{
		ChildVariableValue *entry = &variables[index];
		if (entry->k == k)
		{
			prev->next = entry->next;
			entry->next = first;
			*bucket = index;
			return index;
		}
		prev = entry;
	}
	return 0;
}

// 00838E20  clientscript/cscr_variable.cpp:1230 (14050C380)
unsigned int FindVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	return FindVariableIndexInternal2(inst, VariableBucket(inst, parentId, name), VariableMatch(parentId, name));
}

// 00839830  clientscript/cscr_variable.cpp:1601 (14050C830): a child's index, a new one's when there is none
unsigned int GetVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	unsigned int *bucket = VariableBucket(inst, parentId, name);
	unsigned int k = VariableMatch(parentId, name);
	unsigned int index = FindVariableIndexInternal2(inst, bucket, k);
	return index ? index : GetNewVariableIndexInternal2(inst, parentId, name, bucket, k);
}

// 00839710  clientscript/cscr_variable.cpp:1575 (14050C750): a new child after the others, where GetNewVariableIndexInternal2
// puts it before them
unsigned int GetNewVariableIndexReverseInternal(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	unsigned int index = GetNewVariableIndexInternal3(inst, parentId, name, VariableBucket(inst, parentId, name),
	                                                  VariableMatch(parentId, name));
	ObjectVariableChildren &children = gScrVarGlob[inst].objectVariableChildren[parentId];
	ChildVariableValue *variables = gScrVarGlob[inst].childVariableValue;
	unsigned int last = children.lastChild;
	children.lastChild = index;
	variables[index].nextSibling = 0;
	variables[index].prevSibling = last;
	if (last)
	{
		variables[last].nextSibling = index;
	}
	else
	{
		children.firstChild = index;
		gScrVarGlob[inst].objectVariableValue[parentId].w.typeAndData |= VAR_HAS_CHILDREN;
	}
	return index;
}

// 00839940  clientscript/cscr_variable.cpp:1629 (14050C920): takes a child out of its bucket; an array has one less, and
// the key that goes with it is dropped
void FreeChildValuePart1(scriptInstance_t inst, ChildVariableValue *entry, unsigned int index, ObjectVariableValue *parentValue)
{
	const unsigned short name_hi = static_cast<unsigned short>(entry->k);
	const unsigned short parentId = static_cast<unsigned short>(entry->k >> 16);
	if ((parentValue->w.typeAndData & VAR_MASK) == VAR_ARRAY)
	{
		--parentValue->u.f.next;
		VariableValue key;  // Scr_GetArrayIndexValue
		unsigned int name = name_hi << VAR_NAME_LOW_SHIFT | entry->name_lo;
		if (name < 0x10000)
		{
			key.type = VAR_STRING;
			key.u.stringValue = name;
		}
		else if (name < 0x18000)
		{
			key.type = VAR_POINTER;
			key.u.pointerValue = name - 0x10000;
		}
		else
		{
			key.type = VAR_INTEGER;
			key.u.intValue = static_cast<int>(name - MAX_ARRAYINDEX);
		}
		RemoveRefToValue(inst, &key);
	}
	unsigned int *link = VariableBucket(inst, parentId, name_hi << VAR_NAME_LOW_SHIFT | entry->name_lo);
	while (*link != index)
		link = &gScrVarGlob[inst].childVariableValue[*link].next;
	*link = entry->next;
}

// 00839C70  clientscript/cscr_variable.cpp:1771 (14050CAB0)
void RemoveVariableValue(scriptInstance_t inst, unsigned int parentId, unsigned int index)
{
	ObjectVariableValue *parentValue = &gScrVarGlob[inst].objectVariableValue[parentId];
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[index];
	FreeChildValuePart1(inst, entry, index, parentValue);
	// FreeChildValuePart2: out of the object's list
	unsigned int next = entry->nextSibling;
	unsigned int prev = entry->prevSibling;
	ObjectVariableChildren &children = gScrVarGlob[inst].objectVariableChildren[parentId];
	if (next)
	{
		gScrVarGlob[inst].childVariableValue[next].prevSibling = prev;
		if (prev)
			gScrVarGlob[inst].childVariableValue[prev].nextSibling = next;
		else
			children.firstChild = next;
	}
	else
	{
		children.lastChild = prev;
		if (prev)
		{
			gScrVarGlob[inst].childVariableValue[prev].nextSibling = 0;
		}
		else
		{
			children.firstChild = 0;
			gScrVarGlob[inst].objectVariableValue[parentId].w.typeAndData &= ~static_cast<unsigned int>(VAR_HAS_CHILDREN);
		}
	}
	FreeChildValue(inst, entry, index);
}

// 00839DE0  clientscript/cscr_variable.cpp:1797 (14050CBB0): every child goes, its value dropped and its entry on the free list
void ClearObjectInternal(scriptInstance_t inst, unsigned int parentId)
{
	ObjectVariableValue *parentValue = &gScrVarGlob[inst].objectVariableValue[parentId];
	ObjectVariableChildren &children = gScrVarGlob[inst].objectVariableChildren[parentId];
	unsigned int index = children.firstChild;
	if (!index)
		return;
	children.firstChild = 0;
	children.lastChild = 0;
	parentValue->w.typeAndData &= ~static_cast<unsigned int>(VAR_HAS_CHILDREN);
	do
	{
		ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[index];
		unsigned int next = entry->nextSibling;
		FreeChildValuePart1(inst, entry, index, parentValue);
		RemoveRefToValue(inst, entry->type, entry->u.value);
		entry->type = VAR_FREE;
		ChildVariableValue *variables = gScrVarGlob[inst].childVariableValue;
		unsigned int freeEntry = variables[0].u.f.next;
		entry->u.f.next = freeEntry;
		entry->u.f.prev = 0;
		variables[freeEntry].u.f.prev = index;
		variables[0].u.f.next = index;
		index = next;
	} while (index);
}

// 0083FD80  clientscript/cscr_variable.cpp:1840 (14050CCA0): and the object itself goes with the reference held meanwhile.
void ClearObject(scriptInstance_t inst, unsigned int parentId)
{
	AddRefToObject(inst, parentId);
	ClearObjectInternal(inst, parentId);
	ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	if (objects[parentId].u.f.prev)
	{
		--objects[parentId].u.f.prev;
		return;
	}
	objects[parentId].w.typeAndData = VAR_FREE;
	unsigned short freeEntry = objects[0].u.f.next;
	objects[parentId].u.f.next = freeEntry;
	objects[parentId].u.f.prev = 0;
	objects[freeEntry].u.f.prev = static_cast<unsigned short>(parentId);
	objects[0].u.f.next = static_cast<unsigned short>(parentId);
}

// 0048AE40  clientscript/scr_variable.h:752 (140129A70)
void AddRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	switch (type)
	{
	case VAR_POINTER:
		AddRefToObject(inst, value);
		break;
	case VAR_STRING:
	case VAR_ISTRING:
		SL_AddRefToString(value);
		break;
	case VAR_VECTOR:
		{
			float *vectorValue = static_cast<float *>(Store_ScriptPointer(value));
			RefVector *ref = (RefVector *)((char *)vectorValue - __builtin_offsetof(RefVector, vec));
			if (!ref->isPrecompiled)
				++ref->refCount;
			break;
		}
	}
}

// 0048AEA0  clientscript/scr_variable.h:759 (140129C40)
void RemoveRefToValue(scriptInstance_t inst, VariableValue *value)
{
	RemoveRefToValue(inst, value->type, value->u.pointerValue);
}

// 0083CC70  clientscript/cscr_variable.cpp:4383 (140510420): the object an entity has in the script VM, 0 when it has none
unsigned int FindEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t clientNum)
{
	if (clientNum && inst == SCRIPTINSTANCE_CLIENT)
		entnum += clientNum * ENTITIES_PER_CLIENT;
	unsigned int id = FindVariable(inst, gScrClassMap[inst][classnum].entArrayId, ArrayName(entnum));
	return id ? gScrVarGlob[inst].childVariableValue[id].u.value : 0;
}

// 00830010  clientscript/cscr_obj_compiler.cpp:766 (inlined): the number of a name the compiled scripts use, a new one's when
// it has none
extern const char *gCanonicalStringTable[13500];
extern unsigned int gCanonicalStringTableCount;
static unsigned int SL_GetCanonicalString(const char *string)
{
	for (unsigned int i = 1; i < gCanonicalStringTableCount; i = static_cast<unsigned short>(i) + 1)
	{
		if (!strcmp(string, gCanonicalStringTable[i]))
			return static_cast<unsigned short>(i);
	}
	if (gCanonicalStringTableCount >= 13500)
		Com_Error(ERR_FATAL, "Exceeded canonical string table limits\n");
	gCanonicalStringTable[gCanonicalStringTableCount] = string;
	return gCanonicalStringTableCount++;
}

// 0083CC20  clientscript/cscr_variable.cpp:4367 (140510300): a field's number among its class's, -1 for none
int Scr_GetOffset(scriptInstance_t inst, unsigned int classnum, const char *name)
{
	unsigned int field = SL_GetCanonicalString(name);
	unsigned int id = FindVariable(inst, gScrClassMap[inst][classnum].id, ArrayName(field));
	return id ? static_cast<int>(gScrVarGlob[inst].childVariableValue[id].u.value) : -1;
}
#endif
