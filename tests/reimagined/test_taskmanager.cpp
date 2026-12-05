// ReImagined (A7): tests for the CPU share model and the Task Manager tier rules.

#include <stdio.h>
#include <math.h>

#include "vanbakel/cpumodel.h"
#include "reimagined/taskmanager/taskmodel.h"

static int failures = 0;

#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)
#define NEAR(a,b) CHECK ( fabs ( (a) - (b) ) < 1e-6 )

static SvbCpuEntry E ( double w, double f = 0.0, double c = 1.0 )
{
    SvbCpuEntry e; e.weight = w; e.floor = f; e.ceiling = c; e.share = 0; e.starved = false; return e;
}

static double Total ( SvbCpuEntry *e, int n ) { double t = 0; for ( int i = 0; i < n; ++i ) t += e [i].share; return t; }

static void TestSolver ()
{
    // Plain weights: split by weight, total 100%
    { SvbCpuEntry e [] = { E(1), E(3) };
      SvbCpuSolve ( e, 2 );
      NEAR ( e[0].share, 0.25 ); NEAR ( e[1].share, 0.75 ); NEAR ( Total ( e, 2 ), 1.0 );
      CHECK ( !e[0].starved && !e[1].starved ); }

    // Zero weights: equal split
    { SvbCpuEntry e [] = { E(0), E(0), E(0), E(0) };
      SvbCpuSolve ( e, 4 );
      for ( int i = 0; i < 4; ++i ) NEAR ( e[i].share, 0.25 ); }

    // Ceiling: capped task keeps its cap, the rest goes to the others
    { SvbCpuEntry e [] = { E(1,0,0.1), E(1), E(1) };
      SvbCpuSolve ( e, 3 );
      NEAR ( e[0].share, 0.1 ); NEAR ( e[1].share, 0.45 ); NEAR ( e[2].share, 0.45 );
      CHECK ( !e[0].starved ); }

    // Floor: a small weight is lifted to its floor
    { SvbCpuEntry e [] = { E(0.01,0.4), E(1) };
      SvbCpuSolve ( e, 2 );
      NEAR ( e[0].share, 0.4 + 0.6 * 0.01 / 1.01 ); NEAR ( Total ( e, 2 ), 1.0 );
      CHECK ( e[0].share >= 0.4 ); }

    // All ceilings below 100%: the rest idles
    { SvbCpuEntry e [] = { E(1,0,0.2), E(1,0,0.3) };
      SvbCpuSolve ( e, 2 );
      NEAR ( e[0].share, 0.2 ); NEAR ( e[1].share, 0.3 ); }

    // Hold: floor == ceiling
    { SvbCpuEntry e [] = { E(1,0.5,0.5), E(1), E(1) };
      SvbCpuSolve ( e, 3 );
      NEAR ( e[0].share, 0.5 ); NEAR ( e[1].share, 0.25 ); NEAR ( e[2].share, 0.25 ); }

    // Over-committed floors are scaled together and everyone short is starved
    { SvbCpuEntry e [] = { E(1,0.8), E(1,0.8), E(1) };
      SvbCpuSolve ( e, 3 );
      NEAR ( e[0].share, 0.5 ); NEAR ( e[1].share, 0.5 ); NEAR ( e[2].share, 0.0 );
      CHECK ( e[0].starved && e[1].starved && e[2].starved ); }

    // Too little CPU is starved, unless the task was capped low on purpose
    { SvbCpuEntry e [] = { E(0.01), E(1,0,0.02) , E(1) };
      SvbCpuSolve ( e, 3 );
      CHECK ( e[0].starved ); CHECK ( !e[1].starved ); CHECK ( !e[2].starved ); }

    // Nonsense in, sane out
    { SvbCpuEntry e [] = { E(-5,-1,-1), E(1e300,2,7) };
      SvbCpuSolve ( e, 2 );
      for ( int i = 0; i < 2; ++i ) CHECK ( e[i].share >= 0.0 && e[i].share <= 1.0 );
      CHECK ( Total ( e, 2 ) <= 1.0 + 1e-9 ); }
    SvbCpuSolve ( 0, 3 ); SvbCpuSolve ( 0, 0 );

    // Many tasks never exceed 100% and never crash
    { SvbCpuEntry e [300];
      for ( int i = 0; i < 300; ++i ) e [i] = E ( i + 1 );
      SvbCpuSolve ( e, 300 );
      CHECK ( Total ( e, 300 ) <= 1.0 + 1e-9 ); }
}

static void TestTiers ()
{
    CHECK ( RiTaskTierInfo ( 0 ).maxtasks == 8 );
    CHECK ( RiTaskTierInfo ( 3 ).maxtasks == 16 );
    CHECK ( RiTaskTierInfo ( 99 ).maxtasks == 16 );
    CHECK ( RiTaskTierInfo ( -4 ).maxtasks == 8 );
    CHECK ( !RiTaskTierInfo ( 0 ).limitcontrols );
    CHECK ( RiTaskTierInfo ( 1 ).limitcontrols );

    CHECK ( RiTaskMaxCopies ( "IP_Lookup", 3 ) == 1 );
    CHECK ( RiTaskMaxCopies ( "Password_Breaker", 0 ) == 2 );
    CHECK ( RiTaskMaxCopies ( "Password_Breaker", 2 ) == 4 );
    CHECK ( RiTaskMaxCopies ( "File_Copier", 0 ) == 3 );
    CHECK ( RiTaskMaxCopies ( "Some_Mod_Tool", 1 ) == 4 );

    CHECK ( RiTaskCanStart ( "File_Copier", 0, 0, 0 ) == 0 );
    CHECK ( RiTaskCanStart ( "File_Copier", 0, 8, 0 ) == 1 );
    CHECK ( RiTaskCanStart ( "File_Copier", 1, 8, 0 ) == 0 );
    CHECK ( RiTaskCanStart ( "Password_Breaker", 0, 3, 2 ) == 2 );
    CHECK ( RiTaskCanStart ( "Password_Breaker", 1, 3, 2 ) == 0 );
    CHECK ( RiTaskCanStart ( "IP_Lookup", 3, 3, 1 ) == 2 );
    CHECK ( RiTaskCanStart ( "Revelation", 0, 20, 5 ) == 0 );            // story tools are never refused
}

int main ()
{
    TestSolver ();
    TestTiers ();
    if ( failures ) { printf ( "%d failure(s)\n", failures ); return 1; }
    printf ( "ri_a7_tests: all passed\n" );
    return 0;
}
