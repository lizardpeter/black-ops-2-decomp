// The material tables' lookups by name hash, bounded (P0044, B0032): R_SetPassShaderStableArguments and
// R_SetPassPixelShaderStableArguments find each argument's constant or texture by walking the material's table from
// where the last one matched (the table is in the arguments' order). The original walked with no end, past the table
// for a hash it doesn't hold, until it faulted or met a stray match.
#pragma once

// The def for hash: from *cursor to end, then once from the table's start; *cursor left at the match. Null when the
// table doesn't hold it (the argument is then skipped).
template <class Def>
inline const Def *Material_FindByHash(const Def *&cursor, const Def *table, unsigned int count, unsigned int hash)
{
	if (table == nullptr)
		return nullptr;
	const Def *end = table + count;
	for (const Def *def = cursor; def >= table && def < end; ++def)
		if (def->nameHash == hash)
			return cursor = def;
	for (const Def *def = table; def < end; ++def)
		if (def->nameHash == hash)
			return cursor = def;
	return nullptr;
}
