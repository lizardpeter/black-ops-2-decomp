/* What enhanced/demonware/ecc.cpp calls: libtomcrypt's key functions, set up to run on libtommath and the system's
   random numbers. */
#include <tomcrypt.h>

int s_mp_rand_platform(void *out, size_t size);  /* random.c: 0 when it worked */

/* The key as the game keeps it, in a bdECCKey with other fields right behind: the library's, less the pointer to the
   curve. Only the functions below see it; the library gets its own. */
typedef struct {
	int type;
	int index;
	void *x, *y, *z, *k;
} GameKey;
_Static_assert(sizeof(GameKey) == 0x28, "bdECCKey holds one");

static ecc_key FromGame(const GameKey *game)
{
	ecc_key key;
	key.type = game->type;
	key.idx = game->index;
	key.dp = &ltc_ecc_sets[game->index];
	key.pubkey.x = game->x;
	key.pubkey.y = game->y;
	key.pubkey.z = game->z;
	key.k = game->k;
	return key;
}

static void ToGame(GameKey *game, const ecc_key *key)
{
	game->type = key->type;
	game->index = (int)(key->dp - ltc_ecc_sets);
	game->x = key->pubkey.x;
	game->y = key->pubkey.y;
	game->z = key->pubkey.z;
	game->k = key->k;
}

static unsigned long SystemRandom(unsigned char *out, unsigned long size, prng_state *state)
{
	return s_mp_rand_platform(out, size) == 0 ? size : 0;
}

/* Each call sets up what it needs, always to the same values: the sessions are opened from more than one thread. */
static void SetUp(void)
{
	ltc_mp = ltm_desc;
	prng_descriptor[0].name = "system";
	prng_descriptor[0].read = SystemRandom;
}

int t6_ecc_make_key(int size, GameKey *game)
{
	ecc_key key;
	int error;
	SetUp();
	if ((error = ecc_make_key(0, 0, size, &key)) == CRYPT_OK)
		ToGame(game, &key);
	return error;
}

int t6_ecc_export(unsigned char *out, unsigned long *size, int type, const GameKey *game)
{
	ecc_key key = FromGame(game);
	SetUp();
	return ecc_export(out, size, type, &key);
}

/* A peer's key. libtomcrypt checks that it is a point of the curve, its numbers taken modulo the prime; here they must
   also be in range, as the standard asks (SP 800-56A 5.6.2.3.3), and it must be written the one way ecc_export writes a
   public key, with nothing but the zeros the game sends after it. The original took private keys too, and both versions
   read a byte they never set when the key's kind is left empty. */
static int IsStrictPublicKey(const unsigned char *in, unsigned long size, ecc_key *key)
{
	unsigned char again[128];
	unsigned long length = sizeof(again), i;
	void *prime;
	int right = 0;
	if (key->type != PK_PUBLIC || ecc_export(again, &length, PK_PUBLIC, key) != CRYPT_OK || length > size)
		return 0;
	for (i = 0; i < size; ++i)
		if (in[i] != (i < length ? again[i] : 0))
			return 0;
	if (mp_init(&prime) != CRYPT_OK)
		return 0;
	if (mp_read_radix(prime, key->dp->prime, 16) == CRYPT_OK)
		right = mp_cmp_d(key->pubkey.x, 0) != LTC_MP_LT && mp_cmp_d(key->pubkey.y, 0) != LTC_MP_LT &&
		        mp_cmp(key->pubkey.x, prime) == LTC_MP_LT && mp_cmp(key->pubkey.y, prime) == LTC_MP_LT;
	mp_clear(prime);
	return right;
}

int t6_ecc_import(const unsigned char *in, unsigned long size, GameKey *game)
{
	ecc_key key;
	int error;
	SetUp();
	if ((error = ecc_import(in, size, &key)) != CRYPT_OK)
		return error;
	if (!IsStrictPublicKey(in, size, &key)) {
		ecc_free(&key);
		return CRYPT_INVALID_PACKET;
	}
	ToGame(game, &key);
	return CRYPT_OK;
}

void t6_ecc_free(GameKey *game)
{
	ecc_key key = FromGame(game);
	SetUp();
	ecc_free(&key);
}

int t6_ecc_shared_secret(const GameKey *own, const GameKey *theirs, unsigned char *out, unsigned long *size)
{
	ecc_key private_key = FromGame(own), public_key = FromGame(theirs);
	SetUp();
	return ecc_shared_secret(&private_key, &public_key, out, size);
}
