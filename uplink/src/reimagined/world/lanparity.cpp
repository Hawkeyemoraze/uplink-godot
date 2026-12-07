// ReImagined (phase 2, random LANs): bot command "world lan-parity [seeds=N] [part ...]".
//
// Checks that data/lantemplates/ builds exactly the LANs the C++ of LanGenerator builds. Inside one
// process, for every case below and each seed: srand (seed), build with the C++ (RiLanForce ( 1 )),
// describe everything (the computer with its screens, every LAN system and link, files, logs, accounts;
// every computer, location (dial-up numbers with their screen and system) and company the call created;
// for a cluster its input, output, centre and radio frequencies; the next rand ()), undo it; the same
// from data; once more with the C++ as a control (if that differs from the first run, the undo missed
// something). Parts:
//   lan     WorldGenerator::GenerateLAN for company sizes on both sides of every difficulty threshold
//   layout  each cluster function (level0 ... level4) and each difficulty of GenerateLANCluster, with
//           seeds chosen so that every variant of a layout's first pick is built, plus N other seeds
//   system  each of the 13 system functions at security 0 to 3 (the modem also with a given number)
// The data runs must cover every variant of level0, level1, level2 and level4.
// Docs: docs/reimagined/BOT.md, MODDING.md ("Random LANs"). Script: tools/ci/lan-parity.sh.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <set>
#include <string>
#include <vector>

#include "tosser.h"
#include "app/serialise.h"
#include "game/game.h"
#include "world/world.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/lancomputer.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/langenerator.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/world/landata.h"
#include "reimagined/world/worlddescribe.h"

namespace {

std::string F ( const char *fmt, ... )
{
    char buf [512];
    va_list ap;
    va_start ( ap, fmt );
    vsnprintf ( buf, sizeof ( buf ), fmt, ap );
    va_end ( ap );
    return buf;
}

// ---- snapshot and undo -----------------------------------------------------------------------

struct Snap { std::set<void *> computers, locations, companies; };

template <class T> std::set<void *> Pointers ( BTree<T> &tree )
{
    std::set<void *> out;
    DArray<T> *a = tree.ConvertToDArray ();
    for ( int i = 0; i < a->Size (); ++i ) if ( a->ValidIndex ( i ) && a->GetData ( i ) ) out.insert ( (void *) a->GetData ( i ) );
    delete a;
    return out;
}

template <class T> std::vector<std::pair<std::string, T> > Added ( BTree<T> &tree, const std::set<void *> &before )
{
    std::vector<std::pair<std::string, T> > out;
    DArray<char *> *keys = tree.ConvertIndexToDArray ();
    DArray<T> *values = tree.ConvertToDArray ();
    for ( int i = 0; i < values->Size (); ++i )
        if ( values->ValidIndex ( i ) && values->GetData ( i ) && !before.count ( (void *) values->GetData ( i ) ) )
            out.push_back ( std::make_pair ( std::string ( keys->GetData ( i ) ), values->GetData ( i ) ) );
    delete keys;
    delete values;
    return out;
}

void Take ( Snap &s )
{
    World *w = game->GetWorld ();
    s.computers = Pointers ( w->computers );
    s.locations = Pointers ( w->locations );
    s.companies = Pointers ( w->companies );
}

template <class T> void RemoveAdded ( BTree<T> &tree, const std::set<void *> &before )
{
    std::vector<std::pair<std::string, T> > added = Added ( tree, before );
    for ( size_t i = 0; i < added.size (); ++i ) {
        tree.RemoveData ( added[i].first.c_str (), added[i].second );
        delete added[i].second;
    }
}

void Restore ( const Snap &s )
{
    World *w = game->GetWorld ();
    RemoveAdded ( w->computers, s.computers );
    RemoveAdded ( w->locations, s.locations );
    RemoveAdded ( w->companies, s.companies );
}

std::string DescribeAdded ( const Snap &s, Computer *skip )
{
    World *w = game->GetWorld ();
    std::string out;
    std::vector<std::pair<std::string, Computer *> > comps = Added ( w->computers, s.computers );
    for ( size_t i = 0; i < comps.size (); ++i ) {
        out += "created.computer=" + comps[i].first + "\n";
        if ( comps[i].second != skip ) out += RiWorldDescribeComputer ( comps[i].second );
    }
    std::vector<std::pair<std::string, VLocation *> > locs = Added ( w->locations, s.locations );
    for ( size_t i = 0; i < locs.size (); ++i ) {
        VLocation *vl = locs[i].second;
        out += F ( "created.location=%s at %d,%d listed %d computer %s", locs[i].first.c_str (), vl->x, vl->y, (int) vl->listed, vl->computer.c_str () );
        if ( vl->GetOBJECTID () == OID_VLOCATIONSPECIAL )
            out += F ( " screen %d system %d", ( (VLocationSpecial *) vl )->screenIndex, ( (VLocationSpecial *) vl )->securitySystemIndex );
        out += "\n";
    }
    std::vector<std::pair<std::string, Company *> > cos = Added ( w->companies, s.companies );
    for ( size_t i = 0; i < cos.size (); ++i )
        out += F ( "created.company=%s type %d size %d\n", cos[i].first.c_str (), cos[i].second->TYPE, cos[i].second->size );
    return out;
}

// ---- cases -------------------------------------------------------------------------------------

// Sizes around every difficulty step (size / 10, at most 4 above 40), negative and large ones too.
const int kSizes [] = { -4, 0, 9, 10, 19, 20, 29, 30, 39, 40, 41, 55 };
const int kNumSizes = (int) ( sizeof ( kSizes ) / sizeof ( kSizes [0] ) );

const char *const kSystems [] = { "router", "hub", "terminal", "lock", "authentication", "mainserver", "logserver",
    "isolationbridge", "sessionkeyserver", "modem", "radiotransmitter", "radioreceiver", "faxprinter", "modem-number" };
const int kNumSystems = (int) ( sizeof ( kSystems ) / sizeof ( kSystems [0] ) );

// Layouts, with the number of values of their first random pick (the C++ "type"); level3 is level4.
struct LayoutCase { const char *id; int picks; };
const LayoutCase kLayouts [] = { { "level0", 7 }, { "level1", 6 }, { "level2", 4 }, { "level3", 4 }, { "level4", 4 },
    { "difficulty0", 0 }, { "difficulty1", 0 }, { "difficulty2", 0 }, { "difficulty3", 0 }, { "difficulty4", 0 } };
const int kNumLayouts = (int) ( sizeof ( kLayouts ) / sizeof ( kLayouts [0] ) );

struct Case { std::string part, what; int size; unsigned int seed; };

const char *kOwner = "Lanparity Systems";

Company *MakeCompany ( int size )
{
    Company *c = new Company ();
    c->SetName ( (char *) kOwner );
    c->SetSize ( size );
    c->SetTYPE ( COMPANYTYPE_COMMERCIAL );
    c->SetGrowth ( 0 );
    c->SetAlignment ( 0 );
    game->GetWorld ()->CreateCompany ( c );
    return c;
}

// An empty LAN computer to build clusters and systems on (draws no random number).
LanComputer *MakeLan ()
{
    char ip [] = "0.0.0.250";
    game->GetWorld ()->CreateVLocation ( ip, 10, 10 );
    LanComputer *comp = new LanComputer ();
    comp->SetTYPE ( COMPUTER_TYPE_LAN );
    comp->SetName ( (char *) "Lanparity Systems Test LAN" );
    comp->SetCompanyName ( (char *) kOwner );
    comp->SetIP ( ip );
    game->GetWorld ()->CreateComputer ( comp );
    return comp;
}

int SystemCall ( const std::string &id, LanComputer *comp, LanCluster *cl, int sec )
{
    int x = 40, y = 60;
    if ( id == "router" )           return LanGenerator::GenerateRouter ( comp, cl, x, y, sec );
    if ( id == "hub" )              return LanGenerator::GenerateHUB ( comp, cl, x, y, sec );
    if ( id == "terminal" )         return LanGenerator::GenerateTerminal ( comp, cl, x, y, sec );
    if ( id == "lock" )             return LanGenerator::GenerateLock ( comp, cl, x, y, sec );
    if ( id == "authentication" )   return LanGenerator::GenerateAuthentication ( comp, cl, x, y, sec );
    if ( id == "mainserver" )       return LanGenerator::GenerateMainServer ( comp, cl, x, y, sec );
    if ( id == "logserver" )        return LanGenerator::GenerateLogServer ( comp, cl, x, y, sec );
    if ( id == "isolationbridge" )  return LanGenerator::GenerateIsolationBridge ( comp, cl, x, y, sec );
    if ( id == "sessionkeyserver" ) return LanGenerator::GenerateSessionKeyServer ( comp, cl, x, y, sec );
    if ( id == "modem" )            return LanGenerator::GenerateModem ( comp, cl, x, y, sec );
    if ( id == "radiotransmitter" ) return LanGenerator::GenerateRadioTransmitter ( comp, cl, x, y, sec );
    if ( id == "radioreceiver" )    return LanGenerator::GenerateRadioReceiver ( comp, cl, x, y, sec );
    if ( id == "faxprinter" )       return LanGenerator::GenerateFaxPrinter ( comp, cl, x, y, sec );
    if ( id == "modem-number" ) {
        char phone [64] = "01234-567890";
        return LanGenerator::GenerateModem ( comp, cl, x, y, sec, phone, sizeof ( phone ) );
    }
    return -1;
}

std::string DescribeCluster ( LanCluster *cl, LList <int> *used )
{
    std::string out = F ( "cluster.input=%d\ncluster.output=%d\ncluster.centre=%d,%d\ncluster.systems=%d\ncluster.links=%d\n",
                          cl->input, cl->output, cl->centreX, cl->centreY, cl->systems.Size (), cl->links.Size () );
    if ( used ) {
        out += "cluster.frequencies=";
        for ( int i = 0; i < used->Size (); ++i ) out += F ( " %d", used->GetData ( i ) );
        out += "\n";
    }
    return out;
}

// mode 1: C++, 0: data. 'built': data builds during the call.
std::string Run ( const Case &c, int mode, int &built )
{
    Snap snap;
    Take ( snap );
    MakeCompany ( c.size );
    LanComputer *lan = c.part == "lan" ? NULL : MakeLan ();
    Snap made;
    Take ( made );

    int before = RiLanDataBuilds ();
    RiLanForce ( mode );
    srand ( c.seed );
    std::string out;
    Computer *result = NULL;
    if ( c.part == "lan" ) {
        result = WorldGenerator::GenerateLAN ( (char *) kOwner );
        if ( result ) out += RiWorldDescribeComputer ( result );
    }
    else if ( c.part == "layout" && c.what.compare ( 0, 10, "difficulty" ) == 0 ) {
        LanGenerator::GenerateLANCluster ( lan, atoi ( c.what.c_str () + 10 ) );
    }
    else if ( c.part == "layout" ) {
        LanCluster *cl = new LanCluster ();
        LList <int> used;
        int level = c.what [5] - '0';
        if      ( level == 0 ) LanGenerator::GenerateLAN_Level0Cluster ( lan, cl, &used, 10, 100, 200, 200 );
        else if ( level == 1 ) LanGenerator::GenerateLAN_Level1Cluster ( lan, cl, &used, 10, 100, 275, 275 );
        else if ( level == 2 ) LanGenerator::GenerateLAN_Level2Cluster ( lan, cl, &used );
        else if ( level == 3 ) LanGenerator::GenerateLAN_Level3Cluster ( lan, cl, &used );
        else                   LanGenerator::GenerateLAN_Level4Cluster ( lan, cl, &used );
        out += DescribeCluster ( cl, &used );
        cl->Merge ( lan );
        delete cl;
    }
    else {
        LanCluster *cl = new LanCluster ();
        int index = SystemCall ( c.what, lan, cl, c.size );
        out += F ( "system.index=%d\n", index );
        out += DescribeCluster ( cl, NULL );
        cl->Merge ( lan );
        delete cl;
    }
    RiLanForce ( -1 );
    built = RiLanDataBuilds () - before;
    if ( lan ) out += RiWorldDescribeComputer ( lan );
    out += DescribeAdded ( made, result );
    out += F ( "rand_after=%d\n", rand () );
    Restore ( snap );
    return out;
}

std::vector<std::string> Lines ( const std::string &s )
{
    std::vector<std::string> out;
    size_t a = 0;
    while ( a < s.size () ) {
        size_t b = s.find ( '\n', a );
        if ( b == std::string::npos ) b = s.size ();
        out.push_back ( s.substr ( a, b - a ) );
        a = b + 1;
    }
    return out;
}

std::string Clip ( const std::string &s, size_t n ) { return s.size () > n ? s.substr ( 0, n ) + "..." : s; }

std::string FirstDiff ( const std::string &a, const std::string &b, const char *an, const char *bn, int &count )
{
    std::vector<std::string> la = Lines ( a ), lb = Lines ( b );
    std::string out;
    count = 0;
    for ( size_t i = 0; i < la.size () || i < lb.size (); ++i ) {
        std::string x = i < la.size () ? la [i] : "<missing>";
        std::string y = i < lb.size () ? lb [i] : "<missing>";
        if ( x == y ) continue;
        if ( ++count > 4 ) continue;
        out += std::string ( "    " ) + an + ": " + Clip ( x, 220 ) + "\n";
        out += std::string ( "    " ) + bn + ": " + Clip ( y, 220 ) + "\n";
    }
    return out;
}

// A seed whose first RandomNumber ( n ) is v (the layout's first pick), searched from 'from'.
unsigned int SeedForPick ( int n, int v, unsigned int from )
{
    for ( unsigned int s = from; s < from + 100000; ++s ) {
        srand ( s );
        if ( NumberGenerator::RandomNumber ( n ) == v ) return s;
    }
    return from;
}

} // namespace

std::string RiLanParity ( const std::string &args )
{
    if ( !game || !game->GetWorld () ) return "error: no game running\n";
    int seeds = 3;
    std::set<std::string> parts;
    size_t i = 0;
    while ( i < args.size () ) {
        while ( i < args.size () && args [i] == ' ' ) ++i;
        size_t j = i;
        while ( j < args.size () && args [j] != ' ' ) ++j;
        std::string w = args.substr ( i, j - i );
        i = j;
        if ( w.empty () ) continue;
        if ( w.compare ( 0, 6, "seeds=" ) == 0 ) { seeds = atoi ( w.c_str () + 6 ); continue; }
        if ( w != "lan" && w != "layout" && w != "system" ) return "error: unknown part '" + w + "' (world lan-parity [seeds=N] [lan|layout|system ...])\n";
        parts.insert ( w );
    }
    if ( seeds < 1 ) seeds = 1;
    if ( seeds > 50 ) seeds = 50;
    if ( parts.empty () ) { parts.insert ( "lan" ); parts.insert ( "layout" ); parts.insert ( "system" ); }
    if ( game->GetWorld ()->GetCompany ( (char *) kOwner ) ) return "error: a company called Lanparity Systems already exists\n";

    unsigned int resume = (unsigned int) rand ();
    std::vector<Case> cases;
    if ( parts.count ( "lan" ) )
        for ( int z = 0; z < kNumSizes; ++z )
            for ( int s = 1; s <= seeds; ++s ) { Case c = { "lan", "size", kSizes [z], (unsigned int) ( s * 7919 + z * 31 + 1 ) }; cases.push_back ( c ); }
    if ( parts.count ( "layout" ) )
        for ( int l = 0; l < kNumLayouts; ++l ) {
            for ( int v = 0; v < kLayouts [l].picks; ++v ) {
                Case c = { "layout", kLayouts [l].id, 20, SeedForPick ( kLayouts [l].picks, v, 1000u + 977u * (unsigned int) ( l * 8 + v ) ) };
                cases.push_back ( c );
            }
            for ( int s = 1; s <= seeds; ++s ) { Case c = { "layout", kLayouts [l].id, 20, (unsigned int) ( s * 104729 + l * 131 ) }; cases.push_back ( c ); }
        }
    if ( parts.count ( "system" ) )
        for ( int k = 0; k < kNumSystems; ++k )
            for ( int sec = 0; sec <= 3; ++sec )
                for ( int s = 1; s <= seeds; ++s ) { Case c = { "system", kSystems [k], sec, (unsigned int) ( s * 15485863u + k * 17 + sec ) }; cases.push_back ( c ); }

    RiLanResetVariants ();
    std::string out;
    int compared = 0, same = 0, differ = 0, unrepeatable = 0, notdata = 0;
    std::string lastKey;
    int ksame = 0, kdiff = 0;
    for ( size_t n = 0; n <= cases.size (); ++n ) {
        std::string key = n < cases.size () ? cases [n].part + "|" + cases [n].what : "";
        if ( key != lastKey ) {
            if ( !lastKey.empty () ) out += F ( "case|%s|runs=%d|same=%d|differ=%d\n", lastKey.c_str (), ksame + kdiff, ksame, kdiff );
            lastKey = key;
            ksame = kdiff = 0;
        }
        if ( n == cases.size () ) break;
        const Case &c = cases [n];
        int b1 = 0, b2 = 0, b3 = 0, lines = 0;
        std::string code = Run ( c, 1, b1 );
        std::string data = Run ( c, 0, b2 );
        std::string control = Run ( c, 1, b3 );
        ++compared;
        std::string where = F ( "%s|%s|size=%d|seed=%u", c.part.c_str (), c.what.c_str (), c.size, c.seed );
        if ( b1 != 0 || b3 != 0 || b2 < 1 ) {
            ++notdata; ++kdiff;
            out += "NOT_FROM_DATA|" + where + F ( "|data builds: code run %d, data run %d, control %d\n", b1, b2, b3 );
        }
        else if ( control != code ) {
            ++unrepeatable; ++kdiff;
            out += "UNREPEATABLE|" + where + "|the C++ run twice differs (undo incomplete)\n" + FirstDiff ( code, control, "code", "again", lines );
        }
        else if ( data != code ) {
            std::string d = FirstDiff ( code, data, "code", "data", lines );
            ++differ; ++kdiff;
            out += "DIFF|" + where + F ( "|lines=%d\n", lines ) + d;
        }
        else { ++same; ++ksame; }
    }

    // Every variant of the vanilla layouts must have been built from data at least once.
    int uncovered = 0;
    std::string variants = RiLanVariantReport ();
    if ( parts.count ( "layout" ) ) {
        const LayoutCase need [] = { { "level0", 7 }, { "level1", 6 }, { "level2", 3 }, { "level4", 4 } };
        for ( int k = 0; k < 4; ++k ) {
            std::string tag = std::string ( "variant[" ) + need [k].id + "]";
            size_t at = variants.find ( tag );
            std::string line = at == std::string::npos ? "" : variants.substr ( at, variants.find ( '\n', at ) - at ) + " ";
            for ( int v = 0; v < need [k].picks; ++v )
                if ( line.find ( F ( " %d=", v ) ) == std::string::npos ) { ++uncovered; out += F ( "UNCOVERED|%s|variant %d was never built from data\n", need [k].id, v ); }
        }
    }
    out += variants;
    srand ( resume );
    bool pass = differ == 0 && unrepeatable == 0 && notdata == 0 && uncovered == 0 && compared > 0;
    out += F ( "lan-parity seeds=%d compared=%d same=%d differ=%d unrepeatable=%d not_from_data=%d uncovered=%d result=%s\n",
               seeds, compared, same, differ, unrepeatable, notdata, uncovered, pass ? "PASS" : "FAIL" );
    return out;
}
