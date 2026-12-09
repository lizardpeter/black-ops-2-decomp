// enhanced/qcommon/enhanced_config.cpp: archived settings kept in t6_enhanced.cfg next to t6_enhanced.dll (P0023).
#pragma once

#include "qcommon/qcommon.h"

// Adds the file's text to the command buffer (Com_ExecStartupConfigs, once at startup); nothing when there's no file.
void EnhancedConfig_AddToBuffer(LocalClientNum_t localClientNum);

// Writes the file again when an archived dvar changed since the last call and the text differs (once a frame).
void EnhancedConfig_WriteIfChanged();
