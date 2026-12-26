// Use the executable's item group and attachment name tables. Exercise both inline literal
// string pushes and calls to Scr_AddString, distinguishing missing and empty strings.
#include "game_mp_script_probe.h"
#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "xanim/xmodel_store.h"

void Scr_GetWeaponStowedModel();
void Scr_GetWeaponModel();
void GScr_GetRefFromItemIndex();
void GScr_GetItemGroupFromItemIndex();
void GScr_GetItemAttachment();
void GScr_GetDefaultClassSlot();

static void (*const methods[])() = {
	Scr_GetWeaponStowedModel,
	Scr_GetWeaponModel,
	GScr_GetRefFromItemIndex,
	GScr_GetItemGroupFromItemIndex,
	GScr_GetItemAttachment,
	GScr_GetDefaultClassSlot,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
unlockableItemsData s_unlockableItems;
const char *s_itemGroupNames[ITEMGROUP_COUNT];
static const char *attachments[ATTACHMENT_TYPE_COUNT];
static WeaponVariantDef variant;
static WeaponDef def;
static Weapon weapon;
static XModel first, second, last;
static XModel *models[256];
static ScriptContext active;
static char strings[80];
static const void *lookupAddress;
static const char *columnValue;

struct Trace
{
	int resolved;
	int slot;
	int index;
	int column;
	char name[80];
	ScriptResult vm;
};
static Trace trace;
Weapon G_GetWeaponForName_Internal(const char *) { return weapon; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	trace.resolved += name == strings + 28 && lookup == G_GetWeaponForName_Internal ? 1 : -1;
	return weapon;
}
const char *BG_GetAttachmentName(int index)
{
	return index == ATTACHMENT_INVALID ? nullptr : attachments[index];
}
const char *BG_UnlockablesGetColStringForItemIndex(int index, int column)
{
	trace.index = index;
	trace.column = column;
	return columnValue;
}
int BG_UnlockablesGetDefaultClassSlotIndexFromName(const char *name, const char *slot)
{
	trace.slot = name == strings + 28 && slot == strings + 52 ? 1 : -1;
	return 17;
}
static unsigned InternName(const char *value, unsigned user, unsigned size)
{
	if (user || (value && strlen(value) + 1 != size))
		__builtin_trap();
	snprintf(trace.name, sizeof(trace.name), "%s", value ? value : "<null>");
	return 0x4352;
}
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	Scr_ClearOutParams(inst);
	auto &vm = active.vm[inst];
	++vm.inparamcount;
	++vm.top;
	vm.top->type = VAR_STRING;
	vm.top->u.stringValue = InternName(value, 0, value ? strlen(value) + 1 : 0);
}
extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		trace.resolved += 8;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS const char *Column(int index, int column) { return BG_UnlockablesGetColStringForItemIndex(index, column); }
extern "C" MS int DefaultSlot(const char *name, const char *slot) { return BG_UnlockablesGetDefaultClassSlotIndexFromName(name, slot); }
extern "C" MS void Add(scriptInstance_t inst, const char *value) { Scr_AddString(inst, value); }
extern "C" MS unsigned Intern(const char *value, unsigned user, unsigned size) { return InternName(value, user, size); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_mp");
	strcpy(strings + 52, "primary");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	lookupAddress = image + offsets[5];
	variant.weapDef = &def;
	def.worldModel = models;
	first.name = "normal";
	second.name = "stowed";
	last.name = "last";
	models[255] = &last;
	for (auto &item : bg_weaponVariantDefs)
		item = &variant;
	memcpy(image + offsets[6], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	auto &items = *reinterpret_cast<unlockableItemsData *>(image + offsets[7]);
	memcpy(s_itemGroupNames, image + offsets[8], sizeof(s_itemGroupNames));
	memcpy(attachments, image + offsets[9], sizeof(attachments));
	const int indices[] = {-1, 0, 1, 119, 255, 256};
	const int slots[] = {-1, 0, 1, 2, 3, 4, 30, 255, 256};
	const int classes[] = {1, 5, 11, 12};
	for (int seed = 0; seed < 400; ++seed)
	{
		weapon.weaponData = seed % 7 == 0 ? 0 : seed % 7 == 1 ? 0x100 : 21;
		def.weapClass = static_cast<weapClass_t>(classes[seed % 4]);
		models[0] = seed & 4 ? &first : nullptr;
		models[1] = seed & 8 ? &second : nullptr;
		int index = indices[seed % 6];
		if (index >= 0 && index < 256)
		{
			itemInfo_t &item = s_unlockableItems.itemTable[index];
			item.group = static_cast<itemGroup_t>(seed % 22 - 1);
			item.isValid = seed % 5 != 0;
			item.numAttachments[0] = 4;
			item.attachments[1] = 2;
			item.attachments[2] = 29;
			item.attachments[3] = ATTACHMENT_INVALID;
			items.itemTable[index] = item;
		}
		columnValue = seed % 3 == 0 ? nullptr : seed % 3 == 1 ? "" : "item_mp";
		args.count = seed % 7 < 5 ? 2 : 3;
		args.strings[0] = 1;
		args.strings[1] = 2;
		args.integers[0] = index;
		args.integers[1] = slots[(seed / 6) % 9];
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			active = binary;
			RunScript(active, methods[i], image + rvas[i]);
			trace.vm = result;
			Trace expected = trace;
			trace = {};
			active = source;
			RunScript(active, methods[i], nullptr);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
