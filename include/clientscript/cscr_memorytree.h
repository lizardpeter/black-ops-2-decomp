// clientscript/cscr_memorytree.cpp
#pragma once

// The script string table's memory: a string id's text is at mt_buffer + 4 + 24 * id (SL_ConvertToString)
struct scrMemTreePub_t
{
	char *mt_buffer;
};
extern scrMemTreePub_t scrMemTreePub;
