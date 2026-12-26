// The game's sound device (P0196): WASAPI, on a thread of its own, where the original goes through XAudio2.
//
// The thread opens the device in shared mode with the shortest period its driver allows and sleeps until the device
// wants sound, or the mixer has some it was waiting for. A device that goes away, or a change of the default device
// when that is what plays, is followed without the game noticing. While there is none, the mixer's sound is thrown away
// at the speed it would have played, so that the game's sounds end when they should.
#ifdef T6_STORE
#include "enhanced/wasapi.h"
#include "sound/sound_output.h"

namespace {

using namespace wasapi;

enum
{
	CATEGORY_GAME_EFFECTS = 6,  // AudioCategory_GameEffects, as the original's
	NO_DEVICE_MS = 5,
};

HANDLE s_thread;
HANDLE s_stop, s_changed, s_ready, s_submitted;  // events
wchar_t s_deviceId[SOUND_DEVICE_ID];             // empty: the default device

bool Same(const wchar_t *a, const wchar_t *b)
{
	while (*a && *a == *b)
		++a, ++b;
	return *a == *b;
}

void Copy(wchar_t *to, const wchar_t *from)
{
	int i = 0;
	for (; from && from[i] && i < SOUND_DEVICE_ID - 1; ++i)
		to[i] = from[i];
	to[i] = 0;
}

// Wakes the thread when another device may be the one to play on
struct DeviceWatch : NotificationClient
{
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
	Result WINAPI OnDeviceStateChanged(const wchar_t *, unsigned int) override
	{
		SetEvent(s_changed);
		return 0;
	}
	Result WINAPI OnDeviceAdded(const wchar_t *) override { return 0; }
	Result WINAPI OnDeviceRemoved(const wchar_t *) override { return 0; }
	Result WINAPI OnDefaultDeviceChanged(int flow, int role, const wchar_t *) override
	{
		if (flow == static_cast<int>(RENDER) && role == static_cast<int>(CONSOLE))
			SetEvent(s_changed);
		return 0;
	}
	Result WINAPI OnPropertyValueChanged(const wchar_t *, const void *) override { return 0; }
};

// The chosen device, or the default one while that isn't there
Device *Find(DeviceEnumerator *enumerator, wchar_t *id)
{
	Device *device = nullptr;
	unsigned int state = 0;
	if (s_deviceId[0] && enumerator->GetDevice(s_deviceId, &device) >= 0 && device &&
	    (device->GetState(&state) < 0 || state != DEVICE_ACTIVE))
		Drop(device);
	if (!device && (enumerator->GetDefaultAudioEndpoint(RENDER, CONSOLE, &device) < 0 || !device))
		return nullptr;
	wchar_t *name = nullptr;
	if (device->GetId(&name) < 0)
		name = nullptr;
	Copy(id, name);
	CoTaskMemFree(name);
	return device;
}

struct Playing
{
	SharedStream shared;
	RenderClient *render;
	wchar_t id[SOUND_DEVICE_ID];

	bool Open(DeviceEnumerator *enumerator)
	{
		Device *endpoint = Find(enumerator, id);
		if (!endpoint)
			return false;
		const bool good = shared.Open(endpoint, s_ready, 0, CATEGORY_GAME_EFFECTS);
		Drop(endpoint);
		if (!good)
			return false;
		SoundQueue_Open(&shared.device);
		return shared.client->GetService(IID_RenderClient, reinterpret_cast<void **>(&render)) >= 0 && Play(true) &&
		       shared.client->Start() >= 0;
	}

	void Close()
	{
		if (shared.client)
			shared.client->Stop();
		Drop(render);
		Drop(shared.client);
	}

	// Two periods wait in the device: the one it plays and the next. The mixer's sound goes in as soon as there is
	// some; only when the device is about to run out (`tick`: it has just taken a period) is what is missing made up.
	bool Play(bool tick)
	{
		unsigned int waiting = 0;
		if (shared.client->GetCurrentPadding(&waiting) < 0)
			return false;
		const int room = static_cast<int>(shared.TwoPeriods() - waiting);
		if (room <= 0)
			return true;
		int frames = SoundQueue_Ready();
		if (frames < room)
		{
			SoundQueue_WantMore();  // and what came in just before that
			frames = SoundQueue_Ready();
		}
		if (frames > room)
			frames = room;
		int missing = tick ? static_cast<int>(shared.periodFrames - waiting) - frames : 0;
		if (missing < 0)
			missing = 0;
		if (missing > room - frames)
			missing = room - frames;
		if (frames + missing == 0)
			return true;
		void *out = nullptr;
		if (render->GetBuffer(frames + missing, &out) < 0)
			return false;
		SoundQueue_Render(out, frames, missing, &shared.device);
		return render->ReleaseBuffer(frames + missing, 0) >= 0;
	}

	// Whether the change was about another device
	bool StillRight(DeviceEnumerator *enumerator) const
	{
		wchar_t now[SOUND_DEVICE_ID];
		Device *endpoint = Find(enumerator, now);
		const bool same = endpoint && Same(now, id);
		Drop(endpoint);
		return same;
	}
};

DWORD WINAPI PlayThread(void *)
{
	const Result com = CoInitializeEx(nullptr, 0);  // multithreaded
	RaisePriority();
	DeviceWatch watch;
	DeviceEnumerator *enumerator = nullptr;
	bool watching = false, running = true;
	const HANDLE events[4] = {s_stop, s_changed, s_ready, s_submitted};
	while (running)
	{
		if (!enumerator)
		{
			if (CoCreateInstance(CLSID_DeviceEnumerator, nullptr, CLASS_ALL, IID_DeviceEnumerator,
			                     reinterpret_cast<void **>(&enumerator)) < 0)
				enumerator = nullptr;
			watching = enumerator && enumerator->RegisterEndpointNotificationCallback(&watch) >= 0;
		}
		ResetEvent(s_changed);
		Playing playing = {};
		bool good = enumerator && playing.Open(enumerator), another = false;
		while (good)
		{
			const DWORD woken = WaitForMultipleObjects(4, events, FALSE, SILENT_DEVICE_MS);
			if (woken == WAIT_OBJECT_0)
				running = good = false;
			else if (woken == WAIT_OBJECT_0 + 1)
				good = !(another = !playing.StillRight(enumerator));
			else
				good = (woken == WAIT_OBJECT_0 + 2 || woken == WAIT_OBJECT_0 + 3) && playing.Play(woken == WAIT_OBJECT_0 + 2);
		}
		playing.Close();

		// until the next try the sound plays to nobody
		const DWORD since = GetTickCount();
		unsigned int skipped = 0;
		while (running && !another && GetTickCount() - since < OPEN_AGAIN_MS)
		{
			const DWORD woken = WaitForMultipleObjects(2, events, FALSE, NO_DEVICE_MS);
			if (woken == WAIT_OBJECT_0)
				running = false;
			another = woken == WAIT_OBJECT_0 + 1;
			const unsigned int due = (GetTickCount() - since) * (SOUND_RATE / 1000);
			SoundQueue_Skip(static_cast<int>(due - skipped));
			skipped = due;
		}
	}
	if (watching)
		enumerator->UnregisterEndpointNotificationCallback(&watch);
	Drop(enumerator);
	if (com >= 0)
		CoUninitialize();
	return 0;
}

}  // namespace

void SoundOutput_Submitted()
{
	SetEvent(s_submitted);
}

bool SoundOutput_Start(const wchar_t *deviceId)
{
	if (!s_stop)
	{
		s_stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
		s_changed = CreateEventA(nullptr, FALSE, FALSE, nullptr);
		s_ready = CreateEventA(nullptr, FALSE, FALSE, nullptr);
		s_submitted = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	}
	if (!s_stop || !s_changed || !s_ready || !s_submitted)
		return false;
	ResetEvent(s_stop);
	if (s_thread)  // SoundOutput_Stop gave up on it: it goes on
		return true;
	Copy(s_deviceId, deviceId);
	s_thread = CreateThread(nullptr, 0, PlayThread, nullptr, 0, nullptr);
	return s_thread != nullptr;
}

bool SoundOutput_Stop()
{
	if (!s_thread)
		return true;
	SetEvent(s_stop);
	if (WaitForSingleObject(s_thread, STOP_WAIT_MS) != WAIT_OBJECT_0)
		return false;  // a driver that hangs mustn't keep the game from closing
	CloseHandle(s_thread);
	s_thread = nullptr;
	return true;
}
#endif
