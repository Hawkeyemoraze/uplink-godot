// ReImagined (A10): see achievements_game.h

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app/globals.h"
#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/achievements/achievements.h"
#include "reimagined/achievements/achievements_game.h"

#include "mmgr.h"

static bool g_loaded = false;

static void AchFileFn ( const RiJson &root, const std::string &source, int, void * )
{
    const RiJson *list = root.Get ( "achievements" );
    if ( !list || !list->IsArray () ) { printf ( "DATA : %s: no \"achievements\" array\n", source.c_str () ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        std::string error;
        if ( !RiAchAddFromJson ( list->items [i], error ) )
            printf ( "DATA : %s line %d: %s (skipped)\n", source.c_str (), list->items [i].line, error.c_str () );
    }
}

void RiAchievementsLoad ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    RiAchClear ();
    RiForEachDataFile ( "data/achievements/", AchFileFn, NULL );
    printf ( "DATA : %d achievements\n", RiAchCount () );
}

void RiAchievementsCheck ( bool force )
{
    static time_t last = 0;
    time_t now = time ( NULL );
    if ( !force && now - last < 5 ) return;
    if ( !game || !game->GetWorld () || !game->GetWorld ()->GetPlayer () ) return;

    RiAchievementsLoad ();

    // time played: count the seconds between checks, but never a long gap (game was not running)
    if ( last != 0 && now - last > 0 && now - last <= 60 ) RiStatAdd ( "a10.seconds_played", (long long) ( now - last ) );
    last = now;

    World *world = game->GetWorld ();
    Player *player = world->GetPlayer ();

    RiStatMax ( "a10.best_uplink_score", player->rating.uplinkscore );
    RiStatMax ( "a10.best_neuromancer_score", player->rating.neuromancerscore );
    RiStatMax ( "a10.best_balance", player->GetBalance () );
    RiStatMax ( "a10.most_systems_hacked", player->score_systemsfucked );
    RiStatMax ( "a10.most_people_hurt", player->score_peoplefucked );
    RiStatMax ( "a10.most_high_security_hacks", player->score_highsecurityhacks );

    std::vector<int> newly;
    if ( RiAchEvaluate ( (unsigned) world->plotgenerator.specialmissionscompleted, newly ) == 0 ) return;

    for ( size_t i = 0; i < newly.size (); ++i ) {
        const RiAchDef *d = RiAchAt ( newly [i] );
        if ( !d ) continue;
        char subject [128], body [384];
        // ReImagined (A10): translatable per achievement id
        std::string title = UT ( ( "reimagined.a10.ach." + d->id + ".title" ).c_str (), d->title.c_str () );
        std::string desc = UT ( ( "reimagined.a10.ach." + d->id + ".desc" ).c_str (), d->description.c_str () );
        UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.a10.unlock_subject", "Achievement unlocked: {1}" ), title.c_str () );
        UtFormat ( body, sizeof ( body ), UT ( "reimagined.a10.unlock_body", "{1}\n\n{2}" ), title.c_str (), desc.c_str () );
        Message *msg = new Message ();
        msg->SetTo ( (char *) "PLAYER" );
        msg->SetFrom ( (char *) "Uplink Corporation" );
        msg->SetSubject ( subject );
        msg->SetBody ( body );
        msg->Send ();
    }
    RiStatsFlush ();
}
