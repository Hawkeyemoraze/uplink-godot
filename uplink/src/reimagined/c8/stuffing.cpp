// ReImagined (C8): user DB placement and the credential stuffing rules, game side. See stuffing.h.

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/c8/stuffing.h"
#include "reimagined/c8/exchange.h"
#include "game/data/data.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/taskmanager/securitylog.h"
#include "reimagined/taskmanager/softwarerules.h"

#include "mmgr.h"

namespace {

struct State
{
    State () : enabled ( false ), salt ( 0 ) {}
    bool enabled;                           // profile made by a C8 build: place user DBs
    unsigned int salt;
    std::set<std::string> visited;          // computers already considered for placement
    std::map<std::string, long long> lockout;   // ip -> game hour the stuffer may try again
};

State g;

bool Excluded ( const char *company )
{
    return !company || !company [0] || strcmp ( company, "Uplink" ) == 0 || strcmp ( company, "Player" ) == 0 ||
           strcmp ( company, "Government" ) == 0;
}

bool HasUserDb ( DataBank &db, const char *company )
{
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( d && RiUserDbMatches ( d->title, company ) ) return true;
    }
    return false;
}

} // namespace

unsigned RiC8Salt () { return g.salt; }

void RiC8OnNewGame ()
{
    g = State ();
    g.enabled = true;
    for ( int i = 0; i < 4; ++i ) g.salt = ( g.salt << 8 ) | (unsigned int) NumberGenerator::RandomNumber ( 256 );
    if ( !g.salt ) g.salt = 0xC8C8u;
}

int RiC8PlaceOn ( Computer *comp, bool force )
{
    if ( !comp || ( !force && !g.enabled ) ) return 0;
    if ( Excluded ( comp->companyname ) ) return 0;
    if ( comp->TYPE != COMPUTER_TYPE_INTERNALSERVICESMACHINE && comp->TYPE != COMPUTER_TYPE_CENTRALMAINFRAME ) return 0;
    if ( !force && g.visited.count ( comp->ip.str () ) ) return 0;
    g.visited.insert ( comp->ip.str () );

    const RiC8Tuning &t = RiC8GetTuning ();
    int placed = 0;

    // A found zero-day on a mainframe: sell it on the Exchange or use it.
    unsigned int hx = RiC8Hash ( g.salt, comp->ip, comp->companyname, 0x0Du );
    if ( comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME && (int) ( hx % 100 ) < t.exploitChance ) {
        int kind = (int) ( ( hx / 100 ) % RI_EXPLOIT_KINDS );
        int level = RiC8MaxSecurityLevel ( comp );
        if ( level < 1 ) level = 1;
        if ( level > RI_EXPLOIT_MAXLEVEL ) level = RI_EXPLOIT_MAXLEVEL;
        Data *x = new Data ();
        x->SetTitle ( (char *) RiExploitProgram ( kind ) );
        x->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, (float) level, SOFTWARETYPE_CRACKERS );
        if ( comp->databank.PutData ( x ) ) { ++placed; printf ( "C8: placed %s v%d on %s\n", RiExploitProgram ( kind ), level, comp->name.c_str () ); }
        else delete x;
    }

    unsigned int h = RiC8Hash ( g.salt, comp->ip, comp->companyname, 0xDBu );
    int chance = comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ? t.dbChanceMainframe : t.dbChanceInternal;
    if ( !force && (int) ( h % 100 ) >= chance ) return placed;
    if ( HasUserDb ( comp->databank, comp->companyname ) ) return placed;

    std::string title = RiUserDbTitle ( comp->companyname, SIZE_DATA_TITLE );
    int span = t.dbSizeMax - t.dbSizeMin + 1;
    int size = t.dbSizeMin + (int) ( ( h / 100 ) % (unsigned) ( span > 0 ? span : 1 ) );
    int encrypted = 0;
    if ( (int) ( ( h / 1000 ) % 100 ) < t.dbEncryptChance ) {
        encrypted = RiC8MaxSecurityLevel ( comp );
        if ( encrypted < 1 ) encrypted = 1;
    }

    Data *d = new Data ();
    d->SetTitle ( (char *) title.c_str () );
    d->SetDetails ( DATATYPE_DATA, size, encrypted, 0 );
    if ( !comp->databank.PutData ( d ) ) { delete d; return placed; }
    printf ( "C8: placed \"%s\" (%d GQ%s) on %s\n", title.c_str (), size, encrypted ? ", encrypted" : "", comp->name.c_str () );
    return placed + 1;
}

void RiC8OnPlayerConnect ( Computer *comp )
{
    if ( comp && comp == RiExchangeComputer () ) RiExchangeInstall ();
    RiC8PlaceOn ( comp, false );
}

int RiC8MaxSecurityLevel ( Computer *comp )
{
    int best = 0;
    if ( !comp ) return 0;
    for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
        SecuritySystem *s = comp->security.GetSystem ( i );
        if ( s && s->level > best ) best = s->level;
    }
    return best;
}

RiStuffPool RiC8StuffPool ( Computer *comp )
{
    RiStuffPool pool = { false, 0, 0 };
    if ( !comp || !RiC8GameUp () ) return pool;
    Player *player = game->GetWorld ()->GetPlayer ();

    std::set<std::string> others;
    DataBank &db = player->gateway.databank;
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        std::string company;
        if ( !d || d->TYPE != DATATYPE_DATA || d->encrypted > 0 || !RiUserDbCompany ( d->title, company ) ) continue;
        if ( RiUserDbMatches ( d->title, comp->companyname ) ) pool.sameCompanyDb = true;
        else others.insert ( company );
    }
    pool.otherDbs = (int) others.size ();

    DArray<char *> *ips = player->codes.ConvertIndexToDArray ();
    for ( int i = 0; ips && i < ips->Size (); ++i ) {
        if ( !ips->ValidIndex ( i ) ) continue;
        char *ip = ips->GetData ( i );
        if ( !ip || strcmp ( ip, comp->ip ) == 0 ) continue;
        VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
        Computer *other = vl ? vl->GetComputer () : NULL;
        if ( other && strcmp ( other->companyname, comp->companyname ) == 0 ) ++pool.codesSameCompany;
    }
    delete ips;
    return pool;
}

bool RiC8StuffLockedOut ( const char *ip )
{
    std::map<std::string, long long>::iterator it = g.lockout.find ( ip ? ip : "" );
    if ( it == g.lockout.end () ) return false;
    if ( it->second <= RiC8HourNow () ) { g.lockout.erase ( it ); return false; }
    return true;
}

void RiC8StuffLockOut ( const char *ip )
{
    if ( ip ) g.lockout [ip] = RiC8HourNow () + RiC8GetTuning ().stuffLockoutHours;
}

bool RiC8StuffAttempt ( Computer *comp, int version )
{
    if ( !comp ) return false;
    RiStuffPool pool = RiC8StuffPool ( comp );
    double chance = RiStuffChance ( RiC8GetTuning (), pool, version, RiC8MaxSecurityLevel ( comp ), RiDiff ( "c8_stuff_chance" ) );
    double roll = RiStuffRoll ( g.salt, comp->ip, RiC8DayNow (), pool );
    bool in = roll < chance;
    printf ( "C8: stuffing %s: chance %.2f roll %.2f -> %s\n", comp->ip.c_str (), chance, roll, in ? "in" : "refused" );
    if ( in ) RiStatAdd ( "c8.stuff_success" );
    else {
        RiStatAdd ( "c8.stuff_fail" );
        RiLeaveSuspiciousLog ( comp, RI_LOGKIND_STUFFING );
        RiC8StuffLockOut ( comp->ip );
    }
    return in;
}

// ---- save block "C8.stuff" v1 ---------------------------------------------------------------

static void Stuff_Save ( FILE *f )
{
    RiWriteInt ( f, g.enabled ? 1 : 0 );
    RiWriteInt ( f, (int32_t) g.salt );
    RiWriteInt ( f, (int) g.visited.size () );
    for ( std::set<std::string>::const_iterator it = g.visited.begin (); it != g.visited.end (); ++it ) RiWriteStr ( f, *it );
    RiWriteInt ( f, (int) g.lockout.size () );
    for ( std::map<std::string, long long>::const_iterator it = g.lockout.begin (); it != g.lockout.end (); ++it ) {
        RiWriteStr ( f, it->first );
        RiWriteI64 ( f, it->second );
    }
}

static bool Stuff_Load ( FILE *f, int )
{
    State s;
    int32_t enabled, salt, n;
    if ( !RiReadInt ( f, enabled ) || !RiReadInt ( f, salt ) || !RiReadCount ( f, n, 100000 ) ) return false;
    s.enabled = enabled != 0;
    s.salt = (unsigned int) salt;
    for ( int i = 0; i < n; ++i ) {
        std::string ip;
        if ( !RiReadStr ( f, ip, 64 ) ) return false;
        s.visited.insert ( ip );
    }
    if ( !RiReadCount ( f, n, 100000 ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        std::string ip;
        int64_t hour;
        if ( !RiReadStr ( f, ip, 64 ) || !RiReadI64 ( f, hour ) ) return false;
        s.lockout [ip] = hour;
    }
    g = s;
    return true;
}

static void Stuff_Reset ()
{
    g = State ();       // saves from before C8 have no block: no placement on their computers
}

static RiSaveExtRegistrar g_stuffReg ( "C8.stuff", 1, Stuff_Save, Stuff_Load, Stuff_Reset, NULL );
