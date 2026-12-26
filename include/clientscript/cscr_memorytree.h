// clientscript/cscr_memorytree.cpp
#pragma once

// The script string table's memory: a string id's text is at mt_buffer + 4 + 24 * id (SL_ConvertToString)
struct scrMemTreePub_t
{
	char *mt_buffer;
};
extern scrMemTreePub_t scrMemTreePub;

// 00835C00  clientscript/cscr_stringlist.cpp (Store MP 14050A910, ZM 14050BAA0)
inline const char *SL_ConvertToString(unsigned int stringValue)
{
	return stringValue ? scrMemTreePub.mt_buffer + 24 * stringValue + 4 : nullptr;
}
// clientscript/cscr_stringlist.cpp: SL_AddRefToString (inlined in the Store): the count is the low half of the entry's first word
inline void SL_AddRefToString(unsigned int stringValue)
{
	__atomic_fetch_add(reinterpret_cast<int *>(scrMemTreePub.mt_buffer + 24 * stringValue), 1, __ATOMIC_SEQ_CST);
}
