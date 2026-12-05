// ReImagined (C8): shared game-side helpers, see c8_game.h.

#include <stdio.h>
#include <string.h>

#include "game/game.h"

#include "world/world.h"
#include "world/date.h"
#include "world/player.h"
#include "world/message.h"
#include "world/computer/databank.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"

#include "mmgr.h"

static RiC8Tuning g_tuning;
static bool       g_loaded = false;

static void DataFileFn ( const RiJson &root, const std::string &source, int, void * )
{
    std::vector<std::string> warnings;
    RiC8TuningMerge ( root, source, g_tuning, warnings );
    for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "DATA : %s\n", warnings [i].c_str () );
}

void RiC8ReloadTuning ()
{
    RiC8TuningDefaults ( g_tuning );
    RiForEachDataFile ( "data/c8/", DataFileFn, NULL );
    g_loaded = true;
}

const RiC8Tuning &RiC8GetTuning ()
{
    if ( !g_loaded ) RiC8ReloadTuning ();
    return g_tuning;
}

bool RiC8GameUp ()
{
    return game && game->IsRunning () && game->GetWorld () && game->GetWorld ()->GetPlayer ();
}

long long RiC8HourNow ()
{
    if ( !game || !game->GetWorld () ) return 0;
    Date &d = game->GetWorld ()->date;
    long long days = ( (long long) d.GetYear () * 12 + ( d.GetMonth () - 1 ) ) * 30 + ( d.GetDay () - 1 );
    return days * 24 + d.GetHour ();
}

long long RiC8DayNow ()
{
    return RiC8HourNow () / 24;
}

float RiC8InstalledVersion ( const char *program )
{
    if ( !RiC8GameUp () || !program ) return 0;
    DataBank *db = &( game->GetWorld ()->GetPlayer ()->gateway.databank );
    float best = 0;
    for ( int i = 0; i < db->GetDataSize (); ++i ) {
        Data *d = db->GetDataFile ( i );
        if ( d && d->TYPE == DATATYPE_PROGRAM && strcmp ( d->title, program ) == 0 && d->version > best ) best = d->version;
    }
    return best;
}

long long RiC8PlayerBalance ()
{
    if ( !RiC8GameUp () ) return 0;
    return game->GetWorld ()->GetPlayer ()->GetBalance ();
}

void RiC8SendMail ( const char *from, const std::string &subject, const std::string &body )
{
    Message *msg = new Message ();
    msg->SetTo ( (char *) "PLAYER" );
    msg->SetFrom ( (char *) from );
    msg->SetSubject ( (char *) subject.c_str () );
    msg->SetBody ( (char *) body.c_str () );
    msg->Send ();
}
