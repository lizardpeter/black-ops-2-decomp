#pragma once
// WebM/WebM_capture_pc.cpp's capture target and staging copies (src/webm/webm_capture_pc_store.cpp; the Vulkan
// renderer's are enhanced/gfx_vk/webm_capture_pc.cpp's)
#ifdef T6_STORE
void WebM_Capture_ReleaseTargets();  // inlined in WebMRTEnc_DisableAsync
#endif
