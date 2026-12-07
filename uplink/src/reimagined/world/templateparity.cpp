// ReImagined (phase 2, server templates): bot command "world template-parity [seeds=N] [kind ...]".
//
// Checks that every random-server template builds exactly the same computer from
// data/servertemplates/ as from its C++ function in WorldGenerator. Inside one process, for each kind,
// company size (one on each side of every MINCOMPANYSIZE_* / MAXCOMPANYSIZE_* threshold) and seed:
// srand (seed), build with the C++ path, describe the computer (RiWorldDescribeComputer: screens,
// security, accounts, files, logs ...), every computer, location and company the call created, and the
// next rand () value; undo all of it; the same with the data path; once more with the C++ path (a
// control: if that differs from the first run, the undo missed something). The file server is built
// twice per run, since the second call must return the first computer. Docs: docs/reimagined/BOT.md,
// MODDING.md ("Server templates"). Script: tools/ci/template-parity.sh.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <set>
#include <string>
#include <vector>

#include "game/game.h"
#include "world/world.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/world/worlddata.h"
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

// ---- snapshot and undo: the computers, locations and companies that exist ------------------

struct Snap
{
    std::set<void *> computers, locations, companies;
};

template <class T> std::set<void *> Pointers ( BTree<T> &tree )
{
    std::set<void *> out;
    DArray<T> *a = tree.ConvertToDArray ();
    for ( int i = 0; i < a->Size (); ++i ) if ( a->ValidIndex ( i ) && a->GetData ( i ) ) out.insert ( (void *) a->GetData ( i ) );
    delete a;
    return out;
}

// The entries of 'tree' that were not there when 'before' was taken: key and pointer.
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
        tree.RemoveData ( added[i].first.c_str (), added[i].second );     // by key and pointer: a duplicate name stays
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

// What the call created besides the computer it returned.
std::string DescribeAdded ( const Snap &s )
{
    World *w = game->GetWorld ();
    std::string out;
    std::vector<std::pair<std::string, Computer *> > comps = Added ( w->computers, s.computers );
    for ( size_t i = 0; i < comps.size (); ++i ) out += "created.computer=" + comps[i].first + "\n";
    std::vector<std::pair<std::string, VLocation *> > locs = Added ( w->locations, s.locations );
    for ( size_t i = 0; i < locs.size (); ++i )
        out += F ( "created.location=%s at %d,%d listed %d computer %s\n", locs[i].first.c_str (), locs[i].second->x, locs[i].second->y,
                   (int) locs[i].second->listed, locs[i].second->computer.c_str () );
    std::vector<std::pair<std::string, Company *> > cos = Added ( w->companies, s.companies );
    for ( size_t i = 0; i < cos.size (); ++i )
        out += F ( "created.company=%s type %d size %d growth %d alignment %d\n", cos[i].first.c_str (), cos[i].second->TYPE,
                   cos[i].second->size, cos[i].second->growth, cos[i].second->alignment );
    return out;
}

// ---- one build ----------------------------------------------------------------------------

const char *kKinds [] = { "publicaccess", "terminal", "internal", "mainframe", "bank", "fileserver", "personal", "voicephone" };
const int kNumKinds = (int) ( sizeof ( kKinds ) / sizeof ( kKinds [0] ) );

// One size on each side of every threshold: MINCOMPANYSIZE_MONITOR 1, _PROXY 8, _FIREWALL 10 (security
// added above them, level (size - min) / 3 clamped to 1..5), MAXCOMPANYSIZE_WARNINGMAIL 5, _FINE 12
// (trace action below them), plus negative and large sizes (random company sizes are normal numbers).
const int kSizes [] = { -4, 0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16, 19, 25, 40 };
const int kNumSizes = (int) ( sizeof ( kSizes ) / sizeof ( kSizes [0] ) );

bool PersonKind ( const std::string &kind ) { return kind == "personal" || kind == "voicephone"; }

Computer *Call ( const std::string &kind, char *owner )
{
    if ( kind == "publicaccess" ) return WorldGenerator::GeneratePublicAccessServer ( owner );
    if ( kind == "terminal" )     return WorldGenerator::GenerateComputer ( owner );
    if ( kind == "internal" )     return WorldGenerator::GenerateInternalServicesMachine ( owner );
    if ( kind == "mainframe" )    return WorldGenerator::GenerateCentralMainframe ( owner );
    if ( kind == "bank" )         return WorldGenerator::GeneratePublicBankServer ( owner );
    if ( kind == "fileserver" )   return WorldGenerator::GenerateEmptyFileServer ( owner );
    if ( kind == "personal" )     return WorldGenerator::GeneratePersonalComputer ( owner );
    if ( kind == "voicephone" )   return WorldGenerator::GenerateVoicePhoneSystem ( owner );
    return NULL;
}

int DataBuilds ()
{
    std::string r = RiWorldTemplateReport ();
    int total = 0;
    for ( size_t at = r.find ( " data=" ); at != std::string::npos; at = r.find ( " data=", at + 1 ) ) total += atoi ( r.c_str () + at + 6 );
    return total;
}

// mode 1: C++, 0: data. 'built' gets how many templates the data path built during the call.
std::string Run ( const std::string &kind, int size, unsigned int seed, int mode, int &built )
{
    Snap snap;
    Take ( snap );
    // A company that does not exist yet, so nothing the template creates collides with the world.
    char owner [64];
    snprintf ( owner, sizeof ( owner ), PersonKind ( kind ) ? "Tpl Parity Person %d" : "Tplparity Systems %d", size );
    // The personal computer template makes its owner's company itself; every other one needs it
    // (Computer::SetCompanyName asserts that it exists; the voice phone's callers make it first).
    if ( kind != "personal" ) {
        Company *c = new Company ();
        c->SetName ( owner );
        c->SetSize ( size );
        c->SetTYPE ( COMPANYTYPE_COMMERCIAL );
        c->SetGrowth ( 0 );
        c->SetAlignment ( 0 );
        game->GetWorld ()->CreateCompany ( c );
    }
    Snap made;
    Take ( made );

    int before = DataBuilds ();
    RiWorldTemplateForce ( mode );
    srand ( seed );
    Computer *comp = Call ( kind, owner );
    std::string out;
    if ( kind == "fileserver" ) {
        Computer *again = Call ( kind, owner );
        out += std::string ( "second_call=" ) + ( again == comp ? "same computer" : "another computer" ) + "\n";
    }
    RiWorldTemplateForce ( -1 );
    built = DataBuilds () - before;
    out += comp ? RiWorldDescribeComputer ( comp ) : std::string ( "computer=none\n" );
    out += DescribeAdded ( made );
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

std::string FirstDiff ( const std::string &a, const std::string &b, const char *la_name, const char *lb_name, int &count )
{
    std::vector<std::string> la = Lines ( a ), lb = Lines ( b );
    std::string out;
    count = 0;
    for ( size_t i = 0; i < la.size () || i < lb.size (); ++i ) {
        std::string x = i < la.size () ? la [i] : "<missing>";
        std::string y = i < lb.size () ? lb [i] : "<missing>";
        if ( x == y ) continue;
        if ( ++count > 4 ) continue;
        out += std::string ( "    " ) + la_name + ": " + Clip ( x, 220 ) + "\n";
        out += std::string ( "    " ) + lb_name + ": " + Clip ( y, 220 ) + "\n";
    }
    return out;
}

} // namespace

std::string RiWorldTemplateParity ( const std::string &args )
{
    if ( !game || !game->GetWorld () ) return "error: no game running\n";
    int seeds = 3;
    std::vector<std::string> kinds;
    size_t i = 0;
    while ( i < args.size () ) {
        while ( i < args.size () && args [i] == ' ' ) ++i;
        size_t j = i;
        while ( j < args.size () && args [j] != ' ' ) ++j;
        std::string w = args.substr ( i, j - i );
        i = j;
        if ( w.empty () ) continue;
        if ( w.compare ( 0, 6, "seeds=" ) == 0 ) { seeds = atoi ( w.c_str () + 6 ); continue; }
        bool known = false;
        for ( int k = 0; k < kNumKinds; ++k ) if ( w == kKinds [k] ) known = true;
        if ( !known ) return "error: unknown kind '" + w + "' (world template-parity [seeds=N] [kind ...])\n";
        kinds.push_back ( w );
    }
    if ( seeds < 1 ) seeds = 1;
    if ( seeds > 50 ) seeds = 50;
    if ( kinds.empty () ) for ( int k = 0; k < kNumKinds; ++k ) kinds.push_back ( kKinds [k] );

    unsigned int resume = (unsigned int) rand ();            // the rest of the game keeps a random sequence
    std::string out;
    int compared = 0, same = 0, differ = 0, unrepeatable = 0, notdata = 0;
    for ( size_t k = 0; k < kinds.size (); ++k ) {
        const std::string &kind = kinds [k];
        int ksame = 0, kdiff = 0;
        for ( int z = 0; z < kNumSizes; ++z ) {
            for ( int s = 1; s <= seeds; ++s ) {
                unsigned int seed = (unsigned int) ( s * 7919 + z * 31 + 1 );
                int b1 = 0, b2 = 0, b3 = 0, n = 0;
                std::string code = Run ( kind, kSizes [z], seed, 1, b1 );
                std::string data = Run ( kind, kSizes [z], seed, 0, b2 );
                std::string control = Run ( kind, kSizes [z], seed, 1, b3 );
                ++compared;
                if ( b1 != 0 || b3 != 0 || b2 < 1 ) {
                    ++notdata; ++kdiff;
                    out += F ( "NOT_FROM_DATA|%s|size=%d|seed=%u|data builds: code run %d, data run %d, control %d\n", kind.c_str (), kSizes [z], seed, b1, b2, b3 );
                    continue;
                }
                if ( control != code ) {
                    ++unrepeatable; ++kdiff;
                    out += F ( "UNREPEATABLE|%s|size=%d|seed=%u|the C++ run twice differs (undo incomplete)\n", kind.c_str (), kSizes [z], seed ) +
                           FirstDiff ( code, control, "code", "again", n );
                    continue;
                }
                if ( data != code ) {
                    std::string d = FirstDiff ( code, data, "code", "data", n );
                    ++differ; ++kdiff;
                    out += F ( "DIFF|%s|size=%d|seed=%u|lines=%d\n", kind.c_str (), kSizes [z], seed, n ) + d;
                    continue;
                }
                ++same; ++ksame;
            }
        }
        out += F ( "kind|%s|runs=%d|same=%d|differ=%d\n", kind.c_str (), ksame + kdiff, ksame, kdiff );
    }
    srand ( resume );
    bool pass = differ == 0 && unrepeatable == 0 && notdata == 0 && compared > 0;
    out += F ( "template-parity kinds=%d seeds=%d sizes=%d compared=%d same=%d differ=%d unrepeatable=%d not_from_data=%d result=%s\n",
               (int) kinds.size (), seeds, kNumSizes, compared, same, differ, unrepeatable, notdata, pass ? "PASS" : "FAIL" );
    return out;
}
