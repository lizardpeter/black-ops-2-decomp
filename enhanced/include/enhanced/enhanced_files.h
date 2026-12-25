// The enhanced build's own files: its DLL (tools/build_runtime.py names it, runtime/loader loads it) and the files it
// keeps next to it. Zombies' have a _zm suffix and the campaign's _sp, as its log does (runtime/loader/xinput_proxy.c), so the two modes,
// whose settings differ, never share one.
#pragma once

#ifdef T6_STORE_ZM
#define T6_ENHANCED_DLL_A "t6_enhanced_zm.dll"
#define T6_ENHANCED_DLL L"t6_enhanced_zm.dll"
#define T6_ENHANCED_CFG_A "t6_enhanced_zm.cfg"
#define T6_ENHANCED_CFG L"t6_enhanced_zm.cfg"
#define T6_FRAME_TIMING_LOG L"t6_frame_timing_zm.log"
#ifdef T6_D3D12
#define T6_RENDERER_LOG L"t6_d3d12_zm.log"
#else
#define T6_RENDERER_LOG L"t6_vulkan_zm.log"
#endif
#elif defined(T6_STORE_SP)
#define T6_ENHANCED_DLL_A "t6_enhanced_sp.dll"
#define T6_ENHANCED_DLL L"t6_enhanced_sp.dll"
#define T6_ENHANCED_CFG_A "t6_enhanced_sp.cfg"
#define T6_ENHANCED_CFG L"t6_enhanced_sp.cfg"
#define T6_FRAME_TIMING_LOG L"t6_frame_timing_sp.log"
#ifdef T6_D3D12
#define T6_RENDERER_LOG L"t6_d3d12_sp.log"
#else
#define T6_RENDERER_LOG L"t6_vulkan_sp.log"
#endif
#else
#define T6_ENHANCED_DLL_A "t6_enhanced.dll"
#define T6_ENHANCED_DLL L"t6_enhanced.dll"
#define T6_ENHANCED_CFG_A "t6_enhanced.cfg"
#define T6_ENHANCED_CFG L"t6_enhanced.cfg"
#define T6_FRAME_TIMING_LOG L"t6_frame_timing.log"
#ifdef T6_D3D12
#define T6_RENDERER_LOG L"t6_d3d12.log"
#else
#define T6_RENDERER_LOG L"t6_vulkan.log"
#endif
#endif
