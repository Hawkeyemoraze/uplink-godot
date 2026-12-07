// ReImagined (phase 2): makes a new world through uplink_core and writes the bot command
// "world describe-fixed" to a file. tools/ci/vanilla-parity.sh runs it with the vanilla servers
// from data and from the C++ generators (RI_VANILLA_FROM_CODE=1) and compares the two.
//   core_world_dump <bin dir> <out file>       exit 0 = written
//   core_world_dump <bin dir> <out file> "<bot command>[;<bot command>...]"
//       writes the replies of these commands instead (tools/ci/missiontext-parity.sh: "mission text-parity")
#include <cstdio>
#include <cstdlib>
#include <string>

#include "reimagined/coreapi/uplink_core.h"

static void Steps ( int n ) { for ( int i = 0; i < n && !uc_finished (); ++i ) uc_step (); }

int main ( int argc, char **argv )
{
	if ( argc < 3 ) { fprintf ( stderr, "usage: core_world_dump <bin dir> <out file> [\"<bot command>[;...]\"]\n" ); return 2; }
	const char *args [] = { "-graphics_fullscreen" };
	if ( uc_init ( argv [1], 1, args ) != 1 ) return 1;
	Steps ( 10 );
	std::string reply = uc_execute ( "newagent worlddump" );
	if ( reply.find ( "error" ) != std::string::npos ) { printf ( "newagent: %s\n", reply.c_str () ); fflush ( stdout ); std::_Exit ( 1 ); }
	Steps ( 5 );
	std::string desc;
	if ( argc > 3 ) {
		std::string cmds = argv [3];
		size_t at = 0;
		while ( at <= cmds.size () ) {
			size_t end = cmds.find ( ';', at );
			if ( end == std::string::npos ) end = cmds.size ();
			std::string cmd = cmds.substr ( at, end - at );
			if ( !cmd.empty () ) desc += uc_execute ( cmd.c_str () );
			at = end + 1;
		}
		FILE *f = fopen ( argv [2], "wb" );
		if ( !f ) std::_Exit ( 1 );
		fwrite ( desc.data (), 1, desc.size (), f );
		fclose ( f );
		printf ( "COMMANDS WRITTEN (%d bytes)\n", (int) desc.size () );
		fflush ( stdout );
		std::_Exit ( desc.empty () ? 1 : 0 );
	}
	desc = uc_execute ( "world describe-fixed" );
	desc += uc_execute ( "world vanilla" );
	FILE *f = fopen ( argv [2], "wb" );
	if ( !f ) std::_Exit ( 1 );
	fwrite ( desc.data (), 1, desc.size (), f );
	fclose ( f );
	bool ok = desc.find ( "error" ) != 0 && desc.find ( "computer[" ) != std::string::npos;
	printf ( "WORLD DUMP %s (%d bytes)\n", ok ? "WRITTEN" : "FAILED", (int) desc.size () );
	fflush ( stdout );
	std::_Exit ( ok ? 0 : 1 );
}
