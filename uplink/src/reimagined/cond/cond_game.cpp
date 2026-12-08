// ReImagined (F-COND): RiCondWorld for the real game. See cond_game.h.

#include "stdafx.h"

#include <map>
#include <string>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/taskmanager.h"

#include "vanbakel.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/cond/cond.h"
#include "reimagined/cond/cond_game.h"
#include "reimagined/world/worldstate.h"
#include "reimagined/stats/agentstats.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/story/story.h"

#include "mmgr.h"

namespace {

int (*g_heat) ( const char * ) = 0;
int (*g_difficulty) () = 0;

std::map<std::string, int> &ScreenNames ()
{
    static std::map<std::string, int> names;
    if ( names.empty () ) {
        names ["hardware"] = SCREEN_HW;       names ["map"] = SCREEN_MAP;         names ["memory"] = SCREEN_MEMORY;
        names ["status"] = SCREEN_STATUS;     names ["email"] = SCREEN_EMAIL;     names ["finance"] = SCREEN_FINANCE;
        names ["mission"] = SCREEN_MISSION;   names ["sendmail"] = SCREEN_SENDMAIL; names ["analyser"] = SCREEN_ANALYSER;
        names ["gateway"] = SCREEN_GATEWAY;   names ["irc"] = SCREEN_IRC;         names ["lan"] = SCREEN_LAN;
    }
    return names;
}

char *Ch ( const std::string &s ) { return (char *) s.c_str (); }

World  *TheWorld ()  { return game ? game->GetWorld () : NULL; }
Player *ThePlayer () { return TheWorld () && TheWorld ()->people.LookupTree ( "PLAYER" ) ? TheWorld ()->GetPlayer () : NULL; }

bool TitleMatches ( const char *title, const std::string &want, bool prefix )
{
    return prefix ? strncmp ( title, want.c_str (), want.size () ) == 0 : want == title;
}

bool BankHas ( DataBank &bank, const std::string &title, bool prefix )
{
    for ( int i = 0; i < bank.GetDataSize (); ++i ) {
        Data *d = bank.GetDataFile ( i );
        if ( d && TitleMatches ( d->title, title, prefix ) ) return true;
    }
    return false;
}

struct GameWorld : RiCondWorld
{
    int       Flag ( const std::string &n )      { return RiStoryFlagValue ( n.c_str () ); }
    long long Stat ( const std::string &k )      { return RiStatGet ( k.c_str () ); }
    long long AgentStat ( const std::string &k ) { return RiAgentStatGet ( k.c_str () ); }

    bool ConnectedTo ( const std::string &server )
    {
        Player *p = ThePlayer ();
        Computer *c = RiCondFindComputer ( server );
        if ( !p || !c || !p->IsConnected () ) return false;
        char *target = p->GetConnection ()->GetTarget ();
        return target && strcmp ( target, c->ip ) == 0;
    }

    bool RouteThrough ( const std::string &server )
    {
        Player *p = ThePlayer ();
        Computer *c = RiCondFindComputer ( server );
        if ( !p || !c ) return false;
        LList <char *> &route = p->GetConnection ()->vlocations;
        for ( int i = 1; i < route.Size () - 1; ++i )                  // bounce nodes only
            if ( route.GetData ( i ) && strcmp ( route.GetData ( i ), c->ip ) == 0 ) return true;
        return false;
    }

    // A login typed by hand gives the player no access code, so also count the computer the player is logged in
    // to right now (remote security level below 10 = guest), and remember it for this agent: the story checks every
    // few seconds, the player may log out before the other half of a contract is done (playtest s2 #18).
    std::map <std::string, int> manuallogins;          // handle + ip -> best level seen this run

    int AccountLevel ( const std::string &server )
    {
        Player *p = ThePlayer ();
        Computer *c = RiCondFindComputer ( server );
        if ( !p || !c ) return -1;
        int level = p->HasAccount ( c->ip );
        std::string key = std::string ( p->handle ) + "|" + c->ip;
        if ( game && game->IsRunning () && p->IsConnected () && strcmp ( p->GetRemoteHost ()->ip, c->ip ) == 0 ) {
            int now = game->GetInterface ()->GetRemoteInterface ()->security_level;
            if ( now < 10 ) {
                std::map <std::string, int>::iterator it = manuallogins.find ( key );
                if ( it == manuallogins.end () || now < it->second ) manuallogins [key] = now;
            }
        }
        std::map <std::string, int>::iterator it = manuallogins.find ( key );
        if ( it != manuallogins.end () && ( level < 0 || it->second < level ) ) level = it->second;
        return level;
    }

    bool FileOn ( const std::string &server, const std::string &title, bool prefix )
    {
        Computer *c = RiCondFindComputer ( server );
        return c && BankHas ( c->databank, title, prefix );
    }

    bool FileOnGateway ( const std::string &title, bool prefix )
    {
        Player *p = ThePlayer ();
        return p && BankHas ( p->gateway.databank, title, prefix );
    }

    bool LogOn ( const std::string &server, const std::string &fromip, const std::string &contains )
    {
        Computer *c = RiCondFindComputer ( server );
        if ( !c ) return false;
        for ( int i = 0; i < c->logbank.logs.Size (); ++i ) {
            if ( !c->logbank.logs.ValidIndex ( i ) ) continue;
            AccessLog *al = c->logbank.logs.GetData ( i );
            if ( !al || al->TYPE == LOG_TYPE_DELETED ) continue;
            if ( fromip == "player" ) { if ( strcmp ( al->fromname, "PLAYER" ) != 0 ) continue; }
            else if ( !fromip.empty () && fromip != al->fromip.str () ) continue;
            if ( contains.empty () ) return true;
            if ( ( al->data1 && strstr ( al->data1, contains.c_str () ) ) || ( al->data2 && strstr ( al->data2, contains.c_str () ) ) ||
                 ( al->data3 && strstr ( al->data3, contains.c_str () ) ) ) return true;
            char *desc = al->GetDescription ();
            bool found = desc && strstr ( desc, contains.c_str () );
            delete [] desc;
            if ( found ) return true;
        }
        return false;
    }

    bool RecordField ( const std::string &server, const std::string &name, const std::string &field, std::string &out )
    {
        Computer *c = RiCondFindComputer ( server );
        Record *rec = RiCondFindRecord ( c, name );
        char *value = rec ? rec->GetField ( Ch ( field ) ) : NULL;
        if ( !value ) return false;
        out = value;
        return true;
    }

    int PersonStatus ( const std::string &name )
    {
        Person *p = TheWorld () ? TheWorld ()->GetPerson ( Ch ( name ) ) : NULL;
        if ( !p ) return -1;
        int s = p->GetStatus ();
        return ( s & PERSON_STATUS_DEAD ) ? 2 : ( s & PERSON_STATUS_INJAIL ) ? 1 : 0;
    }

    long long Money ()        { Player *p = ThePlayer (); return p ? p->GetBalance () : 0; }
    int UplinkRating ()       { Player *p = ThePlayer (); return p ? p->rating.uplinkrating : 0; }
    int NeuromancerRating ()  { Player *p = ThePlayer (); return p ? p->rating.neuromancerrating : 0; }

    int UplinkRatingByName ( const std::string &name )
    {
        for ( int i = 0; i < NUM_UPLINKRATINGS; ++i ) if ( name == UPLINKRATING [i].name ) return i;
        return -1;
    }

    double SoftwareVersion ( const std::string &name )
    {
        Player *p = ThePlayer ();
        if ( !p ) return -1.0;
        double best = -1.0;
        DataBank &bank = p->gateway.databank;
        for ( int i = 0; i < bank.GetDataSize (); ++i ) {
            Data *d = bank.GetDataFile ( i );
            if ( d && d->TYPE == DATATYPE_PROGRAM && name == d->title.str () && d->version > best ) best = d->version;
        }
        return best;
    }

    bool HardwareInstalled ( const std::string &name ) { Player *p = ThePlayer (); return p && p->gateway.IsHWInstalled ( Ch ( name ) ); }

    int HardwareValue ( const std::string &type )
    {
        Player *p = ThePlayer ();
        if ( !p ) return 0;
        if ( type == "cpu" )       return p->gateway.GetCPUSpeed ();
        if ( type == "modem" )     return p->gateway.modemspeed;
        if ( type == "memory" )    return p->gateway.memorysize;
        if ( type == "bandwidth" ) return p->gateway.GetBandwidth ();
        if ( type == "cpus" )      return p->gateway.GetNumCPUs ();
        return 0;
    }

    bool Running ( const std::string &software )
    {
        for ( int i = 0; i < SvbNumTasks (); ++i ) {
            TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( i );
            if ( tw && tw->name && software == tw->name ) return true;
        }
        return false;
    }

    bool ScreenOpen ( const std::string &name )
    {
        if ( !game || !game->GetInterface () || !ThePlayer () ) return false;
        std::map<std::string, int>::iterator it = ScreenNames ().find ( name );
        int code = it != ScreenNames ().end () ? it->second : atoi ( name.c_str () );
        return code != 0 && game->GetInterface ()->GetLocalInterface ()->InScreen () == code;
    }

    bool RemoteScreen ( const std::string &type, const std::string &server, int index )
    {
        Player *p = ThePlayer ();
        if ( !p || !game->GetInterface () ) return false;
        RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
        if ( !server.empty () ) {
            if ( !ConnectedTo ( server ) ) return false;
            if ( index >= 0 && ri->currentscreenindex != index ) return false;
        }
        if ( type.empty () ) return true;
        ComputerScreen *cs = ri->GetComputerScreen ();
        if ( !cs ) return false;
        static const struct { const char *name; int oid; } kTypes [] = {
            { "message", OID_MESSAGESCREEN }, { "password", OID_PASSWORDSCREEN }, { "menu", OID_MENUSCREEN }, { "dialog", OID_DIALOGSCREEN },
            { "userid", OID_USERIDSCREEN }, { "logs", OID_LOGSCREEN }, { "bbs", OID_BBSSCREEN }, { "links", OID_LINKSSCREEN },
            { "shares", OID_SHARESLISTSCREEN }, { "cypher", OID_CYPHERSCREEN }, { "highsecurity", OID_HIGHSECURITYSCREEN }, { NULL, 0 } };
        for ( int i = 0; kTypes [i].name; ++i ) if ( type == kTypes [i].name ) return cs->GetOBJECTID () == kTypes [i].oid;
        if ( cs->GetOBJECTID () == OID_GENERICSCREEN ) return ( (GenericScreen *) cs )->SCREEN_TYPE == atoi ( type.c_str () ) && atoi ( type.c_str () ) != 0;
        return false;
    }

    bool MailReceived ( const std::string &from, const std::string &subjectcontains )
    {
        Player *p = ThePlayer ();
        if ( !p ) return false;
        for ( int i = 0; i < p->messages.Size (); ++i ) {
            Message *m = p->messages.GetData ( i );
            if ( !m ) continue;
            if ( !from.empty () && from != m->from.str () ) continue;
            if ( !subjectcontains.empty () && ( !m->GetSubject () || !strstr ( m->GetSubject (), subjectcontains.c_str () ) ) ) continue;
            return true;
        }
        return false;
    }

    int MissionState ( const std::string &storyline, const std::string &id ) { return RiStoryMissionState ( storyline, id ); }
    long long NowMinutes () { return RiCondGameNow (); }

    int Loyalty ()
    {
        if ( !TheWorld () ) return RI_COND_LOYALTY_NONE;
        int l = TheWorld ()->plotgenerator.RiGetPlayerLoyalty ();
        if ( l < 0 ) return RI_COND_LOYALTY_ARC;
        if ( l > 0 ) return RI_COND_LOYALTY_ARUNMOR;
        return RiStoryFlag ( "b3.lattice.joined" ) ? RI_COND_LOYALTY_LATTICE : RI_COND_LOYALTY_NONE;
    }

    int Heat ( const std::string &faction )
    {
        if ( g_heat ) return g_heat ( faction.c_str () );
        if ( TheWorld () && TheWorld ()->GetCompany ( (char *) faction.c_str () ) ) return RiWorldCompanyHeat ( faction.c_str () );    // B5 world state
        return RiStoryFlagValue ( ( "heat." + faction ).c_str () );
    }
    int DifficultyLevel () { return g_difficulty ? g_difficulty () : 1; }
};

GameWorld g_gameWorld;

} // namespace

void RiCondGameInstall () { RiCondSetWorld ( &g_gameWorld ); }

Computer *RiCondFindComputer ( const std::string &nameOrIp )
{
    World *w = TheWorld ();
    if ( !w || nameOrIp.empty () ) return NULL;
    Computer *c = w->GetComputer ( Ch ( nameOrIp ) );
    if ( c ) return c;
    if ( nameOrIp.size () >= SIZE_VLOCATION_IP ) return NULL;
    VLocation *vl = w->GetVLocation ( Ch ( nameOrIp ) );
    return vl ? vl->GetComputer () : NULL;
}

Record *RiCondFindRecord ( Computer *comp, const std::string &name )
{
    if ( !comp ) return NULL;
    for ( int i = 0; i < comp->recordbank.records.Size (); ++i ) {
        Record *rec = comp->recordbank.records.GetData ( i );
        char *n = rec ? rec->GetField ( RECORDBANK_NAME ) : NULL;
        if ( n && name == n ) return rec;
    }
    return NULL;
}

long long RiCondGameNow ()
{
    World *w = TheWorld ();
    if ( !w ) return 0;
    Date &d = w->date;
    return RiCondMinutes ( d.GetYear (), d.GetMonth (), d.GetDay (), d.GetHour (), d.GetMinute () );
}

void RiCondRegisterScreenName ( const char *name, int localscreencode ) { if ( name ) ScreenNames () [name] = localscreencode; }
void RiCondSetHeatProvider ( int (*fn) ( const char * ) ) { g_heat = fn; }
void RiCondSetDifficultyProvider ( int (*fn) () ) { g_difficulty = fn; }
