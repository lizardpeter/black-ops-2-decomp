// bgame/bg_clientfields.cpp: turn changes between snapshots into script and code callbacks.
#ifdef T6_STORE
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_memorytree.h"

static clientFieldCallback_s *ReserveCallback(LocalClientNum_t client, unsigned entNum, clientField_s *field,
                                              bool newEnt, bool initialSnap, bool wasDemoJump)
{
	auto *pending = bgs->clientFields->pendingCallbacks;
	if (!pending)
	{
		Com_Error(ERR_DROP, "Cannot add clientfield callbacks when no pending callback array allocated.");
		return nullptr;
	}
	unsigned &count = pending->numCallbacks[client];
	if (count == 256)  // B1001: twice the server's limit
	{
		Com_Error(ERR_DROP, "Ran out of clientfield callbacks.");
		return nullptr;
	}
	auto *event = &pending->clientFieldCallbacks[client][count++];
	event->pField = field;
	event->localClientNum = client;
	event->entNum = entNum;
	event->bInitialSnap = initialSnap;
	event->bNewEnt = newEnt;
	event->bWasDemoJump = wasDemoJump;
	return event;
}

// 0040F6D0  bgame/bg_clientfields.cpp:892 (1400B30B0)
void BG_AddClientfieldCallbackEvent(LocalClientNum_t client, unsigned entNum, clientField_s *field,
                                    unsigned oldInt, unsigned newInt, bool newEnt, bool initialSnap, bool wasDemoJump)
{
	if (auto *event = ReserveCallback(client, entNum, field, newEnt, initialSnap, wasDemoJump))
	{
		event->oldInt = oldInt;
		event->newInt = newInt;
	}
}

// 0040F760  bgame/bg_clientfields.cpp:922 (1400B3240)
void BG_AddClientfieldCallbackEvent(LocalClientNum_t client, unsigned entNum, clientField_s *field,
                                    float oldFloat, float newFloat, bool newEnt, bool initialSnap, bool wasDemoJump)
{
	if (auto *event = ReserveCallback(client, entNum, field, newEnt, initialSnap, wasDemoJump))
	{
		event->oldFloat = oldFloat;
		event->newFloat = newFloat;
	}
}

// 0040F800  bgame/bg_clientfields.cpp:943 (1400B33E0)
void BG_ExecuteClientFieldCallbacks(LocalClientNum_t client)
{
	if (!bgs->Scr_AddInt || !bgs->Scr_AddFloat || !bgs->clientFields->pendingCallbacks)
		return;

	for (unsigned i = 0; i < bgs->clientFields->pendingCallbacks->numCallbacks[client]; ++i)
	{
		auto &event = bgs->clientFields->pendingCallbacks->clientFieldCallbacks[client][i];
		if (event.pField->scriptCallbackFunc)
		{
			bgs->Scr_AddInt(event.bWasDemoJump);
			bgs->Scr_AddString(SL_ConvertToString(event.pField->nameHash));
			bgs->Scr_AddInt(event.bInitialSnap);
			bgs->Scr_AddInt(event.bNewEnt);
			if (event.pField->fieldType == 0)
			{
				bgs->Scr_AddInt(event.newInt);
				bgs->Scr_AddInt(event.oldInt);
			}
			else if (event.pField->fieldType == 1)
			{
				bgs->Scr_AddFloat(event.newFloat);
				bgs->Scr_AddFloat(event.oldFloat);
			}
			bgs->Scr_AddLocalClientNumber(event.localClientNum);
			bgs->Scr_ExecEntThreadNum(event.localClientNum, event.entNum, event.pField->scriptCallbackFunc, 7);
		}

		auto &code = event.pField->codeCallbackFunc;
		if (!code.bHasCodeCallback)
			continue;
		const char *name = SL_ConvertToString(event.pField->nameHash);
		auto localClient = static_cast<LocalClientNum_t>(event.localClientNum);
		if (code.bCodeCallbackIsFloatVal)
			code.floatCallbackFunc(localClient, event.entNum, event.oldFloat, event.newFloat, event.bNewEnt,
			                       event.bInitialSnap, name, event.bWasDemoJump);
		else
			code.uintCallbackFunc(localClient, event.entNum, event.oldInt, event.newInt, event.bNewEnt,
			                      event.bInitialSnap, name, event.bWasDemoJump);
	}
	bgs->clientFields->pendingCallbacks->numCallbacks[client] = 0;
}

// 0040FB10  bgame/bg_clientfields.cpp:995 (1400B3860)
void BG_ProcessClientFieldSet(int system, LocalClientNum_t client, int entNum, void *oldData, void *newData,
                              bool newEnt, bool wasDemoJump)
{
	const bool initialSnap = oldData == newData;
	const auto &set = bgs->clientFields->clientFieldSets[system];
	for (int i = 0; i < set.numFields; ++i)
	{
		auto *field = set.pFields[i];
		if (!field->scriptCallbackFunc && !field->codeCallbackFunc.bHasCodeCallback)
			continue;
		if (field->bSplitscreenHostOnly && !Com_LocalClient_IsPrimary(client))
			continue;

		unsigned before = *reinterpret_cast<unsigned *>(static_cast<char *>(oldData) + field->fieldOffset);
		unsigned after = *reinterpret_cast<unsigned *>(static_cast<char *>(newData) + field->fieldOffset);
		if (!initialSnap && !newEnt && !((before ^ after) & field->accessMask))
			continue;
		before = (before & field->accessMask) >> (field->bitOffset & 31);
		after = (after & field->accessMask) >> (field->bitOffset & 31);
		const bool skipZero = (initialSnap || newEnt) && !field->bCallbacksFor0WhenNew;
		if (field->fieldType == 0)
		{
			if (!skipZero || after)
				BG_AddClientfieldCallbackEvent(client, entNum, field, before, after, newEnt, initialSnap, wasDemoJump);
		}
		else if (field->fieldType == 1)
		{
			const float step = (field->floatMax - field->floatMin) / ((1u << (field->numBits & 31)) - 1);
			const float value = step * after + field->floatMin;
			if (!skipZero || value > 0.0f || value < 0.0f)
				BG_AddClientfieldCallbackEvent(client, entNum, field, step * before + field->floatMin, value,
				                               newEnt, initialSnap, wasDemoJump);
		}
	}
}
#endif
