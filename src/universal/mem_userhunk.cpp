// universal/mem_userhunk.cpp (CoDMPServer_PC: mem_userhunk.obj)
//
// Hunk users: allocators that each scheme (default, debug, first fit, fixed, null) implements. So far their
// destruction.
#define T6_SOURCE "universal/mem_userhunk.cpp"

enum HU_ALLOCATION_SCHEME
{
	HU_SCHEME_DEFAULT = 0,
	HU_SCHEME_DEBUG = 1,
	HU_SCHEME_FIRSTFIT = 2,
	HU_SCHEME_FIXED = 3,
	HU_SCHEME_NULL = 4,
	HU_SCHEME_COUNT = 5,
};

struct HunkUser
{
	HU_ALLOCATION_SCHEME scheme;
	// the scheme's own state follows
};

struct ALLOCATION_SCHEME_FUNCTIONS
{
	HunkUser *(*Init)(void *, int, HU_ALLOCATION_SCHEME, unsigned int, void *, const char *, int);
	void (*Reset)(HunkUser *);
	void (*Destroy)(HunkUser *);
	void *(*Alloc)(HunkUser *, int, int, const char *);
	void (*Free)(HunkUser *, void *);
};
static_assert(sizeof(void *) != 4 || sizeof(ALLOCATION_SCHEME_FUNCTIONS) == 0x14, "ALLOCATION_SCHEME_FUNCTIONS");

extern ALLOCATION_SCHEME_FUNCTIONS g_HunkUserAllocationSchemeMap[HU_SCHEME_COUNT];

// 0078AC50  universal/mem_userhunk.cpp:528 (inlined in the Store build)
void Hunk_UserDestroy(HunkUser *user)
{
	g_HunkUserAllocationSchemeMap[user->scheme].Destroy(user);
}
