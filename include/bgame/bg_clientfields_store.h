// bgame/bg_clientfields.h: Store x64 script-registered fields.
#pragma once
#include "qcommon/qcommon.h"

struct clientFieldCodeCallback_s
{
	unsigned int bHasCodeCallback : 1;
	unsigned int bCodeCallbackIsFloatVal : 1;
	union
	{
		void (*floatCallbackFunc)(LocalClientNum_t, unsigned, float, float, bool, bool, const char *, bool);
		void (*uintCallbackFunc)(LocalClientNum_t, unsigned, unsigned, unsigned, bool, bool, const char *, bool);
	};
};
static_assert(sizeof(clientFieldCodeCallback_s) == 0x10, "clientFieldCodeCallback_s");

struct alignas(8) clientField_s  // only what is used here is named
{
	unsigned long long scriptCallbackFunc;
	clientFieldCodeCallback_s codeCallbackFunc;
	unsigned short nameHash;
	unsigned char unknown1A[2];
	unsigned int fieldOffset;
	unsigned int fieldType;
	float floatMin;
	float floatMax;
	unsigned int accessMask;
	int bSplitscreenHostOnly;
	int bCallbacksFor0WhenNew;
	unsigned char bitOffset;
	bool discardOnFinalize;  // name made up: 1400B2FBF saves the sign of the requested version here
	unsigned int numBits;
	unsigned int version;
};
static_assert(sizeof(clientField_s) == 0x48 && __builtin_offsetof(clientField_s, numBits) == 0x3C, "clientField_s");
static_assert(__builtin_offsetof(clientField_s, discardOnFinalize) == 0x39, "clientField_s.discardOnFinalize");
static_assert(__builtin_offsetof(clientField_s, version) == 0x40, "clientField_s.version");
static_assert(__builtin_offsetof(clientField_s, nameHash) == 0x18, "clientField_s.nameHash");

struct clientFieldNetfield_s
{
	int bitsUsed;
	int netFieldOffset;
};
static_assert(sizeof(clientFieldNetfield_s) == 8, "clientFieldNetfield_s");

struct clientFieldSet_s
{
	int numFields;
	clientField_s *pFields[160];  // BG_RegisterClientField at 1400B2E3E
	int numNetFields;
	clientFieldNetfield_s *pNetFields;
};
static_assert(__builtin_offsetof(clientFieldSet_s, numNetFields) == 0x508, "clientFieldSet_s.numNetFields");
static_assert(__builtin_offsetof(clientFieldSet_s, pNetFields) == 0x510, "clientFieldSet_s.pNetFields");
static_assert(sizeof(clientFieldSet_s) == 0x518, "clientFieldSet_s");
static_assert(__builtin_offsetof(clientFieldSet_s, pFields) == 8, "clientFieldSet_s.pFields");

struct clientFieldCallback_s
{
	clientField_s *pField;
	union
	{
		float oldFloat;
		unsigned oldInt;
	};
	union
	{
		float newFloat;
		unsigned newInt;
	};
	unsigned localClientNum;
	unsigned entNum;
	bool bInitialSnap;
	bool bNewEnt;
	bool bWasDemoJump;
};
static_assert(sizeof(clientFieldCallback_s) == 0x20, "clientFieldCallback_s");
static_assert(__builtin_offsetof(clientFieldCallback_s, bInitialSnap) == 0x18, "clientFieldCallback_s.bInitialSnap");

// Store moves the server's inline callback array into a separate allocation.
struct clientFieldCallbacks_s
{
	clientFieldCallback_s clientFieldCallbacks[1][256];
	unsigned int numCallbacks[1];
};
static_assert(__builtin_offsetof(clientFieldCallbacks_s, numCallbacks) == 0x2000, "clientFieldCallbacks_s.numCallbacks");

struct bgsClientFields_s
{
	int bRegistrationFinished;
	clientFieldSet_s clientFieldSets[12];
	unsigned int fieldHash;
	unsigned int highestVersionUsed;
	clientFieldCallbacks_s *pendingCallbacks;
};
static_assert(__builtin_offsetof(bgsClientFields_s, clientFieldSets) == 8, "bgsClientFields_s.clientFieldSets");

static_assert(__builtin_offsetof(bgsClientFields_s, fieldHash) == 0x3D28, "bgsClientFields_s.fieldHash");
static_assert(__builtin_offsetof(bgsClientFields_s, highestVersionUsed) == 0x3D2C, "bgsClientFields_s.highestVersionUsed");
static_assert(sizeof(bgsClientFields_s) == 0x3D38, "bgsClientFields_s");

int BG_SortClientFields(const void *arg0, const void *arg1);
unsigned int BG_BuildHashFromClientFieldSystem(bgsClientFields_s *system);
// The Store callers declare an opaque clientField_t return type. The data itself is clientField_s above.
struct clientField_t;
clientField_t *BG_RegisterClientField(int system, const char *name, int version, unsigned numBits, unsigned fieldType,
                                      unsigned long long callback, int splitscreenHostOnly, int callbacksForZero);
void BG_InitClientFields();
void BG_FinalizeClientFieldRegistration();
void BG_ShutdownClientFields();
void BG_RemoveDiscardedClientFields();
unsigned int BG_GetClientFieldVersion(const char *setName, const char *fieldName);
int BG_GetClientFieldSetFromSetName(const char *setName);
const char *BG_GetClientFieldSetName(int system);
clientField_s *BG_GetClientField(int system, const char *fieldName);
float BG_GetClientFieldFloatVal(int system, const char *fieldName, void *data);

void BG_AddClientfieldCallbackEvent(LocalClientNum_t client, unsigned entNum, clientField_s *field,
                                    unsigned oldInt, unsigned newInt, bool newEnt, bool initialSnap, bool wasDemoJump);
void BG_AddClientfieldCallbackEvent(LocalClientNum_t client, unsigned entNum, clientField_s *field,
                                    float oldFloat, float newFloat, bool newEnt, bool initialSnap, bool wasDemoJump);
void BG_ProcessClientFieldSet(int system, LocalClientNum_t client, int entNum, void *oldData, void *newData,
                              bool newEnt, bool wasDemoJump);
void BG_ExecuteClientFieldCallbacks(LocalClientNum_t client);
