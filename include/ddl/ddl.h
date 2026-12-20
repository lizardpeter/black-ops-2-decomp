// ddl/: the DDL (Data Definition Language) stats buffer — the bit-packed store the stats system reads and writes
// through a schema. Only the pieces LiveStats_SetStatChangedInternal and its anti-cheat tail use are declared here.
#pragma once

// ddl/ddl_buffer.cpp
void DDL_Buffer_WriteBits(unsigned char *buffer, int offset, int size, unsigned int value);

// ddl/ddl_api.cpp
int DDL_SetRawBytes(unsigned char *buffer, int offset, int size, const char *valueToInsert);
