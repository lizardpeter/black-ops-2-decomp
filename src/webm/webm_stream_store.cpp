// WebM/WebM_stream.cpp, Store build (t6mp_msstore, t6zm_msstore): the end of the livestream's or a rendered film's
// capture. The file name is made up; the functions are the Xbox 360 client's vp8enc_webm.obj's.
#define T6_SOURCE "WebM/WebM_stream.cpp"
#ifdef T6_STORE
#include "webm/webm_capture_store.h"
#include "gfx_d3d/r_store_local.h"

extern bool store_disableVidRestart;         // 1441FC3CA: the encoder is enabled
extern int store_webmStreamState;            // 1441FC948: 0 stopped, 1 enabled, 2 while it streams
extern int store_webmStreamRequest;          // 1441FC9D8 (name made up): 2 from the enabling on
extern dvar_t *webm_encStreamEnabled;        // 1421E1D28
extern bool store_1421E2467;                 // the capture thread runs
extern bool store_webmCaptureStop;           // 1421E45C4
extern HANDLE store_webmStreamingEvent;      // 1421ED5E8
extern unsigned char *store_webmYPlane;      // 1421ED5D0
extern unsigned char *store_webmUPlane;      // 1421ED5D8
extern unsigned char *store_webmVPlane;      // 1421ED5E0
void PMem_Free(const char *name);            // 140470C30

// 14048FD20 (ZM 140490A10): asked until it returns true. While the stream is only enabled it is told to start, so that
// it can end; once it has stopped the capture thread is ended and waited for (yuv420_close, inlined), then its
// textures and the encoder's memory go.
bool WebMRTEnc_DisableAsync()
{
	if (!store_disableVidRestart)
		return true;
	store_webmStreamRequest = 0;
	if (store_webmStreamState == 1)
	{
		// Dvar_SetBool, inlined
		dvar_t *const dvar = webm_encStreamEnabled;
		if (!dvar || !dvar->name)
			return false;
		DvarValue value;
		if (dvar->type == DVAR_TYPE_BOOL)
			value.enabled = true;
		else
			value.string = "1";
		Dvar_SetVariant(dvar, value, DVAR_SOURCE_INTERNAL);
	}
	if (store_webmStreamState)
		return false;
	if (store_1421E2467)
	{
		store_webmCaptureStop = true;
		do
		{
			SetEvent(store_webmStreamingEvent);
			Sleep(10);
		} while (store_webmCaptureStop);
	}
	if (store_webmYPlane)
	{
		WebM_Capture_ReleaseTargets();
		store_webmVPlane = nullptr;
		store_webmUPlane = nullptr;
		store_webmYPlane = nullptr;
	}
	store_disableVidRestart = false;
	PMem_Free("webm_enc");
	return true;
}
#endif
