// Voice chat's sound devices (P0200): WASAPI, where the original goes through DirectSound, which Windows has played
// through WASAPI since Vista with a buffer of its own on top.
//
// Playback and the microphone each have a thread that opens the default device in shared mode and then sleeps until
// the device wants or has sound. IAudioClient3 (Windows 10) gives the shortest period the driver allows, often 2.67 ms;
// where it can't, IAudioClient gives the usual 10 ms. When a device goes away, or another becomes the default one, a new
// stream is opened.
#ifdef T6_STORE
#include "enhanced/wasapi.h"
#include "groupvoice/voice_stream.h"

namespace {

using namespace wasapi;

enum
{
	RECORDING_BUFFER = 1000000,  // 100 ms, in 100 ns
};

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

// One open stream. False from Open leaves nothing behind but what Close drops.
struct Opened
{
	SharedStream shared;
	RenderClient *render;
	CaptureClient *capture;

	bool Open(DeviceEnumerator *enumerator, const Stream &stream)
	{
		Device *endpoint = nullptr;
		if (enumerator->GetDefaultAudioEndpoint(stream.flow, CONSOLE, &endpoint) < 0 || !endpoint)
			return false;
		// The shortest buffer for playing. For the microphone a longer one: it is emptied as soon as there is sound, so
		// it adds no delay, and a thread that is late loses nothing.
		const bool good = shared.Open(endpoint, stream.ready, stream.flow == CAPTURE ? RECORDING_BUFFER : 0, 0);
		Drop(endpoint);
		if (!good)
			return false;
		AudioClient3 *const client = shared.client;
		if (stream.flow == CAPTURE)
		{
			VoiceMic_Open(shared.device.rate);
			return client->GetService(IID_CaptureClient, reinterpret_cast<void **>(&capture)) >= 0 && client->Start() >= 0;
		}
		VoiceMixer_Open(shared.device.rate);
		return client->GetService(IID_RenderClient, reinterpret_cast<void **>(&render)) >= 0 && Play() &&
		       client->Start() >= 0;
	}

	void Close()
	{
		if (shared.client)
			shared.client->Stop();
		Drop(render);
		Drop(capture);
		Drop(shared.client);
	}

	bool Play()
	{
		unsigned int waiting = 0;
		if (shared.client->GetCurrentPadding(&waiting) < 0)
			return false;
		const unsigned int wanted = shared.TwoPeriods();
		if (waiting >= wanted)
			return true;
		void *out = nullptr;
		if (render->GetBuffer(wanted - waiting, &out) < 0)
			return false;
		VoiceMixer_Render(out, static_cast<int>(wanted - waiting), &shared.device);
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
			VoiceMic_Capture(flags & BUFFER_SILENT ? nullptr : in, static_cast<int>(frames), &shared.device);
			if (capture->ReleaseBuffer(frames) < 0)
				return false;
		}
	}
};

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
