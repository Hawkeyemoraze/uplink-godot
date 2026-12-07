// ReImagined (phase 6): the Revelation plot's special missions (PlotGenerator::GenerateMission_*) built
// from data/plot/missions.json. Each entry mirrors its C++ function call for call: the "do" steps
// make or find the computers, people, files and accounts in the C++ order (same random numbers in the
// same order), then the "mission" list calls the Mission setters in the C++ order.
// A mission that is not in data (or a mod removed, or RI_PLOT_FROM_CODE=1) is built by its C++
// function as before. See docs/reimagined/PLOTDATA.md, "Special missions".

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>

#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/person.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"

#include "mmgr.h"

namespace {

// ---- loading --------------------------------------------------------------------

struct MissionDef
{
    std::string source;
    RiJson      entry;
};

bool g_loaded = false;
std::map<int, MissionDef> g_missions;       // key SPECIALMISSION_*

const char *IdName ( int id )
{
    switch ( id ) {
        case SPECIALMISSION_BACKFIRE:           return "SPECIALMISSION_BACKFIRE";
        case SPECIALMISSION_TRACER:             return "SPECIALMISSION_TRACER";
        case SPECIALMISSION_TAKEMETOYOURLEADER: return "SPECIALMISSION_TAKEMETOYOURLEADER";
        case SPECIALMISSION_ARCINFILTRATION:    return "SPECIALMISSION_ARCINFILTRATION";
        case SPECIALMISSION_COUNTERATTACK:      return "SPECIALMISSION_COUNTERATTACK";
        case SPECIALMISSION_MAIDENFLIGHT:       return "SPECIALMISSION_MAIDENFLIGHT";
        case SPECIALMISSION_DARWIN:             return "SPECIALMISSION_DARWIN";
        case SPECIALMISSION_SAVEITFORTHEJURY:   return "SPECIALMISSION_SAVEITFORTHEJURY";
        case SPECIALMISSION_SHINYHAMMER:        return "SPECIALMISSION_SHINYHAMMER";
        case SPECIALMISSION_GRANDTOUR:          return "SPECIALMISSION_GRANDTOUR";
        case SPECIALMISSION_MOLE:               return "SPECIALMISSION_MOLE";
        case SPECIALMISSION_WARGAMES:           return "SPECIALMISSION_WARGAMES";
        default:                                return NULL;
    }
}

int IdFromName ( const std::string &name )
{
    for ( int id = 0; id < 16; ++id ) {
        const char *n = IdName ( id );
        if ( n && name == n ) return id;
    }
    return -1;
}

void MissionFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    (void) layer;
    const RiJson *plot = root.Get ( "plot" );
    const RiJson *list = plot ? plot->Get ( "missions" ) : NULL;
    if ( !list ) return;                    // a scenes file (plotdata.cpp reads those)
    if ( !list->IsArray () ) { printf ( "DATA : %s: \"missions\" must be a list\n", source.c_str () ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &m = list->items [i];
        const RiJson *idj = m.Get ( "id" );
        int id = idj && idj->IsString () ? IdFromName ( idj->string ) : idj && idj->IsNumber () ? (int) idj->number : -1;
        if ( id < 0 ) { printf ( "DATA : %s:%d: a plot mission needs \"id\": \"SPECIALMISSION_*\"\n", source.c_str (), m.line ); continue; }
        if ( m.GetBool ( "remove", false ) ) { g_missions.erase ( id ); continue; }
        if ( !m.Has ( "mission" ) ) { printf ( "DATA : %s:%d: mission %s has no \"mission\" list\n", source.c_str (), m.line, IdName ( id ) ); continue; }
        MissionDef def;
        def.source = source + " mission " + IdName ( id );
        def.entry = m;
        g_missions [id] = def;
    }
}

void Load ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    g_missions.clear ();
    RiForEachDataFile ( "data/plot/", MissionFile, NULL );
}

// ---- building -------------------------------------------------------------------

// The C++ locals of one GenerateMission_* function, by the names the C++ uses.
struct Build
{
    RiPlotCtx                          &ctx;
    std::map<std::string, Computer *>   computers;
    std::map<std::string, Person *>     people;
    std::map<std::string, std::string>  strings;
    Build ( RiPlotCtx &c ) : ctx ( c ) {}
};

// What the C++ does when a lookup fails: UplinkIncompatibleSaveGameAssert, then "return NULL".
// (The two UplinkAsserts in GenerateMission_SaveItForTheJury, on random picks, do the same here
// instead of stopping the game.)
bool Missing ( Build &b, const char *what, const std::string &name )
{
    RiPlotWarn ( b.ctx, "%s \"%s\" not found; no mission", what, name.c_str () );
    RiPlotAccess::IncompatibleSaveGameAssert ( false, b.ctx.where.c_str (), 0 );
    return false;
}

Computer *LocalComputer ( Build &b, const RiJson *v )
{
    std::string name = v && v->IsString () ? v->string : "";
    std::map<std::string, Computer *>::iterator it = b.computers.find ( name );
    if ( it == b.computers.end () ) { RiPlotWarn ( b.ctx, "line %d: no computer \"%s\" made earlier in this mission", v ? v->line : 0, name.c_str () ); return NULL; }
    return it->second;
}

int Int ( Build &b, const RiJson *v, int def ) { return RiPlotConst ( v, def, b.ctx ); }

// Text: everything RiPlotText knows, plus the mission's locals:
//   { "ip_of": computer } / { "name_of": computer or person } / { "local": string } (username, password, ...)
//   { "const": NAME } (a number constant, printed as an int, like << PAYMENT_SPECIALMISSION_*)
//   { "special_mission_description": SPECIALMISSION_* } (PlotGenerator::SpecialMissionDescription)
//   { "company_chars": computer, "count": n } (the first n chars of its company name, as "%c%c%c%c")
//   { "index": true } (the file number inside "files")
//   a number (printed as an int when whole, like << 10)
std::string Text ( Build &b, const RiJson *v, int index = -1 )
{
    if ( !v || v->IsNull () ) return "";
    if ( v->IsArray () ) {
        std::string out;
        for ( size_t i = 0; i < v->items.size (); ++i ) out += Text ( b, &v->items [i], index );
        return out;
    }
    if ( v->IsNumber () ) {
        char buf [64];
        if ( v->number == (double) (int) v->number ) snprintf ( buf, sizeof ( buf ), "%d", (int) v->number );
        else snprintf ( buf, sizeof ( buf ), "%g", v->number );
        return buf;
    }
    if ( v->IsObject () ) {
        if ( const RiJson *c = v->Get ( "ip_of" ) ) { Computer *comp = LocalComputer ( b, c ); return comp ? comp->ip : ""; }
        if ( const RiJson *n = v->Get ( "name_of" ) ) {
            std::string k = n->IsString () ? n->string : "";
            if ( b.people.count ( k ) ) return b.people [k]->name;
            Computer *comp = LocalComputer ( b, n );
            return comp ? comp->name : "";
        }
        if ( const RiJson *l = v->Get ( "local" ) ) {
            std::map<std::string, std::string>::iterator it = b.strings.find ( l->IsString () ? l->string : "" );
            if ( it == b.strings.end () ) { RiPlotWarn ( b.ctx, "line %d: no local text \"%s\"", l->line, l->string.c_str () ); return ""; }
            return it->second;
        }
        if ( const RiJson *k = v->Get ( "const" ) ) {
            char buf [32];
            snprintf ( buf, sizeof ( buf ), "%d", RiPlotConst ( k, 0, b.ctx ) );
            return buf;
        }
        if ( const RiJson *d = v->Get ( "special_mission_description" ) )
            return PlotGenerator::SpecialMissionDescription ( RiPlotConst ( d, 0, b.ctx ) );
        if ( const RiJson *c = v->Get ( "company_chars" ) ) {
            Computer *comp = LocalComputer ( b, c );
            if ( !comp ) return "";
            // "%c%c%c%c" of companyname [0..3]: a NUL among them ends the C string there.
            std::string out;
            int count = v->GetInt ( "count", 4 );
            for ( int i = 0; i < count && comp->companyname [i]; ++i ) out += comp->companyname [i];
            return out;
        }
        if ( v->Has ( "index" ) ) {
            char buf [32];
            snprintf ( buf, sizeof ( buf ), "%d", index );
            return buf;
        }
    }
    return RiPlotText ( v, b.ctx );
}

// A number, a constant name, or { "var": plot variable } (the float members, e.g. version_faith).
double Number ( Build &b, const RiJson *v, double def )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return v->number;
    if ( v->IsObject () && v->Has ( "var" ) ) {
        double n = 0; std::string t;
        if ( RiPlotGetVar ( v->GetString ( "var", "" ), b.ctx, &n, &t ) ) return n;
        return def;
    }
    return RiPlotConst ( v, (int) def, b.ctx );
}

// { "random": n, "add": k } = NumberGenerator::RandomNumber ( n ) + k; a number or constant is itself.
int RandomOrInt ( Build &b, const RiJson *v, int def )
{
    if ( v && v->IsObject () && v->Has ( "random" ) )
        return NumberGenerator::RandomNumber ( v->GetInt ( "random", 1 ) ) + v->GetInt ( "add", 0 );
    return Int ( b, v, def );
}

// ---- "do" steps -------------------------------------------------------------------

// { "computer": { "as": local, "new_file_server": company } }      WorldGenerator::GenerateEmptyFileServer
// { "computer": { "as": local, "find": computer reference } }        GetComputer ( NameGenerator::... )
// { "computer": { "as": local, "personal_pc_of": local person } }    GeneratePersonalComputerName, cut to MAX_COMPUTERNAME
// { "computer": { "as": local, "random_type": COMPUTER_TYPE_*, "store_ip": plot variable } }
//                                                                    WorldGenerator::GetRandomComputer ( type )
bool StepComputer ( Build &b, const RiJson &a )
{
    std::string as = a.GetString ( "as", "" );
    Computer *comp = NULL;
    std::string name;
    if ( const RiJson *c = a.Get ( "new_file_server" ) ) {
        name = Text ( b, c );
        comp = WorldGenerator::GenerateEmptyFileServer ( (char *) name.c_str () );
    }
    else if ( const RiJson *f = a.Get ( "find" ) ) {
        name = RiPlotComputerName ( f, b.ctx );
        comp = name.empty () ? NULL : game->GetWorld ()->GetComputer ( (char *) name.c_str () );
    }
    else if ( const RiJson *p = a.Get ( "personal_pc_of" ) ) {
        std::string who = p->IsString () ? p->string : "";
        if ( !b.people.count ( who ) ) { RiPlotWarn ( b.ctx, "line %d: no person \"%s\" picked earlier in this mission", p->line, who.c_str () ); return false; }
        char personalcomputername [MAX_COMPUTERNAME];
        strncpy ( personalcomputername, NameGenerator::GeneratePersonalComputerName ( b.people [who]->name ), MAX_COMPUTERNAME );
        if ( personalcomputername [MAX_COMPUTERNAME - 1] != '\0' ) personalcomputername [MAX_COMPUTERNAME - 1] = '\0';
        name = personalcomputername;
        comp = game->GetWorld ()->GetComputer ( personalcomputername );
    }
    else if ( const RiJson *t = a.Get ( "random_type" ) ) {
        name = "random";
        comp = WorldGenerator::GetRandomComputer ( RiPlotConst ( t, COMPUTER_TYPE_ANY, b.ctx ) );
        if ( comp && a.Has ( "store_ip" ) ) {
            std::string var = a.GetString ( "store_ip", "" );
            if ( var == "saveitforthejury_targetbankip" )
                UplinkStrncpy ( RiPlotAccess::SaveItForTheJuryBank ( *b.ctx.plot ), comp->ip, SIZE_VLOCATION_IP )
            else if ( var == "tracer_lastknownip" )
                UplinkStrncpy ( RiPlotAccess::TracerLastKnownIp ( *b.ctx.plot ), comp->ip, SIZE_VLOCATION_IP )
            else RiPlotWarn ( b.ctx, "line %d: store_ip: not an IP plot variable \"%s\"", a.line, var.c_str () );
        }
    }
    else { RiPlotWarn ( b.ctx, "line %d: computer: needs new_file_server, find, personal_pc_of or random_type", a.line ); return false; }
    if ( !comp ) return Missing ( b, "computer", name );
    b.computers [as] = comp;
    return true;
}

// { "person": { "as": local, "random": true, "store_name": plot variable } }   WorldGenerator::GetRandomPerson
bool StepPerson ( Build &b, const RiJson &a )
{
    if ( !a.GetBool ( "random", false ) ) { RiPlotWarn ( b.ctx, "line %d: person: only \"random\": true is known", a.line ); return false; }
    Person *p = WorldGenerator::GetRandomPerson ();
    if ( !p ) return Missing ( b, "person", "random" );
    if ( a.Has ( "store_name" ) ) {
        std::string var = a.GetString ( "store_name", "" );
        if ( var == "saveitforthejury_guytobeframed" ) UplinkStrncpy ( RiPlotAccess::SaveItForTheJuryGuy ( *b.ctx.plot ), p->name, SIZE_PERSON_NAME )
        else RiPlotWarn ( b.ctx, "line %d: store_name: not a person plot variable \"%s\"", a.line, var.c_str () );
    }
    b.people [a.GetString ( "as", "" )] = p;
    return true;
}

// { "file": { "computer": local, "title": text, "type": DATATYPE_*, "size": n, "encrypted": n, "compressed": n,
//             "version": n | { "var": name }, "softwaretype": SOFTWARETYPE_* } }   Data + databank.PutData
bool StepFile ( Build &b, const RiJson &a )
{
    Computer *comp = LocalComputer ( b, a.Get ( "computer" ) );
    if ( !comp ) return false;
    std::string title = Text ( b, a.Get ( "title" ) );
    Data *data = new Data ();
    data->SetTitle ( (char *) title.c_str () );
    data->SetDetails ( Int ( b, a.Get ( "type" ), DATATYPE_DATA ), Int ( b, a.Get ( "size" ), 1 ),
                       Int ( b, a.Get ( "encrypted" ), 0 ), Int ( b, a.Get ( "compressed" ), 0 ),
                       (float) Number ( b, a.Get ( "version" ), 1.0 ), Int ( b, a.Get ( "softwaretype" ), SOFTWARETYPE_NONE ) );
    comp->databank.PutData ( data );
    return true;
}

// { "account": { "computer": local, "password": text, "security": text } }
// The temporary account every Arunmor / ARC mission makes: username "temp" + four random letters
// (the C++ expression as it is, so the compiler takes the four random numbers in the same order),
// a Record with name, password and security, and Computer::GenerateAccessCode. Sets the locals
// "username", "password" and "code".
bool StepAccount ( Build &b, const RiJson &a )
{
    Computer *comp = LocalComputer ( b, a.Get ( "computer" ) );
    if ( !comp ) return false;
    std::string password = Text ( b, a.Get ( "password" ) );
    std::string security = Text ( b, a.Get ( "security" ) );
	char username [12];
	UplinkSnprintf ( username, sizeof ( username ), "temp%c%c%c%c", 'a' + NumberGenerator::RandomNumber ( 26 ),
																	'a' + NumberGenerator::RandomNumber ( 26 ),
																	'a' + NumberGenerator::RandomNumber ( 26 ),
																	'a' + NumberGenerator::RandomNumber ( 26 ) );

	Record *record = new Record ();
	record->AddField ( (char *) RECORDBANK_NAME, username );
	record->AddField ( (char *) RECORDBANK_PASSWORD, (char *) password.c_str () );
	record->AddField ( (char *) RECORDBANK_SECURITY, (char *) security.c_str () );
	comp->recordbank.AddRecord ( record );

	char code [128];
    Computer::GenerateAccessCode ( username, (char *) password.c_str (), code, sizeof ( code ) );

    b.strings [a.GetString ( "username_as", "username" )] = username;
    b.strings [a.GetString ( "password_as", "password" )] = password;
    b.strings [a.GetString ( "code_as", "code" )] = code;
    return true;
}

// { "format_databank": local }   databank.Format ()
bool StepFormat ( Build &b, const RiJson &a )
{
    Computer *comp = LocalComputer ( b, &a );
    if ( !comp ) return false;
    comp->databank.Format ();
    return true;
}

// { "files": { "computer": local, "count": n, "title": text (with { "index": true }), "type": DATATYPE_*,
//              "size": n | { "random": n, "add": k }, "encrypted": n | { "random": n } } }
// The research files of ARCInfiltration, Darwin and ShinyHammer: for each i, the title, then size,
// then encrypted (random numbers in that order), Data::SetDetails ( type, size, encrypted, 0 ),
// grow the databank by the file's size until it fits, PutData.
bool StepFiles ( Build &b, const RiJson &a )
{
    Computer *comp = LocalComputer ( b, a.Get ( "computer" ) );
    if ( !comp ) return false;
    int count = a.GetInt ( "count", 0 );
    for ( int i = 0; i < count; ++i ) {
        std::string title = Text ( b, a.Get ( "title" ), i );
        if ( title.size () > 63 ) title.resize ( 63 );                  // char datatitle [64]
        int size = RandomOrInt ( b, a.Get ( "size" ), 1 );
        int encrypted = RandomOrInt ( b, a.Get ( "encrypted" ), 0 );

		Data *file = new Data ();
		file->SetTitle ( (char *) title.c_str () );
		file->SetDetails ( Int ( b, a.Get ( "type" ), DATATYPE_DATA ), size, encrypted, 0 );

		while ( comp->databank.FindValidPlacement (file) == -1 )
			comp->databank.SetSize ( comp->databank.GetSize () + file->size );

		comp->databank.PutData ( file );
    }
    return true;
}

bool RunStep ( Build &b, const RiJson &step )
{
    if ( !step.IsObject () || step.members.size () != 1 ) { RiPlotWarn ( b.ctx, "line %d: a mission step is an object with one key", step.line ); return false; }
    const std::string &k = step.members [0].first;
    const RiJson &a = step.members [0].second;
    if ( k == "computer" )        return StepComputer ( b, a );
    if ( k == "person" )          return StepPerson ( b, a );
    if ( k == "file" )            return StepFile ( b, a );
    if ( k == "account" )         return StepAccount ( b, a );
    if ( k == "format_databank" ) return StepFormat ( b, a );
    if ( k == "files" )           return StepFiles ( b, a );
    RiPlotWarn ( b.ctx, "line %d: unknown mission step \"%s\"", step.line, k.c_str () );
    return false;
}

// ---- "mission" setters ------------------------------------------------------------

// One Mission setter, as the C++ calls it:
//   "type" SetTYPE, "completion": [ 5 x text | null ] SetCompletion, "employer", "contact",
//   "payment": n | { "amount", "max" | "max_factor" } SetPayment ( a ) / ( a, max ) / ( a, (int) ( a * factor ) ),
//   "difficulty", "min_rating", "accept_rating", "description", "details", "full_details",
//   "why_so_much_money", "how_secure", "who_is_the_target", "link": local computer GiveLink ( ip ),
//   "code": { "computer": local, "code": local text } GiveCode ( ip, code )
void SetField ( Build &b, Mission *m, const RiJson &item )
{
    if ( !item.IsObject () || item.members.size () != 1 ) { RiPlotWarn ( b.ctx, "line %d: a mission field is an object with one key", item.line ); return; }
    const std::string &k = item.members [0].first;
    const RiJson *v = &item.members [0].second;
    if ( k == "type" ) m->SetTYPE ( Int ( b, v, MISSION_SPECIAL ) );
    else if ( k == "completion" ) {
        std::string t [5];
        char *p [5] = { NULL, NULL, NULL, NULL, NULL };
        for ( size_t i = 0; i < 5 && i < v->items.size (); ++i )
            if ( !v->items [i].IsNull () ) { t [i] = Text ( b, &v->items [i] ); p [i] = (char *) t [i].c_str (); }
        m->SetCompletion ( p [0], p [1], p [2], p [3], p [4] );
    }
    else if ( k == "employer" )          { std::string t = Text ( b, v ); m->SetEmployer ( (char *) t.c_str () ); }
    else if ( k == "contact" )           { std::string t = Text ( b, v ); m->SetContact ( (char *) t.c_str () ); }
    else if ( k == "payment" ) {
        if ( v->IsObject () ) {
            int amount = Int ( b, v->Get ( "amount" ), 0 );
            if ( v->Has ( "max" ) ) m->SetPayment ( amount, Int ( b, v->Get ( "max" ), -1 ) );
            else if ( v->Has ( "max_factor" ) ) m->SetPayment ( amount, (int) ( amount * v->Get ( "max_factor" )->number ) );
            else m->SetPayment ( amount );
        }
        else m->SetPayment ( Int ( b, v, 0 ) );
    }
    else if ( k == "difficulty" )        m->SetDifficulty ( Int ( b, v, 1 ) );
    else if ( k == "min_rating" )        m->SetMinRating ( Int ( b, v, -1 ) );
    else if ( k == "accept_rating" )     m->SetAcceptRating ( Int ( b, v, 0 ) );
    else if ( k == "description" )       { std::string t = Text ( b, v ); m->SetDescription ( (char *) t.c_str () ); }
    else if ( k == "details" )           { std::string t = Text ( b, v ); m->SetDetails ( (char *) t.c_str () ); }
    else if ( k == "full_details" )      { std::string t = Text ( b, v ); m->SetFullDetails ( (char *) t.c_str () ); }
    else if ( k == "why_so_much_money" ) { std::string t = Text ( b, v ); m->SetWhySoMuchMoney ( (char *) t.c_str () ); }
    else if ( k == "how_secure" )        { std::string t = Text ( b, v ); m->SetHowSecure ( (char *) t.c_str () ); }
    else if ( k == "who_is_the_target" ) { std::string t = Text ( b, v ); m->SetWhoIsTheTarget ( (char *) t.c_str () ); }
    else if ( k == "link" )              { Computer *c = LocalComputer ( b, v ); if ( c ) m->GiveLink ( c->ip ); }
    else if ( k == "code" ) {
        Computer *c = LocalComputer ( b, v->Get ( "computer" ) );
        std::string name = v->GetString ( "code", "code" );
        std::map<std::string, std::string>::iterator it = b.strings.find ( name );
        if ( it == b.strings.end () ) { RiPlotWarn ( b.ctx, "line %d: no local code \"%s\"", item.line, name.c_str () ); return; }
        if ( c ) m->GiveCode ( c->ip, (char *) it->second.c_str () );
    }
    else RiPlotWarn ( b.ctx, "line %d: unknown mission field \"%s\"", item.line, k.c_str () );
}

}   // namespace

// ---- entry points -----------------------------------------------------------------

Mission *RiPlotBuildSpecialMission ( PlotGenerator &p, int id )
{
    if ( !RiPlotFromCode () ) {
        Load ();
        std::map<int, MissionDef>::iterator it = g_missions.find ( id );
        if ( it != g_missions.end () ) {
            RiPlotNoteMission ( id, "data" );
            RiPlotCtx ctx;
            ctx.plot = &p;
            ctx.where = it->second.source;
            ctx.abort = false;
            Build b ( ctx );
            const RiJson &e = it->second.entry;
            if ( const RiJson *steps = e.Get ( "do" ) )
                for ( size_t i = 0; i < steps->items.size (); ++i )
                    if ( !RunStep ( b, steps->items [i] ) ) return NULL;
            Mission *m = new Mission ();
            if ( const RiJson *fields = e.Get ( "mission" ) )
                for ( size_t i = 0; i < fields->items.size (); ++i ) SetField ( b, m, fields->items [i] );
            return m;
        }
    }
    return RiPlotAccess::GenerateMission ( p, id );         // GenerateMission_* notes "code" itself
}

void RiPlotNoteMission ( int id, const char *how )
{
    const char *n = IdName ( id );
    char line [96];
    if ( n ) snprintf ( line, sizeof ( line ), "plotmission[%s]=%s", n, how );
    else snprintf ( line, sizeof ( line ), "plotmission[%d]=%s", id, how );
    RiPlotReportLine ( line );
}

std::string RiPlotDataMissionList ()
{
    Load ();
    std::string out;
    for ( std::map<int, MissionDef>::iterator it = g_missions.begin (); it != g_missions.end (); ++it ) {
        const char *n = IdName ( it->first );
        out += n ? n : "?";
        out += "\n";
    }
    return out;
}
