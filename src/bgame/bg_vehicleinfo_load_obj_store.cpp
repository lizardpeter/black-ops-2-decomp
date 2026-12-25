// bgame/bg_vehicleinfo_load_obj.cpp (CoDMPServer_PC: bg_vehicleinfo_load_obj.obj), Store builds.
#ifdef T6_STORE

#include "bgame/bg_vehicle_store.h"
#include "database/db_registry.h"

unsigned int SND_FindAliasId(const char *name);
int Key_StringToKeynum(LocalClientNum_t localClientNum, const char *str, bool translate);
GraphFloat *GraphFloat_Load(const char *filename);

static unsigned int FindSound(const char *name)  // name made up
{
	return name && *name ? SND_FindAliasId(name) : 0;
}

// 00962DE0  bg_vehicleinfo_load_obj.cpp:216 (140644280): turns the names a vehicle's file gives into what they name.
// The Store no longer asks for the primary client: Key_StringToKeynum doesn't look at it.
void VehicleDef_PostLoadFixUp(VehicleDef *vehicleDef)
{
	for (int i = 0; i < 2; ++i)
		vehicleDef->sndIndices[i] = FindSound(vehicleDef->sndNames[i]);

	VehicleButton *const buttons[] = {
		&vehicleDef->gasButton, &vehicleDef->reverseBrakeButton, &vehicleDef->handBrakeButton,
		&vehicleDef->attackButton, &vehicleDef->attackSecondaryButton, &vehicleDef->moveUpButton,
		&vehicleDef->moveDownButton, &vehicleDef->switchSeatButton, &vehicleDef->boostButton,
	};
	for (VehicleButton *button : buttons)
		button->keynum = Key_StringToKeynum(LOCAL_CLIENT_0, button->name, false);

	if (vehicleDef->steerGraphName && *vehicleDef->steerGraphName)
		vehicleDef->steerGraph = GraphFloat_Load(va("vehicle/%s", vehicleDef->steerGraphName));
	if (vehicleDef->accelGraphName && *vehicleDef->accelGraphName)
		vehicleDef->accelGraph = GraphFloat_Load(va("vehicle/%s", vehicleDef->accelGraphName));

	for (VehicleDriveBySound &sound : vehicleDef->driveBySounds)
		sound.alias = FindSound(sound.name);
	for (int i = 0; i < 5; ++i)
	{
		vehicleDef->engineOnload[i].alias = FindSound(vehicleDef->engineOnload[i].name);
		vehicleDef->engineOffload[i].alias = FindSound(vehicleDef->engineOffload[i].name);
	}
}

// 00962DB0  bg_vehicleinfo_load_obj.cpp:211 (140644260), with VehicleDef_Register_FastFile
VehicleDef *VehicleDef_Register(const char *name)
{
	return static_cast<VehicleDef *>(DB_FindXAssetHeader(ASSET_TYPE_VEHICLEDEF, name, true, -1).data);
}
#endif
