// ReImagined (D2-a): accessors for the data-driven tables.
//
// Deliberately free of standard-library includes: game/data/data.h includes
// this from almost every file of the original code. Everything else about
// loading lives in gamedata.h.

#ifndef _included_reimagined_gametables_h
#define _included_reimagined_gametables_h

struct ComputerUpgrade;
struct PhysicalGatewayLocation;

int                            RiGameDataSoftwareCount ();
const ComputerUpgrade         *RiGameDataSoftware ();
int                            RiGameDataHardwareCount ();
const ComputerUpgrade         *RiGameDataHardware ();
int                            RiGameDataGatewayLocationCount ();
const PhysicalGatewayLocation *RiGameDataGatewayLocations ();
const PhysicalGatewayLocation *RiGameDataGatewayLocationsDefcon ();

#endif
