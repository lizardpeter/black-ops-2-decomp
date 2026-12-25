// bgame/bg_clientfields.cpp (Store builds): the networked fields scripts register. So far BG_GetFieldOffset.
#ifdef T6_STORE

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

// 0040DE40  bgame/bg_clientfields.cpp:13 (1400B1380)
int BG_GetFieldOffset(const NetField *pFields, int numFields, const char *pName)
{
	for (int i = 0; i < numFields; ++i)
	{
		if (!I_stricmp(pFields[i].name, pName))
			return pFields[i].offset;
	}
	Com_Error(ERR_DROP, "Netfield %s not found during BG_InitClientFields.", pName);
	return 0;
}

struct alignas(8) clientField_s  // only what is used here is named
{
	unsigned char unknown0[0x1C];
	unsigned int fieldOffset;
	unsigned int fieldType;
	float floatMin;
	float floatMax;
	unsigned int accessMask;
	unsigned char unknown30[8];
	unsigned char bitOffset;
	unsigned int numBits;
	unsigned int version;
};
static_assert(sizeof(clientField_s) == 0x48 && __builtin_offsetof(clientField_s, numBits) == 0x3C, "clientField_s");
clientField_s *BG_GetClientField(int system, const char *pFieldName);  // the server's takes what to do if there is none

// 0040F5C0  bgame/bg_clientfields.cpp:832 (1400B3030): the bits of all ones are the most it can be
float BG_GetClientFieldFloatVal(int system, const char *pFieldName, void *pData)
{
	const clientField_s *field = BG_GetClientField(system, pFieldName);
	const unsigned int val =
	    (*(unsigned int *)((char *)pData + field->fieldOffset) & field->accessMask) >> (field->bitOffset & 31);
	field = BG_GetClientField(system, pFieldName);
	return (field->floatMax - field->floatMin) / (float)((1 << (field->numBits & 31)) - 1) * (float)val +
	       field->floatMin;
}
#endif
