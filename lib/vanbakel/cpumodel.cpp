// ReImagined (A7): CPU share model, see cpumodel.h

#include "cpumodel.h"

static double Clamp01 ( double v )
{
	if ( !( v > 0.0 ) ) return 0.0;				// also catches NaN
	if ( v > 1.0 ) return 1.0;
	return v;
}

void SvbCpuSolve ( SvbCpuEntry *entries, int n )
{

	if ( !entries || n <= 0 ) return;

	const double eps = 1e-9;

	// Sanitise the limits

	double floortotal = 0.0;

	for ( int i = 0; i < n; ++i ) {

		SvbCpuEntry &e = entries [i];
		e.weight  = ( e.weight > 0.0 ) ? e.weight : 0.0;
		e.floor   = Clamp01 ( e.floor );
		e.ceiling = Clamp01 ( e.ceiling );
		if ( e.ceiling < e.floor ) e.ceiling = e.floor;
		e.share   = 0.0;
		e.starved = false;
		floortotal += e.floor;

	}

	// Floors come first. Over-committed floors are scaled down together.

	double scale = ( floortotal > 1.0 ) ? 1.0 / floortotal : 1.0;

	for ( int i = 0; i < n; ++i ) {

		SvbCpuEntry &e = entries [i];
		e.share = e.floor * scale;
		if ( e.share + eps < e.floor ) e.starved = true;

	}

	// Share out the rest by weight, never past a ceiling

	double remaining = 1.0 - ( floortotal * scale );
	bool   capped [256];
	bool   usecapped = ( n <= 256 );
	bool  *done = usecapped ? capped : 0;

	if ( !done ) {
		// Absurd task count: skip the water-fill, give everyone an equal share
		for ( int i = 0; i < n; ++i ) entries [i].share = 1.0 / n;
		for ( int i = 0; i < n; ++i ) entries [i].starved = ( entries [i].share < SVB_STARVE_SHARE && entries [i].share + eps < entries [i].ceiling );
		return;
	}

	for ( int i = 0; i < n; ++i ) done [i] = ( entries [i].share + eps >= entries [i].ceiling );

	while ( remaining > eps ) {

		double wsum = 0.0;
		int    open = 0;

		for ( int i = 0; i < n; ++i )
			if ( !done [i] ) { wsum += entries [i].weight; ++open; }

		if ( open == 0 ) break;						// everything is capped: the rest idles

		bool anycapped = false;
		double given = 0.0;

		for ( int i = 0; i < n; ++i ) {

			if ( done [i] ) continue;

			SvbCpuEntry &e = entries [i];
			double part = ( wsum > eps ) ? remaining * e.weight / wsum : remaining / open;
			double room = e.ceiling - e.share;

			if ( part >= room - eps ) {
				part = room;
				done [i] = true;
				anycapped = true;
			}

			e.share += part;
			given   += part;

		}

		remaining -= given;
		if ( !anycapped ) break;					// nobody hit a ceiling: all of it was handed out

	}

	for ( int i = 0; i < n; ++i )
		if ( entries [i].share < SVB_STARVE_SHARE && entries [i].share + eps < entries [i].ceiling )
			entries [i].starved = true;			// a task capped low on purpose is not starved

}
