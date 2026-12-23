// enhanced/win32/win_gdk_content.cpp (P0019): the DLC the game folder holds, as the Store would report it.
//
// The Store build learns what DLC it may use from two GDK calls its content start-up (Store MP 1406F5800, the
// platform's Content_Init) makes before it enables any pack:
//
// - XStoreQueryAssociatedProductsAsync (durable add-ons): its completion hands each product to the game's own
//   product callback (1403508A0), which marks the product owned when its Store ID is one of the game's three: the
//   base game 9NFB5MDCWF47, the Season Pass 9P0H6M2Q1QVM, the Personalization Pack 9NFR8RK6RT6S.
// - XPackageEnumeratePackages (the game, then content): each installed package goes to the game's package callback
//   (140350BC0), which marks it installed by the same IDs and asks to mount the Season Pass.
//
// A Season Pass pack is enabled when the Season Pass is owned and installed. The enhanced build has no Store, so
// these two calls report the packages whose files are in the game's folder, through the game's own callbacks:
// the Season Pass when zone\all\seasonpass.ipak is there (its files merged into the game's zone and sound folders, as
// its package layout installs them), and the Personalization Pack always (it has no files: it stands for the 31 store
// items of mp/mtxitems.csv, whose camos, reticles, cards and extra class sets are in the base game; 1406F54BF marks
// them owned from its flag, and the service's playlists switch them on, local_playlists.cpp). The mount of the Season Pass fails (no Store), so
// the game reads the merged files from the game's own folders, its fallback for an unmounted pack.
//
// P0075 (B0158): the content enumeration is also where discovery ends. The 360 client's platform content code calls
// Content_SetDiscovered(true) once its packages are enumerated; the Store build's Content_Init never does, and nothing
// else in either Store exe writes the flag, so LiveStorage_ProcessOnlineWAD (MP 1405AF0D0, ZM 1405ADF90) held the
// online WAD, and with it the stats fetch and everything online, for the whole tu11_waitOnContentTimeout (10 s)
// after every start. The content enumeration below marks discovery done, as the 360 client does.
#ifdef T6_STORE
#include <windows.h>

WINBASEAPI DWORD WINAPI GetFileAttributesW(const wchar_t *);

// The start of GDK's XStoreProduct (XStore.h): what the game's product callback reads
struct XStoreProduct
{
	const char *storeId;
	const char *title;
	const char *description;
	const char *language;
	const char *inAppOfferToken;
	char *linkUri;
	int productKind;
};

// Content_IsDiscovered's flag (Store MP 143E33FF3, ZM 143E32073; the 360 client's Content_SetDiscovered)
extern "C" bool s_contentDiscovered;

namespace
{
constexpr char baseGameStoreId[] = "9NFB5MDCWF47";
constexpr char seasonPassStoreId[] = "9P0H6M2Q1QVM";
constexpr char personalizationPackStoreId[] = "9NFR8RK6RT6S";
constexpr long S_OK_ = 0;

// GDK's XPackageDetails (XPackage.h)
struct XPackageDetails
{
	const char *packageIdentifier;
	unsigned long long version;
	int kind;
	const char *displayName;
	const char *description;
	const char *publisher;
	const char *storeId;
	bool installing;
	unsigned index;
	unsigned count;
	bool ageRestricted;
	const char *titleId;
};
static_assert(__builtin_offsetof(XPackageDetails, storeId) == 0x30, "XPackageDetails");
typedef bool XPackageEnumerationCallback(void *context, const XPackageDetails *details);

constexpr int packageKindGame = 0, packageKindContent = 1;

}  // namespace

// Whether the game's folder (where the exe is) has the file; `file` is relative to it.
bool Content_GameHasFile(const wchar_t *file)
{
	wchar_t path[300];
	DWORD n = GetModuleFileNameW(nullptr, path, 260);
	while (n && path[n - 1] != '\\')
		--n;
	if (!n)
		return false;
	do
	{
		if (n >= sizeof(path) / sizeof(*path))
			return false;
		path[n++] = *file;
	} while (*file++);
	const DWORD attributes = GetFileAttributesW(path);
	return attributes != 0xFFFFFFFFu && !(attributes & 0x10);
}

static bool SeasonPassInstalled()
{
	return Content_GameHasFile(L"zone\\all\\seasonpass.ipak");
}

// The game's own callback for one associated product (Store MP 1403508A0; the name is ours)
bool Content_OnStoreProduct(const XStoreProduct *product, void *context);

// Store MP 140788D9C: the game asks for its durable add-ons; the owned ones go straight to its product callback (its
// completion, which would enumerate them, isn't run: there is no Store result to read).
extern "C" long XStoreQueryAssociatedProductsAsync(void *, unsigned, unsigned, void *)
{
	XStoreProduct product = {};
	if (SeasonPassInstalled())
	{
		product.storeId = seasonPassStoreId;
		Content_OnStoreProduct(&product, nullptr);
	}
	product.storeId = personalizationPackStoreId;
	Content_OnStoreProduct(&product, nullptr);
	return S_OK_;
}

// Store MP 14078873C: the installed packages of one kind, to the caller's callback until it returns false.
extern "C" long XPackageEnumeratePackages(int kind, int, void *context, XPackageEnumerationCallback *callback)
{
	XPackageDetails details = {};
	details.kind = kind;
	details.count = 1;
	if (kind == packageKindGame)
	{
		details.packageIdentifier = "38985CA0.CallofDutyBlackOps2PCMS";
		details.storeId = baseGameStoreId;
		callback(context, &details);
	}
	else if (kind == packageKindContent)
	{
		details.packageIdentifier = "38985CA0.CODBO2PCMSSeasonPass";
		details.storeId = seasonPassStoreId;
		if (!SeasonPassInstalled() || callback(context, &details))
		{
			details.packageIdentifier = "38985CA0.CODBO2PCMSPersonalizationPack";
			details.storeId = personalizationPackStoreId;
			callback(context, &details);
		}
		// Content_Init enumerates the game's package, then its content: every package has been reported (B0158)
		s_contentDiscovered = true;
	}
	return S_OK_;
}
#endif
