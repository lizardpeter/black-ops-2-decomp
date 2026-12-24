#pragma once
// enhanced/server_mp/sv_main_mp.cpp (P0060)
int SV_SnapshotRate();  // sv_snapshotRate, 20 before it is registered

// enhanced/client/snapshot_backup.cpp (P0171), at startup: room for 128 snapshots in the client
void CL_KeepMoreSnapshots();
