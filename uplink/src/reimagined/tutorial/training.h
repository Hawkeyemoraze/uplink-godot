// ReImagined (C6-b): the Uplink Training Range, practice servers for the tutorial.
//
// The servers are data (data/story/servers/c6_training.json, built lazily when a chapter that
// needs them starts, so old saves get them too). They belong to a company of their own, which
// is kept out of random missions, the heat table and everything that hits companies:
// nothing done on the range counts for anything.

#ifndef _included_reimagined_training_h
#define _included_reimagined_training_h

#define RI_TRAINING_COMPANY "Uplink Training Range"

inline bool RiIsTrainingCompany ( const char *name )
{
    const char *t = RI_TRAINING_COMPANY;
    if ( !name ) return false;
    while ( *t && *name == *t ) { ++t; ++name; }
    return *t == 0 && *name == 0;
}

class Computer;
bool RiIsTrainingServer ( Computer *computer );         // tutorial_game.cpp

#endif
