#pragma once

// enhanced/win32/win_main.cpp (P0030): the physical memory in MB, rounded up, kept within int (no 4 GB cap: B0125)
int Sys_PhysicalMemoryMB(unsigned long long totalPhys);
