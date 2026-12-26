// Windows' sound devices, for the enhanced build's own streams (P0195 voice chat, P0196 the game's sound): WASAPI's
// interfaces as far as they are used, and opening a shared-mode stream with the shortest delay the driver allows.
//
// IAudioClient3 (Windows 10) gives the shortest period, often 2.67 ms; where it can't, IAudioClient gives the usual 10 ms.
#pragma once
#include "enhanced/audio_format.h"

#include <windows.h>

typedef int Result;  // HRESULT

extern "C" __declspec(dllimport) Result WINAPI CoInitializeEx(void *, unsigned int);
extern "C" __declspec(dllimport) void WINAPI CoUninitialize();
extern "C" __declspec(dllimport) Result WINAPI CoCreateInstance(const GUID &, void *, unsigned int, const GUID &, void **);
extern "C" __declspec(dllimport) void WINAPI CoTaskMemFree(void *);

// Not an unnamed namespace: a compiler may take a class there that nothing in the file implements for one nothing
// implements at all, and leave out the calls (GCC does).
namespace wasapi {

enum : unsigned int
{
	SHARED = 0,
	EVENT_CALLBACK = 0x00040000,  // AUDCLNT_STREAMFLAGS_EVENTCALLBACK
	BUFFER_SILENT = 2,            // AUDCLNT_BUFFERFLAGS_SILENT
	CLASS_ALL = 23,               // CLSCTX_ALL
	RENDER = 0,                   // EDataFlow
	CAPTURE = 1,
	CONSOLE = 0,                  // ERole: the default device, as DirectSound's and XAudio2's
	DEVICE_ACTIVE = 1,            // DEVICE_STATE_ACTIVE
	MOST_RATE = 384000,
	MOST_CHANNELS = 32,
	STOP_WAIT_MS = 3000,
	OPEN_AGAIN_MS = 1000,
	SILENT_DEVICE_MS = 2000,      // no word from a running stream for this long: open it again
};
static const Result PERIOD_LOCKED = static_cast<Result>(0x88890028);  // AUDCLNT_E_ENGINE_PERIODICITY_LOCKED

static const GUID CLSID_DeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const GUID IID_DeviceEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const GUID IID_NotificationClient = {0x7991EEC9, 0x7E89, 0x4D85, {0x83, 0x90, 0x6C, 0x70, 0x3C, 0xEC, 0x60, 0xC0}};
static const GUID IID_Unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_AudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
static const GUID IID_AudioClient2 = {0x726778CD, 0xF60A, 0x4EDA, {0x82, 0xDE, 0xE4, 0x76, 0x10, 0xCD, 0x78, 0xAA}};
static const GUID IID_AudioClient3 = {0x7ED4EE07, 0x8E67, 0x4CD4, {0x8C, 0x1A, 0x2B, 0x7A, 0x59, 0x87, 0xAD, 0x42}};
static const GUID IID_RenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
static const GUID IID_CaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};

#pragma pack(push, 1)
struct WaveFormatExtensible
{
	unsigned short tag;  // 1 PCM, 3 float, 0xFFFE: `subFormat` starts with either
	unsigned short channels;
	unsigned int rate;
	unsigned int bytesPerSecond;
	unsigned short blockAlign;
	unsigned short bits;
	unsigned short extraBytes;
	unsigned short validBits;
	unsigned int channelMask;
	GUID subFormat;
};
#pragma pack(pop)

struct Unknown
{
	virtual Result WINAPI QueryInterface(const GUID &, void **) = 0;
	virtual unsigned int WINAPI AddRef() = 0;
	virtual unsigned int WINAPI Release() = 0;
};

struct ClientProperties
{
	unsigned int size;
	int offload;
	int category;
	int options;
};

struct AudioClient3 : Unknown  // IAudioClient, IAudioClient2, IAudioClient3
{
	virtual Result WINAPI Initialize(unsigned int mode, unsigned int flags, long long buffer, long long period,
	                                 const WaveFormatExtensible *, const GUID *session) = 0;
	virtual Result WINAPI GetBufferSize(unsigned int *) = 0;
	virtual Result WINAPI GetStreamLatency(long long *) = 0;
	virtual Result WINAPI GetCurrentPadding(unsigned int *) = 0;
	virtual Result WINAPI IsFormatSupported(unsigned int, const void *, void **) = 0;
	virtual Result WINAPI GetMixFormat(WaveFormatExtensible **) = 0;
	virtual Result WINAPI GetDevicePeriod(long long *usual, long long *least) = 0;
	virtual Result WINAPI Start() = 0;
	virtual Result WINAPI Stop() = 0;
	virtual Result WINAPI Reset() = 0;
	virtual Result WINAPI SetEventHandle(HANDLE) = 0;
	virtual Result WINAPI GetService(const GUID &, void **) = 0;
	virtual Result WINAPI IsOffloadCapable(int, BOOL *) = 0;
	virtual Result WINAPI SetClientProperties(const ClientProperties *) = 0;
	virtual Result WINAPI GetBufferSizeLimits(const void *, BOOL, long long *, long long *) = 0;
	virtual Result WINAPI GetSharedModeEnginePeriod(const WaveFormatExtensible *, unsigned int *usual,
	                                                unsigned int *step, unsigned int *least, unsigned int *most) = 0;
	virtual Result WINAPI GetCurrentSharedModeEnginePeriod(WaveFormatExtensible **, unsigned int *) = 0;
	virtual Result WINAPI InitializeSharedAudioStream(unsigned int flags, unsigned int period,
	                                                  const WaveFormatExtensible *, const GUID *session) = 0;
};

struct RenderClient : Unknown
{
	virtual Result WINAPI GetBuffer(unsigned int frames, void **) = 0;
	virtual Result WINAPI ReleaseBuffer(unsigned int frames, unsigned int flags) = 0;
};

struct CaptureClient : Unknown
{
	virtual Result WINAPI GetBuffer(void **, unsigned int *frames, unsigned int *flags, unsigned long long *,
	                                unsigned long long *) = 0;
	virtual Result WINAPI ReleaseBuffer(unsigned int frames) = 0;
	virtual Result WINAPI GetNextPacketSize(unsigned int *frames) = 0;
};

struct PropertyKey
{
	GUID set;
	unsigned int id;
};

struct PropertyValue  // PROPVARIANT
{
	unsigned short type;  // 31: text
	unsigned short reserved[3];
	const wchar_t *text;
	void *rest;
};

struct PropertyStore : Unknown
{
	virtual Result WINAPI GetCount(unsigned int *) = 0;
	virtual Result WINAPI GetAt(unsigned int, PropertyKey *) = 0;
	virtual Result WINAPI GetValue(const PropertyKey &, PropertyValue *) = 0;
};

struct Device : Unknown
{
	virtual Result WINAPI Activate(const GUID &, unsigned int context, void *, void **) = 0;
	virtual Result WINAPI OpenPropertyStore(unsigned int access, PropertyStore **) = 0;
	virtual Result WINAPI GetId(wchar_t **) = 0;
	virtual Result WINAPI GetState(unsigned int *) = 0;
};

struct DeviceCollection : Unknown
{
	virtual Result WINAPI GetCount(unsigned int *) = 0;
	virtual Result WINAPI Item(unsigned int, Device **) = 0;
};

struct NotificationClient : Unknown
{
	virtual Result WINAPI OnDeviceStateChanged(const wchar_t *, unsigned int) = 0;
	virtual Result WINAPI OnDeviceAdded(const wchar_t *) = 0;
	virtual Result WINAPI OnDeviceRemoved(const wchar_t *) = 0;
	virtual Result WINAPI OnDefaultDeviceChanged(int flow, int role, const wchar_t *) = 0;
	virtual Result WINAPI OnPropertyValueChanged(const wchar_t *, const void *) = 0;
};

struct DeviceEnumerator : Unknown
{
	virtual Result WINAPI EnumAudioEndpoints(int flow, unsigned int states, DeviceCollection **) = 0;
	virtual Result WINAPI GetDefaultAudioEndpoint(int flow, int role, Device **) = 0;
	virtual Result WINAPI GetDevice(const wchar_t *, Device **) = 0;
	virtual Result WINAPI RegisterEndpointNotificationCallback(NotificationClient *) = 0;
	virtual Result WINAPI UnregisterEndpointNotificationCallback(NotificationClient *) = 0;
};

template <typename T>
void Drop(T *&object)
{
	if (object)
		object->Release();
	object = nullptr;
}

inline AudioDevice FormatOf(const WaveFormatExtensible *wave)
{
	AudioDevice device = {AUDIO_FORMAT_NONE, wave->channels, static_cast<int>(wave->rate)};
	unsigned int kind = wave->tag;
	if (kind == 0xFFFE && wave->extraBytes >= 22)
		kind = static_cast<unsigned int>(wave->subFormat.Data1);
	if (wave->channels == 0 || wave->channels > MOST_CHANNELS || wave->rate < 8000 || wave->rate > MOST_RATE ||
	    wave->blockAlign != wave->channels * wave->bits / 8)
		return device;
	if (kind == 3 && wave->bits == 32)
		device.format = AUDIO_FORMAT_FLOAT;
	else if (kind == 1)
		device.format = wave->bits == 16   ? AUDIO_FORMAT_INT16
		                : wave->bits == 24 ? AUDIO_FORMAT_INT24
		                : wave->bits == 32 ? AUDIO_FORMAT_INT32
		                                   : AUDIO_FORMAT_NONE;
	return device;
}

// A shared-mode stream that wakes its thread each period. Its owner stops and drops `client`, also after Open failed.
struct SharedStream
{
	AudioClient3 *client;
	AudioDevice device;
	unsigned int bufferFrames;
	unsigned int periodFrames;

	// `buffer`, in 100 ns: what is asked for where there is no IAudioClient3; 0 for the shortest there is.
	// `category`: AUDIO_STREAM_CATEGORY
	bool Open(Device *endpoint, HANDLE ready, long long buffer, int category)
	{
		bool good = InitializeShortest(endpoint, category);
		if (!good)
		{
			Drop(client);
			good = InitializeUsual(endpoint, buffer, category);
		}
		return good && client->GetBufferSize(&bufferFrames) >= 0 && client->SetEventHandle(ready) >= 0;
	}

	// How much should wait in a playing device: the period it plays and the next. More would only be delay.
	unsigned int TwoPeriods() const
	{
		return periodFrames == 0 || periodFrames * 2 > bufferFrames ? bufferFrames : periodFrames * 2;
	}

private:
	bool Activate(Device *endpoint, const GUID &kind, int category)
	{
		if (endpoint->Activate(kind, CLASS_ALL, nullptr, reinterpret_cast<void **>(&client)) < 0)
		{
			client = nullptr;
			return false;
		}
		if (category)
		{
			const ClientProperties properties = {sizeof(properties), 0, category, 0};
			AudioClient3 *second = nullptr;  // IAudioClient2, which has the call
			if (client->QueryInterface(IID_AudioClient2, reinterpret_cast<void **>(&second)) >= 0 && second)
			{
				second->SetClientProperties(&properties);
				second->Release();
			}
		}
		return true;
	}

	void Take(const WaveFormatExtensible *wave)
	{
		device = FormatOf(wave);
	}

	// IAudioClient3's shortest period, or the one another program has the device locked to
	bool InitializeShortest(Device *endpoint, int category)
	{
		unsigned int period = 0;
		for (int attempt = 0; attempt < 2; ++attempt)
		{
			WaveFormatExtensible *wave = nullptr;
			if (!Activate(endpoint, IID_AudioClient3, category))
				return false;
			Result result = client->GetMixFormat(&wave);
			if (result >= 0 && period == 0)
			{
				unsigned int usual = 0, step = 0, most = 0;
				result = client->GetSharedModeEnginePeriod(wave, &usual, &step, &period, &most);
			}
			if (result >= 0)
			{
				Take(wave);
				result = device.format == AUDIO_FORMAT_NONE || period == 0
				             ? -1
				             : client->InitializeSharedAudioStream(EVENT_CALLBACK, period, wave, nullptr);
			}
			CoTaskMemFree(wave);
			if (result >= 0)
			{
				periodFrames = period;
				return true;
			}
			period = 0;
			WaveFormatExtensible *current = nullptr;
			if (result == PERIOD_LOCKED && client->GetCurrentSharedModeEnginePeriod(&current, &period) < 0)
				period = 0;
			CoTaskMemFree(current);
			Drop(client);  // a client that failed to initialize can't be used again
			if (period == 0)
				return false;
		}
		return false;
	}

	bool InitializeUsual(Device *endpoint, long long buffer, int category)
	{
		WaveFormatExtensible *wave = nullptr;
		if (!Activate(endpoint, IID_AudioClient, category))
			return false;
		long long usual = 0, least = 0;
		Result result = client->GetMixFormat(&wave);
		if (result >= 0)
		{
			Take(wave);
			result = device.format == AUDIO_FORMAT_NONE
			             ? -1
			             : client->Initialize(SHARED, EVENT_CALLBACK, buffer, 0, wave, nullptr);
		}
		if (result >= 0)
			result = client->GetDevicePeriod(&usual, &least);
		CoTaskMemFree(wave);
		periodFrames = static_cast<unsigned int>((usual * device.rate + 9999999) / 10000000);
		return result >= 0;
	}
};

// Windows' own scheduling for sound threads; without avrt.dll, the highest ordinary priority
inline void RaisePriority()
{
	typedef HANDLE(WINAPI * SetCharacteristics)(const char *task, DWORD *index);
	const HMODULE avrt = LoadLibraryA("avrt.dll");
	const SetCharacteristics set =
	    avrt ? reinterpret_cast<SetCharacteristics>(GetProcAddress(avrt, "AvSetMmThreadCharacteristicsA")) : nullptr;
	DWORD index = 0;
	if (!set || !set("Pro Audio", &index))
		SetThreadPriority(reinterpret_cast<HANDLE>(-2), 15);  // this thread, time critical
}

}  // namespace wasapi
