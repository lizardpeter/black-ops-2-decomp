// Voice chat's sound devices (P0191): WASAPI, where the original goes through DirectSound, which Windows has played
// through WASAPI since Vista with a buffer of its own on top.
//
// Playback and the microphone each have a thread that opens the default device in shared mode and then sleeps until
// the device wants or has sound. IAudioClient3 (Windows 10) gives the shortest period the driver allows, often 2.67 ms;
// where it can't, IAudioClient gives the usual 10 ms. A device that goes away, or another becoming the default one,
// opens a new stream: the original stayed silent until the sound was restarted.
#ifdef T6_STORE
#include "groupvoice/voice_stream.h"

#include <string.h>
#include <windows.h>

typedef int Result;  // HRESULT

namespace {

enum : unsigned int
{
	SHARED = 0,
	EVENT_CALLBACK = 0x00040000,      // AUDCLNT_STREAMFLAGS_EVENTCALLBACK
	BUFFER_SILENT = 2,                // AUDCLNT_BUFFERFLAGS_SILENT
	CLASS_ALL = 23,                   // CLSCTX_ALL
	RENDER = 0,                       // EDataFlow
	CAPTURE = 1,
	CONSOLE = 0,                      // ERole: the default device, as DirectSound's
	STOP_WAIT_MS = 3000,
	OPEN_AGAIN_MS = 1000,
	SILENT_DEVICE_MS = 2000,          // no word from a running stream for this long: open it again
	RECORDING_BUFFER = 1000000,       // 100 ms, in 100 ns
	MOST_RATE = 384000,
	MOST_CHANNELS = 32,
};
const Result PERIOD_LOCKED = static_cast<Result>(0x88890028);  // AUDCLNT_E_ENGINE_PERIODICITY_LOCKED

const GUID CLSID_DeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
const GUID IID_DeviceEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
const GUID IID_NotificationClient = {0x7991EEC9, 0x7E89, 0x4D85, {0x83, 0x90, 0x6C, 0x70, 0x3C, 0xEC, 0x60, 0xC0}};
const GUID IID_Unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
const GUID IID_AudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
const GUID IID_AudioClient3 = {0x7ED4EE07, 0x8E67, 0x4CD4, {0x8C, 0x1A, 0x2B, 0x7A, 0x59, 0x87, 0xAD, 0x42}};
const GUID IID_RenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
const GUID IID_CaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};

}  // namespace

// Windows' interfaces, as far as they are used. Not in the unnamed namespace: a compiler may take a class there that
// nothing in this file implements for one nothing implements at all, and leave out the calls (GCC does).
namespace wasapi {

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
	virtual Result WINAPI SetClientProperties(const void *) = 0;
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

struct Device : Unknown
{
	virtual Result WINAPI Activate(const GUID &, unsigned int context, void *, void **) = 0;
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
	virtual Result WINAPI EnumAudioEndpoints(int, unsigned int, void **) = 0;
	virtual Result WINAPI GetDefaultAudioEndpoint(int flow, int role, Device **) = 0;
	virtual Result WINAPI GetDevice(const wchar_t *, Device **) = 0;
	virtual Result WINAPI RegisterEndpointNotificationCallback(NotificationClient *) = 0;
	virtual Result WINAPI UnregisterEndpointNotificationCallback(NotificationClient *) = 0;
};

}  // namespace wasapi

namespace {

using namespace wasapi;

extern "C" __declspec(dllimport) Result WINAPI CoInitializeEx(void *, unsigned int);
extern "C" __declspec(dllimport) void WINAPI CoUninitialize();
extern "C" __declspec(dllimport) Result WINAPI CoCreateInstance(const GUID &, void *, unsigned int, const GUID &, void **);
extern "C" __declspec(dllimport) void WINAPI CoTaskMemFree(void *);

template <typename T>
void Drop(T *&object)
{
	if (object)
		object->Release();
	object = nullptr;
}

// Wakes a stream's thread when Windows makes another device the default one
struct DefaultDeviceWatch : NotificationClient
{
	int flow;
	HANDLE changed;

	// it lives as long as the thread that registered it, which unregisters it
	Result WINAPI QueryInterface(const GUID &id, void **out) override
	{
		if (memcmp(&id, &IID_Unknown, sizeof(id)) && memcmp(&id, &IID_NotificationClient, sizeof(id)))
		{
			*out = nullptr;
			return static_cast<Result>(0x80004002);  // E_NOINTERFACE
		}
		*out = this;
		return 0;
	}
	unsigned int WINAPI AddRef() override { return 1; }
	unsigned int WINAPI Release() override { return 1; }
	Result WINAPI OnDeviceStateChanged(const wchar_t *, unsigned int) override { return 0; }
	Result WINAPI OnDeviceAdded(const wchar_t *) override { return 0; }
	Result WINAPI OnDeviceRemoved(const wchar_t *) override { return 0; }
	Result WINAPI OnDefaultDeviceChanged(int which, int role, const wchar_t *) override
	{
		if (which == flow && role == static_cast<int>(CONSOLE))
			SetEvent(changed);
		return 0;
	}
	Result WINAPI OnPropertyValueChanged(const wchar_t *, const void *) override { return 0; }
};

struct Stream
{
	const unsigned int flow;
	HANDLE thread;
	HANDLE stop;       // events
	HANDLE changed;
	HANDLE ready;
	volatile bool open;
};

Stream s_playback = {RENDER}, s_capture = {CAPTURE};

VoiceDevice FormatOf(const WaveFormatExtensible *wave)
{
	VoiceDevice device = {VOICE_FORMAT_NONE, wave->channels, static_cast<int>(wave->rate)};
	unsigned int kind = wave->tag;
	if (kind == 0xFFFE && wave->extraBytes >= 22)
		kind = static_cast<unsigned int>(wave->subFormat.Data1);
	if (wave->channels == 0 || wave->channels > MOST_CHANNELS || wave->rate < 8000 || wave->rate > MOST_RATE ||
	    wave->blockAlign != wave->channels * wave->bits / 8)
		return device;
	if (kind == 3 && wave->bits == 32)
		device.format = VOICE_FORMAT_FLOAT;
	else if (kind == 1)
		device.format = wave->bits == 16   ? VOICE_FORMAT_INT16
		                : wave->bits == 24 ? VOICE_FORMAT_INT24
		                : wave->bits == 32 ? VOICE_FORMAT_INT32
		                                   : VOICE_FORMAT_NONE;
	return device;
}

// One open stream. False from Open leaves nothing behind but what Close drops.
struct Opened
{
	AudioClient3 *client;
	RenderClient *render;
	CaptureClient *capture;
	VoiceDevice device;
	unsigned int bufferFrames;
	unsigned int periodFrames;

	// IAudioClient3's shortest period, or the one another program has the device locked to
	bool InitializeShortest(Device *endpoint)
	{
		unsigned int period = 0;
		for (int attempt = 0; attempt < 2; ++attempt)
		{
			WaveFormatExtensible *wave = nullptr;
			if (endpoint->Activate(IID_AudioClient3, CLASS_ALL, nullptr, reinterpret_cast<void **>(&client)) < 0)
			{
				client = nullptr;
				return false;
			}
			Result result = client->GetMixFormat(&wave);
			if (result >= 0 && period == 0)
			{
				unsigned int usual = 0, step = 0, most = 0;
				result = client->GetSharedModeEnginePeriod(wave, &usual, &step, &period, &most);
			}
			if (result >= 0)
			{
				device = FormatOf(wave);
				result = device.format == VOICE_FORMAT_NONE || period == 0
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

	// The shortest buffer for playing. For the microphone a longer one: it is emptied as soon as there is sound, so it
	// adds no delay, and a thread that is late loses nothing.
	bool InitializeUsual(Device *endpoint, unsigned int flow)
	{
		WaveFormatExtensible *wave = nullptr;
		if (endpoint->Activate(IID_AudioClient, CLASS_ALL, nullptr, reinterpret_cast<void **>(&client)) < 0)
		{
			client = nullptr;
			return false;
		}
		long long usual = 0, least = 0;
		Result result = client->GetMixFormat(&wave);
		if (result >= 0)
		{
			device = FormatOf(wave);
			result = device.format == VOICE_FORMAT_NONE
			             ? -1
			             : client->Initialize(SHARED, EVENT_CALLBACK, flow == CAPTURE ? RECORDING_BUFFER : 0, 0, wave, nullptr);
		}
		if (result >= 0)
			result = client->GetDevicePeriod(&usual, &least);
		CoTaskMemFree(wave);
		periodFrames = static_cast<unsigned int>((usual * device.rate + 9999999) / 10000000);
		return result >= 0;
	}

	bool Open(DeviceEnumerator *enumerator, const Stream &stream)
	{
		Device *endpoint = nullptr;
		if (enumerator->GetDefaultAudioEndpoint(stream.flow, CONSOLE, &endpoint) < 0 || !endpoint)
			return false;
		bool good = InitializeShortest(endpoint);
		if (!good)
		{
			Drop(client);
			good = InitializeUsual(endpoint, stream.flow);
		}
		Drop(endpoint);
		if (!good || client->GetBufferSize(&bufferFrames) < 0 || client->SetEventHandle(stream.ready) < 0)
			return false;
		if (stream.flow == CAPTURE)
		{
			VoiceMic_Open(device.rate);
			return client->GetService(IID_CaptureClient, reinterpret_cast<void **>(&capture)) >= 0 && client->Start() >= 0;
		}
		VoiceMixer_Open(device.rate);
		return client->GetService(IID_RenderClient, reinterpret_cast<void **>(&render)) >= 0 && Play() &&
		       client->Start() >= 0;
	}

	void Close()
	{
		if (client)
			client->Stop();
		Drop(render);
		Drop(capture);
		Drop(client);
	}

	// Two periods wait in the device: the one it plays and the next. More would only be delay.
	bool Play()
	{
		unsigned int waiting = 0;
		if (client->GetCurrentPadding(&waiting) < 0)
			return false;
		unsigned int wanted = periodFrames * 2;
		if (wanted == 0 || wanted > bufferFrames)
			wanted = bufferFrames;
		if (waiting >= wanted)
			return true;
		void *out = nullptr;
		if (render->GetBuffer(wanted - waiting, &out) < 0)
			return false;
		VoiceMixer_Render(out, static_cast<int>(wanted - waiting), &device);
		return render->ReleaseBuffer(wanted - waiting, 0) >= 0;
	}

	bool Record()
	{
		for (;;)
		{
			unsigned int frames = 0, flags = 0;
			void *in = nullptr;
			if (capture->GetNextPacketSize(&frames) < 0)
				return false;
			if (frames == 0)
				return true;
			if (capture->GetBuffer(&in, &frames, &flags, nullptr, nullptr) < 0)
				return false;
			VoiceMic_Capture(flags & BUFFER_SILENT ? nullptr : in, static_cast<int>(frames), &device);
			if (capture->ReleaseBuffer(frames) < 0)
				return false;
		}
	}
};

// Windows' own scheduling for sound threads; without avrt.dll, the highest ordinary priority
void RaisePriority()
{
	typedef HANDLE(WINAPI * SetCharacteristics)(const char *task, DWORD *index);
	const HMODULE avrt = LoadLibraryA("avrt.dll");
	const SetCharacteristics set =
	    avrt ? reinterpret_cast<SetCharacteristics>(GetProcAddress(avrt, "AvSetMmThreadCharacteristicsA")) : nullptr;
	DWORD index = 0;
	if (!set || !set("Pro Audio", &index))
		SetThreadPriority(reinterpret_cast<HANDLE>(-2), 15);  // this thread, time critical
}

DWORD WINAPI StreamThread(void *argument)
{
	Stream &stream = *static_cast<Stream *>(argument);
	const Result com = CoInitializeEx(nullptr, 0);  // multithreaded
	RaisePriority();
	DefaultDeviceWatch watch;
	watch.flow = static_cast<int>(stream.flow);
	watch.changed = stream.changed;
	DeviceEnumerator *enumerator = nullptr;
	bool watching = false, running = true;
	while (running)
	{
		if (!enumerator)
		{
			if (CoCreateInstance(CLSID_DeviceEnumerator, nullptr, CLASS_ALL, IID_DeviceEnumerator,
			                     reinterpret_cast<void **>(&enumerator)) < 0)
				enumerator = nullptr;
			watching = enumerator && enumerator->RegisterEndpointNotificationCallback(&watch) >= 0;
		}
		ResetEvent(stream.changed);
		Opened opened = {};
		bool good = enumerator && opened.Open(enumerator, stream);
		stream.open = good;
		const HANDLE events[3] = {stream.stop, stream.changed, stream.ready};
		while (good)
		{
			const DWORD woken = WaitForMultipleObjects(3, events, FALSE, SILENT_DEVICE_MS);
			if (woken == WAIT_OBJECT_0)
				running = false;
			good = woken == WAIT_OBJECT_0 + 2 && (stream.flow == CAPTURE ? opened.Record() : opened.Play());
			if (woken == WAIT_OBJECT_0 + 1)
				SetEvent(stream.changed);  // for the wait below: open again at once
		}
		stream.open = false;
		opened.Close();
		if (running && WaitForMultipleObjects(2, events, FALSE, OPEN_AGAIN_MS) == WAIT_OBJECT_0)
			running = false;
	}
	if (watching)
		enumerator->UnregisterEndpointNotificationCallback(&watch);
	Drop(enumerator);
	if (com >= 0)
		CoUninitialize();
	return 0;
}

bool StartStream(Stream &stream)
{
	if (stream.thread && WaitForSingleObject(stream.thread, 0) == WAIT_OBJECT_0)  // one StopStream gave up on
	{
		CloseHandle(stream.thread);
		stream.thread = nullptr;
	}
	if (stream.thread)
	{
		ResetEvent(stream.stop);
		return true;
	}
	if (!stream.stop)
	{
		stream.stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
		stream.changed = CreateEventA(nullptr, FALSE, FALSE, nullptr);
		stream.ready = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	}
	if (!stream.stop || !stream.changed || !stream.ready)
		return false;
	ResetEvent(stream.stop);
	stream.thread = CreateThread(nullptr, 0, StreamThread, &stream, 0, nullptr);
	return stream.thread != nullptr;
}

void StopStream(Stream &stream)
{
	if (!stream.thread)
		return;
	SetEvent(stream.stop);
	// A driver that hangs mustn't keep the game from closing. The thread then still has the stream: it stays its own.
	if (WaitForSingleObject(stream.thread, STOP_WAIT_MS) != WAIT_OBJECT_0)
		return;
	CloseHandle(stream.thread);
	stream.thread = nullptr;
}

}  // namespace

bool VoicePlayback_Start()
{
	return StartStream(s_playback);
}

void VoicePlayback_Stop()
{
	StopStream(s_playback);
}

bool VoiceCapture_Start()
{
	return StartStream(s_capture);
}

void VoiceCapture_Stop()
{
	StopStream(s_capture);
}

bool VoiceCapture_IsOpen()
{
	return s_capture.open;
}
#endif
