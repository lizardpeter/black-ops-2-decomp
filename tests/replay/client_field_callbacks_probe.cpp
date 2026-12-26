// Compare the queued fields, script argument order and native callback payloads across snapshot updates.
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_memorytree.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#define MS __attribute__((ms_abi))

T6_THREAD bgs_t *bgs;
scrMemTreePub_t scrMemTreePub;
static bool primary;
bool Com_LocalClient_IsPrimary(LocalClientNum_t client) { return primary && client == LOCAL_CLIENT_0; }

struct Result
{
	clientFieldCallbacks_s pending;
	unsigned long long log[1024];
	unsigned count;
};
static Result out;

static void Record(unsigned long long value)
{
	if (out.count < 1024)
		out.log[out.count++] = value;
}
static void Int(int value) { Record(1); Record(value); }
static void Float(float value)
{
	unsigned word;
	memcpy(&word, &value, sizeof(word));
	Record(2);
	Record(word);
}
static void Text(const char *s) { Record(3); Record(reinterpret_cast<uintptr_t>(s)); }
static void Client(int c) { Record(4); Record(c); }
static void Run(int c, int ent, unsigned long long function, int count)
{
	Record(5); Record(c); Record(ent); Record(function); Record(count);
}
static MS void GameInt(int value) { Int(value); }
static MS void GameFloat(float value) { Float(value); }
static MS void GameText(const char *text) { Text(text); }
static MS void GameClient(int c) { Client(c); }
static MS void GameRun(int c, int e, unsigned long long f, int n) { Run(c, e, f, n); }

template<typename T>
static void Code(LocalClientNum_t c, unsigned ent, T oldValue, T newValue, bool added, bool initial,
                 const char *name, bool jump)
{
	Record(6); Record(c); Record(ent);
	unsigned a, b;
	memcpy(&a, &oldValue, sizeof(a));
	memcpy(&b, &newValue, sizeof(b));
	Record(a); Record(b); Record(added); Record(initial); Text(name); Record(jump);
}
template<typename T>
static MS void GameCode(LocalClientNum_t c, unsigned ent, T oldValue, T newValue, bool added, bool initial,
                         const char *name, bool jump)
{
	Code(c, ent, oldValue, newValue, added, initial, name, jump);
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	Record(7); Record(code);
	for (; *format; ++format)
		Record(*format);
}
extern "C" MS void Error(errorParm_t code, const char *format) { Com_Error(code, format); }

static int Test(unsigned char *image, const unsigned *rva)
{
	using AddInt = void (MS *)(LocalClientNum_t, unsigned, clientField_s *, unsigned, unsigned, bool, bool, bool);
	using AddFloat = void (MS *)(LocalClientNum_t, unsigned, clientField_s *, float, float, bool, bool, bool);
	using Process = void (MS *)(int, LocalClientNum_t, int, void *, void *, bool, bool);
	auto addInt = reinterpret_cast<AddInt>(image + rva[0]);
	auto addFloat = reinterpret_cast<AddFloat>(image + rva[1]);
	auto execute = reinterpret_cast<void (MS *)(LocalClientNum_t)>(image + rva[2]);
	auto process = reinterpret_cast<Process>(image + rva[3]);
	clientField_s fields[16] = {};
	bgsClientFields_s system = {};
	bgs->clientFields = &system;
	const auto client = LOCAL_CLIENT_0;
	Result expected;
	for (unsigned seed = 0; seed < 2048; ++seed)
	{
		bool initial = seed & 1, added = seed & 2, jump = seed & 4;
		unsigned oldData[16], newData[16];
		auto &set = system.clientFieldSets[seed % 12];
		set.numFields = 16;
		for (unsigned i = 0; i < 16; ++i)
		{
			clientField_s &field = fields[i];
			set.pFields[i] = &field;
			field.nameHash = i + 1;
			field.scriptCallbackFunc = (i & 2) ? 0x123456789ULL + i : 0;
			field.codeCallbackFunc.bHasCodeCallback = i & 1;
			field.fieldType = (seed + i) % 2;
			field.codeCallbackFunc.bCodeCallbackIsFloatVal = field.fieldType;
			field.fieldOffset = i * 4;
			field.bSplitscreenHostOnly = i & 4;
			field.bCallbacksFor0WhenNew = i & 8;
			field.floatMin = seed % 3 ? -0.25f : 0.0f;
			field.floatMax = 32.25f;
			field.bitOffset = (i * 3) % 16;
			field.numBits = 1 + ((i + seed) % 16);
			field.accessMask = ((1u << field.numBits) - 1) << field.bitOffset;
			oldData[i] = (i + 35 * seed) * 2654435761u;
			newData[i] = seed % 5 == 0 ? 0 : seed % 7 == 0 ? oldData[i] : oldData[i] ^ (31u * seed + i);
			snprintf(scrMemTreePub.mt_buffer + 24 * (i + 1) + 4, 20, "field_%u", i);
		}
		primary = seed & 8;
		*reinterpret_cast<int *>(image + rva[4]) = primary ? 0 : -1;
		for (int side = 0; side < 2; ++side)
		{
			memset(&out, 0, sizeof(out));
			system.pendingCallbacks = seed == 0 ? nullptr : &out.pending;
			if (seed == 1)
				out.pending.numCallbacks[0] = 256;
			bgs->Scr_AddInt = side ? Int : reinterpret_cast<decltype(&Int)>(GameInt);
			bgs->Scr_AddFloat = side ? Float : reinterpret_cast<decltype(&Float)>(GameFloat);
			bgs->Scr_AddString = side ? Text : reinterpret_cast<decltype(&Text)>(GameText);
			bgs->Scr_AddLocalClientNumber = side ? Client : reinterpret_cast<decltype(&Client)>(GameClient);
			bgs->Scr_ExecEntThreadNum = side ? Run : reinterpret_cast<decltype(&Run)>(GameRun);
			for (auto &field : fields)
			{
				auto &cb = field.codeCallbackFunc;
				if (cb.bCodeCallbackIsFloatVal)
					cb.floatCallbackFunc = side ? Code<float> : reinterpret_cast<decltype(cb.floatCallbackFunc)>(GameCode<float>);
				else
					cb.uintCallbackFunc = side ? Code<unsigned> : reinterpret_cast<decltype(cb.uintCallbackFunc)>(GameCode<unsigned>);
			}
			if (seed < 2)
			{
				if (side)
				{
					BG_AddClientfieldCallbackEvent(client, seed, fields, 4u, 7u, added, initial, jump);
					BG_AddClientfieldCallbackEvent(client, seed, fields, 2.f, -3.f, added, initial, jump);
				}
				else
				{
					addInt(client, seed, fields, 4, 7, added, initial, jump);
					addFloat(client, seed, fields, 2.f, -3.f, added, initial, jump);
				}
			}
			else
			{
				auto *before = initial ? newData : oldData;
				if (side)
					BG_ProcessClientFieldSet(seed % 12, client, seed, before, newData, added, jump);
				else
					process(seed % 12, client, seed, before, newData, added, jump);
				Record(out.pending.numCallbacks[0]);
				if (seed % 13 == 0)
					bgs->Scr_AddFloat = nullptr;
				side ? BG_ExecuteClientFieldCallbacks(client) : execute(client);
			}
			if (!side)
				memcpy(&expected, &out, sizeof(out));
			else if (memcmp(&expected, &out, sizeof(out)))
				return seed + 1;
		}
	}
	return 0;
}

extern "C" int CheckCallbacks(unsigned char *image, const unsigned *rva)
{
	static bgs_t game;
	char pool[24 * 17] = {};
	scrMemTreePub.mt_buffer = pool;
	*reinterpret_cast<char **>(image + rva[5]) = pool;
	bgs = &game;
	void *teb[12] = {}, *block[6] = {}, *slots[] = {block};
	teb[11] = slots;
	*reinterpret_cast<unsigned char *>(&block[1]) = 1;
	block[5] = bgs;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return -1;
	int result = Test(image, rva);
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return -2;
	return result;
}
