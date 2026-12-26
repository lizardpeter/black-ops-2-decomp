// sound/sd_output_xa2.cpp, enhanced (P0201): the game's sound goes to Windows through WASAPI instead of XAudio2.
//
// XAudio2 only ever carried finished sound here: the game's own thread (Store MP 140565AC0) mixes blocks of 5.1 sound
// and gives them to one source voice. SD_OutputInit makes that voice, at the start and whenever the sound restarts
// (SND_RestartDriver, snd_restart). Here it makes objects of ours in its place, and lists the devices for the sound
// options. Everything else stays the exe's: it mixes, counts the blocks that wait in g_sd_buffersFlying, sleeps on
// g_sd_bufferReadyEvent while there are six, and takes the objects down again.
//
// The mixer's limit of six is compiled into it. To have fewer wait, the count starts above zero.
#ifdef T6_STORE
#include "enhanced/wasapi.h"
#include "sound/sound_output.h"
#include "universal/dvar.h"

struct SoundEngine;
struct SoundOutputVoice;

struct SoundSubmitMutex  // tlAtomicMutex
{
	unsigned __int64 threadId;
	int lockCount;
	SoundSubmitMutex *self;
};

extern SoundEngine *g_sd_xa2;                   // 140D24100
extern SoundOutputVoice *g_sd_xa2MasterVoice;   // 140D24108
extern SoundOutputVoice *g_sd_xa2SourceVoice;   // 140D24110
extern void *g_sd_bufferReadyEvent;             // 140D24120
extern volatile long g_sd_buffersFlying;        // 140D24128
extern volatile unsigned int g_sd_buffersSubmitted;
extern float g_sd_xa2MasterBuffers[SOUND_BLOCKS_MOST * SOUND_BLOCK * SOUND_CHANNELS];  // 140D24180
extern SoundSubmitMutex g_sd_bufferSubmitMutex;  // 140A6F548
extern int sd_outputinit_error;                  // 14249B034
extern const dvar_t *sd_xa2_device_guid;
extern const dvar_t *sd_xa2_device_name;
extern bool win_noSound;

#ifndef T6_STORE_SP
const dvar_t *_Dvar_RegisterEnum(const char *dvarName, const char **valueList, int defaultIndex, unsigned int flags);
#endif

namespace {
enum
{
	NOT_IMPLEMENTED = static_cast<int>(0x80004001),  // E_NOTIMPL
	MOST_DEVICES = 16,
	NAME_SIZE = 256,
	TEXT_UTF8 = 65001,
	PROPERTY_TEXT = 31,  // VT_LPWSTR
};
}  // namespace

struct SoundBuffer2  // XAUDIO2_BUFFER, whose start is all the mixer fills in
{
	unsigned int flags;
	unsigned int bytes;
	const float *data;
};

// IXAudio2 and IXAudio2SourceVoice, as the exe's own code calls them: every call but those that do something is unused.
struct SoundEngine
{
	virtual int WINAPI QueryInterface(const GUID &, void **out)
	{
		*out = nullptr;
		return NOT_IMPLEMENTED;
	}
	virtual unsigned int WINAPI AddRef() { return 1; }
	virtual unsigned int WINAPI Release() { return 0; }
};

struct SoundOutputVoice
{
	virtual void WINAPI GetVoiceDetails(void *) {}
	virtual int WINAPI SetOutputVoices(const void *) { return NOT_IMPLEMENTED; }
	virtual int WINAPI SetEffectChain(const void *) { return NOT_IMPLEMENTED; }
	virtual int WINAPI EnableEffect(unsigned int, unsigned int) { return NOT_IMPLEMENTED; }
	virtual int WINAPI DisableEffect(unsigned int, unsigned int) { return NOT_IMPLEMENTED; }
	virtual void WINAPI GetEffectState(unsigned int, int *) {}
	virtual int WINAPI SetEffectParameters(unsigned int, const void *, unsigned int, unsigned int) { return NOT_IMPLEMENTED; }
	virtual int WINAPI GetEffectParameters(unsigned int, void *, unsigned int) { return NOT_IMPLEMENTED; }
	virtual int WINAPI SetFilterParameters(const void *, unsigned int) { return NOT_IMPLEMENTED; }
	virtual void WINAPI GetFilterParameters(void *) {}
	virtual int WINAPI SetOutputFilterParameters(void *, const void *, unsigned int) { return NOT_IMPLEMENTED; }
	virtual void WINAPI GetOutputFilterParameters(void *, void *) {}
	virtual int WINAPI SetVolume(float, unsigned int) { return NOT_IMPLEMENTED; }
	virtual void WINAPI GetVolume(float *) {}
	virtual int WINAPI SetChannelVolumes(unsigned int, const float *, unsigned int) { return NOT_IMPLEMENTED; }
	virtual void WINAPI GetChannelVolumes(unsigned int, float *) {}
	virtual int WINAPI SetOutputMatrix(void *, unsigned int, unsigned int, const float *, unsigned int) { return 0; }
	virtual void WINAPI GetOutputMatrix(void *, unsigned int, unsigned int, float *) {}
	virtual void WINAPI DestroyVoice() { SoundOutput_Stop(); }
	virtual int WINAPI Start(unsigned int, unsigned int) { return 0; }
	virtual int WINAPI Stop(unsigned int, unsigned int) { return 0; }
	virtual int WINAPI SubmitSourceBuffer(const SoundBuffer2 *buffer, const void *)
	{
		SoundQueue_Submit(buffer->data);
		return 0;
	}
};

namespace {

using namespace wasapi;

SoundEngine s_engine;
SoundOutputVoice s_voice;

struct DeviceList
{
	int count;
	const char *names[MOST_DEVICES + 1];  // ends with a null
	const char *ids[MOST_DEVICES + 1];
	char nameText[MOST_DEVICES][NAME_SIZE];
	char idText[MOST_DEVICES][NAME_SIZE];
	wchar_t wideIds[MOST_DEVICES][SOUND_DEVICE_ID];
};

// Two, as the dvars point into the one in use while the other is filled
DeviceList s_lists[2];
int s_list;
bool s_listed;
bool s_followDefault;  // the player has not chosen another device than the default one
int s_index;           // the chosen device in the list, as the dvars had it

const PropertyKey FRIENDLY_NAME = {{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};

extern "C" __declspec(dllimport) Result WINAPI PropVariantClear(void *);
extern "C" __declspec(dllimport) int WINAPI WideCharToMultiByte(unsigned int codePage, unsigned int flags,
                                                                const wchar_t *text, int length, char *out, int size,
                                                                const char *unknown, int *usedUnknown);

void ToUtf8(const wchar_t *text, char *out)
{
	if (!text || !WideCharToMultiByte(TEXT_UTF8, 0, text, -1, out, NAME_SIZE, nullptr, nullptr))
		out[0] = 0;
	out[NAME_SIZE - 1] = 0;
}

int IndexOf(const DeviceList &list, const char *id)
{
	for (int i = 0; id && i < list.count; ++i)
		if (!strcmp(list.ids[i], id))
			return i;
	return -1;
}

void Add(DeviceList &list, Device *device)
{
	wchar_t *id = nullptr;
	PropertyStore *properties = nullptr;
	const int i = list.count;
	if (device->GetId(&id) >= 0 && id)
	{
		ToUtf8(id, list.idText[i]);
		int length = 0;
		for (; id[length] && length < SOUND_DEVICE_ID - 1; ++length)
			list.wideIds[i][length] = id[length];
		list.wideIds[i][length] = 0;
		strcpy(list.nameText[i], list.idText[i]);
		if (device->OpenPropertyStore(0, &properties) >= 0 && properties)
		{
			PropertyValue value = {};
			if (properties->GetValue(FRIENDLY_NAME, &value) >= 0 && value.type == PROPERTY_TEXT && value.text && value.text[0])
				ToUtf8(value.text, list.nameText[i]);
			PropVariantClear(&value);
			properties->Release();
		}
		list.ids[i] = list.idText[i];
		list.names[i] = list.nameText[i];
		++list.count;
	}
	CoTaskMemFree(id);
}

// The devices that can play, and which one is the default (0 if that can't be told)
int ListDevices(DeviceList &list)
{
	memset(&list, 0, sizeof(list));
	DeviceEnumerator *enumerator = nullptr;
	if (CoCreateInstance(CLSID_DeviceEnumerator, nullptr, CLASS_ALL, IID_DeviceEnumerator,
	                     reinterpret_cast<void **>(&enumerator)) < 0 || !enumerator)
		return 0;
	DeviceCollection *collection = nullptr;
	unsigned int count = 0;
	if (enumerator->EnumAudioEndpoints(RENDER, DEVICE_ACTIVE, &collection) >= 0 && collection)
	{
		if (collection->GetCount(&count) < 0)
			count = 0;
		for (unsigned int i = 0; i < count && list.count < MOST_DEVICES; ++i)
		{
			Device *device = nullptr;
			if (collection->Item(i, &device) >= 0 && device)
			{
				Add(list, device);
				device->Release();
			}
		}
		collection->Release();
	}
	int usual = -1;
	Device *device = nullptr;
	if (enumerator->GetDefaultAudioEndpoint(RENDER, CONSOLE, &device) >= 0 && device)
	{
		wchar_t *id = nullptr;
		char text[NAME_SIZE];
		if (device->GetId(&id) >= 0 && id)
		{
			ToUtf8(id, text);
			usual = IndexOf(list, text);
		}
		CoTaskMemFree(id);
		device->Release();
	}
	enumerator->Release();
	return usual < 0 ? 0 : usual;
}

const dvar_t *RegisterList(const char *name, const DeviceList &list, const char *const *strings, int index,
                           unsigned int flags)
{
	const char **const values = const_cast<const char **>(strings);
#ifdef T6_STORE_SP
	DvarValue value = {};
	value.integer = index;
	DvarLimits domain = {};
	domain.enumeration.stringCount = list.count;
	domain.enumeration.strings = values;
	const dvar_t *const dvar = Dvar_RegisterVariant(name, DVAR_TYPE_ENUM, flags, value, domain, "");
#else
	const dvar_t *const dvar = _Dvar_RegisterEnum(name, values, index, flags);
#endif
	if (dvar)  // registered before: it keeps the list it had then
	{
		dvar_t *const known = const_cast<dvar_t *>(dvar);
		known->domain.enumeration.stringCount = list.count;
		known->domain.enumeration.strings = values;
	}
	return dvar;
}

// The original listed the devices once. Listing them at every restart lets the options offer one plugged in since.
const wchar_t *ChooseDevice()
{
	const DeviceList &old = s_lists[s_list];
	int chosen = -1;
	bool follow = false;
	DeviceList &list = s_lists[s_listed ? !s_list : s_list];
	const int usual = ListDevices(list);
	if (s_listed)
	{
		const int index = Dvar_GetInt(sd_xa2_device_guid);
		follow = s_followDefault && index == s_index;
		if (!follow && index >= 0 && index < old.count)
			chosen = IndexOf(list, old.ids[index]);
	}
	// the first time, the config's choice is taken over by its name, if there is a device of that name
	sd_xa2_device_guid = RegisterList("sd_xa2_device_guid", list, list.ids, usual, DVAR_ARCHIVE);
	if (!s_listed)
		chosen = Dvar_GetInt(sd_xa2_device_guid);
	if (chosen < 0 || chosen >= list.count)
		chosen = usual;
	sd_xa2_device_name = RegisterList("sd_xa2_device_name", list, list.names, chosen, 0);
	if (list.count > 0)
	{
		if (Dvar_GetInt(sd_xa2_device_guid) != chosen)
			Dvar_SetInt(sd_xa2_device_guid, chosen);
		if (Dvar_GetInt(sd_xa2_device_name) != chosen)
			Dvar_SetInt(sd_xa2_device_name, chosen);
	}
	s_list = static_cast<int>(&list - s_lists);
	s_listed = true;
	s_index = chosen;
	s_followDefault = chosen == usual;
	return s_followDefault ? nullptr : list.wideIds[chosen];
}

void RegisterOthers(int devices)
{
#ifdef T6_STORE_SP
	DvarValue value = {};
	DvarLimits domain = {};
	value.integer = devices;
	domain.integer.max = MOST_DEVICES;
	Dvar_RegisterVariant("sd_xa2_num_devices", DVAR_TYPE_INT, 0, value, domain, "");
	value = {};
	domain = {};
	value.enabled = true;
	Dvar_RegisterVariant("sd_can_switch_device", DVAR_TYPE_BOOL, 0x40, value, domain, "");
#else
	_Dvar_RegisterInt("sd_xa2_num_devices", devices, 0, MOST_DEVICES, 0, "");
	_Dvar_RegisterBool("sd_can_switch_device", true, 0x40, "");
#endif
}

}  // namespace

void SoundOutput_GiveBack(int blocks)
{
	_InterlockedExchangeAdd(&g_sd_buffersFlying, -blocks);
	SetEvent(g_sd_bufferReadyEvent);
}

// 140568200. `reset`: the sound restarts, with the mixer's thread running and kept from submitting
void SD_OutputInit(bool reset)
{
	CoInitializeEx(nullptr, 0);
	g_sd_xa2 = nullptr;
	g_sd_xa2MasterVoice = nullptr;  // nothing but the exe's own shutdown would look at it
	g_sd_xa2SourceVoice = &s_voice;  // whatever comes of it: the mixer's thread doesn't ask
	memset(g_sd_xa2MasterBuffers, 0, sizeof(g_sd_xa2MasterBuffers));
	if (!reset)
		g_sd_bufferReadyEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	g_sd_buffersSubmitted = 0;
	if (win_noSound)
	{
		g_sd_buffersFlying = 0;
		sd_outputinit_error = -1;
		return;
	}
	const wchar_t *const device = ChooseDevice();
	RegisterOthers(s_lists[s_list].count);
	if (SoundOutput_Stop())
	{
		SoundQueue_Reset();
		g_sd_buffersFlying = SOUND_BLOCKS_MOST - SOUND_BLOCKS_LEAST;
	}
	if (!SoundOutput_Start(device))
	{
		sd_outputinit_error = -1;
		return;
	}
	sd_outputinit_error = 0;
	g_sd_xa2 = &s_engine;
	if (reset)
		SetEvent(g_sd_bufferReadyEvent);
	else
	{
		g_sd_bufferSubmitMutex.threadId = 0;
		g_sd_bufferSubmitMutex.self = &g_sd_bufferSubmitMutex;
		g_sd_bufferSubmitMutex.lockCount = 0;
	}
}
#endif
