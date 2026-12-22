// The key exchange between players, enhanced (P0140): libtomcrypt 1.18.2 and libtommath 1.3.0 instead of the exe's 1.17
// and 0.41.
//
// Two players' games open a session by sending each other a public key (DemonWare's bdECCKey, on the P-224 curve) and
// agree on a secret nobody else can work out. So the game reads a key any player can have made up. bdECCKey reaches
// libtomcrypt only through these five functions and never looks inside a key, so the five are replaced together: a key
// one of them makes is only ever seen by the others. The key itself stays in the game's form, inside its bdECCKey:
// DemonWare's libtomcrypt has no pointer to the curve in it, which 1.17 as published and 1.18.2 do.
//
// The keys and secrets are the same as the original's in form and value: a player with this meets one without.
#ifdef T6_STORE
#include <stddef.h>

struct EccKey  // the ecc_key of the game's libtomcrypt (Store MP 14081F540, ZM 14081D030)
{
	int type;
	int index;  // of the curve, in the library's table
	void *x, *y, *z;
	void *k;
};
static_assert(sizeof(EccKey) == 0x28 && offsetof(EccKey, x) == 8, "ecc_key");

extern "C" {

// ecc_t6.c, on the current libraries
int t6_ecc_make_key(int size, EccKey *key);
int t6_ecc_export(unsigned char *out, unsigned long *size, int type, EccKey *key);
int t6_ecc_import(const unsigned char *in, unsigned long size, EccKey *key);
void t6_ecc_free(EccKey *key);
int t6_ecc_shared_secret(EccKey *own, EccKey *theirs, unsigned char *out, unsigned long *size);

// Store MP 14081F2E0, ZM 14081CDD0. The original drew the key from a generator of its own (Yarrow), started with 128
// bytes of the system's; here the system's is used directly.
int ecc_make_key(void *, int, int size, EccKey *key)
{
	return t6_ecc_make_key(size, key);
}

// Store MP 14081F570, ZM 14081D060
int ecc_export(unsigned char *out, unsigned long *size, int type, EccKey *key)
{
	return t6_ecc_export(out, size, type, key);
}

// Store MP 14081F710, ZM 14081D200
int ecc_import(const unsigned char *in, unsigned long size, EccKey *key)
{
	return t6_ecc_import(in, size, key);
}

// Store MP 14081F540, ZM 14081D030
void ecc_free(EccKey *key)
{
	t6_ecc_free(key);
}

// Store MP 14081FBB0, ZM 14081D6A0
int ecc_shared_secret(EccKey *own, EccKey *theirs, unsigned char *out, unsigned long *size)
{
	return t6_ecc_shared_secret(own, theirs, out, size);
}

}
#endif
