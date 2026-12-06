// universal/com_memory.cpp
#pragma once

#ifdef T6_STORE
// The Store revision keeps copied strings in the script string table and drops the memory type argument.
const char *CopyString(const char *in);
void FreeString(const char *str);
#endif
