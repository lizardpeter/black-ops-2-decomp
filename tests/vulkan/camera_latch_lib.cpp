// tests/vulkan/camera_latch_lib.cpp: the late latch's arithmetic (enhanced/camera_latch.h) as a library for
// tests/vulkan/test_latch_scene.py.
#include "enhanced/camera_latch.h"

extern "C" void Matrices(const CameraLatchParams *params, int x, int y, CameraLatchMatrices *out)
{
	CameraLatch_Matrices(*params, x, y, out);
}
