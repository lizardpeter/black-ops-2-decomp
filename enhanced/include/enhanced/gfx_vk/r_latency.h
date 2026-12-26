// enhanced/include/enhanced/gfx_vk/r_latency.h: the low latency modes' and the late latch's place in the game's frame
// (P0165, P0166; docs/low-latency.md, docs/late-latch.md).
#pragma once
#ifdef T6_EXPLICIT

// Once the renderer exists: the dvars, the frames' watcher, the mouse's record for the GPU. And before it goes.
void R_VkInitLatency();
void R_VkShutdownLatency();

// The main thread, before the frame reads its input: waits as r_lowLatency says.
void R_VkFrameStart();
// The main thread, around each wait for the render thread on the way to the hand-off: what it waits isn't the frame's work.
void R_VkHandOffWaits(bool over);
// The main thread, as it hands the frame to the render thread.
void R_VkFrameHandedOver();
// The render thread, as it starts on a frame (the main thread hands over no other until it is done).
void R_VkFrameDrawn();

// A line in t6_vulkan.log (enhanced/gfx_vk/r_init.cpp).
void R_VkLogLine(const char *text, const char *more);
#endif
