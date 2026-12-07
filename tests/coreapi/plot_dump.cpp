// ReImagined (phase 6, story beats in data): makes a new world through uplink_core, runs every
// Revelation plot scene with the bot command "plot run-all <loyalty>" and writes the result to a
// file. tools/ci/plot-parity.sh runs it with the scenes from data and from the C++
// (RI_PLOT_FROM_CODE=1) and compares the two.
//   core_plot_dump <bin dir> <arc|arunmor|none> <out file>       exit 0 = written
#include <cstdio>
#include <cstdlib>
#include <string>

#include "reimagined/coreapi/uplink_core.h"

static void Steps ( int n ) { for ( int i = 0; i < n && !uc_finished (); ++i ) uc_step (); }

int main ( int argc, char **argv )
{
	if ( argc < 4 ) { fprintf ( stderr, "usage: core_plot_dump <bin dir> <arc|arunmor|none> <out file>\n" ); return 2; }
	const char *args [] = { "-graphics_fullscreen" };
	if ( uc_init ( argv [1], 1, args ) != 1 ) return 1;
	Steps ( 10 );
	std::string reply = uc_execute ( "newagent plotdump" );
	if ( reply.find ( "error" ) != std::string::npos ) { printf ( "newagent: %s\n", reply.c_str () ); fflush ( stdout ); std::_Exit ( 1 ); }
	// No frames from here on: game time must not move between the scenes.
	std::string out;
	std::string data = uc_execute ( "plot data" );
	size_t pos = 0;
	while ( pos < data.size () ) {
		size_t nl = data.find ( '\n', pos );
		if ( nl == std::string::npos ) nl = data.size ();
		if ( nl > pos ) out += "plotdata[" + data.substr ( pos, nl - pos ) + "]=1\n";
		pos = nl + 1;
	}
	std::string missions = uc_execute ( "plot missions" );
	pos = 0;
	while ( pos < missions.size () ) {
		size_t nl = missions.find ( '\n', pos );
		if ( nl == std::string::npos ) nl = missions.size ();
		if ( nl > pos ) out += "plotmissiondata[" + missions.substr ( pos, nl - pos ) + "]=1\n";
		pos = nl + 1;
	}
	out += uc_execute ( ( std::string ( "plot run-all " ) + argv [2] ).c_str () );
	FILE *f = fopen ( argv [3], "wb" );
	if ( !f ) std::_Exit ( 1 );
	fwrite ( out.data (), 1, out.size (), f );
	fclose ( f );
	bool ok = out.find ( "run-all=done" ) != std::string::npos;
	printf ( "PLOT DUMP %s (%d bytes)\n", ok ? "WRITTEN" : "FAILED", (int) out.size () );
	fflush ( stdout );
	std::_Exit ( ok ? 0 : 1 );
}
