// ReImagined (phase 2, news texts): bot commands "news texts" and "news text-parity".
//
// text-parity checks that every news story NewsGenerator writes comes out exactly the same with its text
// from data/newstexts/ as with the C++ text. Inside one process, after a world exists, for each story
// kind, each variant the C++ can choose without a random number (the number of recent hacks, the file
// type, the arrested person's rating, files deleted or not) and each seed: srand (seed), call the
// NewsGenerator function with the C++ text, describe the story (headline, details, date, type, data1,
// data2, how many stories, computers, companies and people there are, the next rand () value), undo it
// (remove the story, put the recent-hack count and the rating back); then the same with the data text,
// then once more with the C++ text (a control: if that differs from the first run, the undo missed
// something and the check itself is wrong). The stock market hooks of the generator are suspended
// while it runs. Docs: docs/reimagined/BOT.md, docs/reimagined/MODDING.md ("News texts").

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <string>
#include <vector>

#include "app/serialise.h"
#include "game/game.h"
#include "world/world.h"
#include "world/agent.h"
#include "world/person.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/bot/bot.h"
#include "reimagined/localization/localization.h"
#include "reimagined/market/market_game.h"
#include "reimagined/news/newstext.h"

#include "mmgr.h"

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

std::string Esc ( const char *t )
{
    if ( !t ) return "<null>";
    std::string out;
    for ( const char *p = t; *p; ++p ) {
        if ( *p == '\n' ) out += "\\n";
        else if ( *p == '\r' ) out += "\\r";
        else if ( *p == '\\' ) out += "\\\\";
        else out += *p;
    }
    return out;
}

const char *kKinds [] = { "hacked_socialsecurity", "hacked_academic", "hacked_criminal", "hacked_bank",
                          "destroyed", "stolen", "deleted", "arrested" };
const int kNumKinds = (int) ( sizeof ( kKinds ) / sizeof ( kKinds [0] ) );
const char *kFileTypes [] = { "SCIENTIFIC", "CORPORATE", "CUSTOMER", "SOFTWARE" };

// One story to write: the kind, the variant (what the C++ decides without rand ()), the targets.
struct Case
{
    std::string kind, label;
    Computer *comp;
    Person *person;
    int hacks;              // recent hacks of comp while the story is written (-1 = leave as it is)
    int filetype;           // index into kFileTypes
    int rating;             // the arrested person's uplink rating
    bool flag;              // destroyed: files deleted; arrested: a computer is named
    Case () : comp ( NULL ), person ( NULL ), hacks ( -1 ), filetype ( 0 ), rating ( 0 ), flag ( false ) {}
};

CompanyUplink *Uplink () { return (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" ); }

Agent *NpcAgent ()
{
    for ( int i = 0; i < 20; ++i ) {
        Agent *a = WorldGenerator::GetRandomAgent ();
        if ( a && a != (Agent *) game->GetWorld ()->GetPlayer () && strcmp ( a->name, "PLAYER" ) != 0 ) return a;
    }
    return NULL;
}

Computer *CompanyComputer ( int type )
{
    for ( int i = 0; i < 20; ++i ) {
        Computer *c = WorldGenerator::GetRandomComputer ( type );
        if ( c && strcmp ( c->companyname, "Player" ) != 0 ) return c;
    }
    return NULL;
}

// The cases of one kind. Targets are chosen here, before any srand, so every run of a case writes about
// the same computer or person. A world without one (no bank, no agent) gives no case: 'why' says so.
std::vector<Case> Cases ( const std::string &kind, std::string &why )
{
    std::vector<Case> out;
    World *w = game->GetWorld ();
    if ( kind.compare ( 0, 7, "hacked_" ) == 0 ) {
        Computer *comp = NULL;
        if ( kind == "hacked_socialsecurity" ) comp = w->GetComputer ( (char *) "International Social Security Database" );
        else if ( kind == "hacked_academic" )  comp = w->GetComputer ( (char *) "International Academic Database" );
        else if ( kind == "hacked_criminal" )  comp = w->GetComputer ( (char *) "Global Criminal Database" );
        else comp = CompanyComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
        if ( !comp ) { why = "no such computer in this world"; return out; }
        for ( int h = 1; h <= 4; ++h ) {
            Case c; c.kind = kind; c.comp = comp; c.hacks = h;
            c.label = F ( "hacks=%d", h );
            out.push_back ( c );
        }
    }
    else if ( kind == "destroyed" ) {
        Computer *comp = CompanyComputer ( COMPUTER_TYPE_CENTRALMAINFRAME );
        if ( !comp ) { why = "no central mainframe in this world"; return out; }
        for ( int d = 0; d < 2; ++d ) {
            Case c; c.kind = kind; c.comp = comp; c.flag = d == 1;
            c.label = d ? "filesdeleted" : "shutdown";
            out.push_back ( c );
        }
    }
    else if ( kind == "stolen" || kind == "deleted" ) {
        Computer *comp = CompanyComputer ( COMPUTER_TYPE_CENTRALMAINFRAME );
        if ( !comp ) { why = "no central mainframe in this world"; return out; }
        int stages = kind == "stolen" ? 4 : 3;
        for ( int t = 0; t < 4; ++t ) for ( int h = 1; h <= stages; ++h ) {
            Case c; c.kind = kind; c.comp = comp; c.filetype = t; c.hacks = h;
            c.label = F ( "%s,hacks=%d", kFileTypes [t], h );
            out.push_back ( c );
        }
    }
    else if ( kind == "arrested" ) {
        Agent *agent = NpcAgent ();
        Computer *comp = CompanyComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
        if ( !agent ) { why = "no NPC agent in this world"; return out; }
        const int ratings [4] = { 0, 2, 7, 15 };            // civilian, amateur, experienced, demi-god
        for ( int r = 0; r < 4; ++r ) {
            Case c; c.kind = kind; c.person = agent; c.rating = ratings [r]; c.comp = comp; c.flag = ( r % 2 ) == 1 && comp;
            c.label = F ( "rating=%d%s", c.rating, c.flag ? ",computer" : "" );
            out.push_back ( c );
        }
    }
    return out;
}

void Write ( const Case &c, int seed )
{
    if ( c.kind.compare ( 0, 7, "hacked_" ) == 0 ) {
        AccessLog al;
        Date when;
        when.SetDate ( &game->GetWorld ()->date );
        when.AdvanceMinute ( -( seed % 97 ) );
        al.SetProperties ( &when, "128.0.0.1", "PLAYER" );
        NewsGenerator::ComputerHacked ( c.comp, &al );
    }
    else if ( c.kind == "destroyed" ) NewsGenerator::ComputerDestroyed ( c.comp, c.flag );
    else if ( c.kind == "stolen" ) NewsGenerator::AllFilesStolen ( c.comp, kFileTypes [c.filetype], 100 + 37 * ( seed % 50 ) );
    else if ( c.kind == "deleted" ) {
        char type [16];
        snprintf ( type, sizeof ( type ), "%s", kFileTypes [c.filetype] );
        NewsGenerator::AllFilesDeleted ( c.comp, type );
    }
    else if ( c.kind == "arrested" ) {
        char reason [] = "a test offence against the parity check";
        NewsGenerator::Arrested ( c.person, c.flag ? c.comp : NULL, reason );
    }
}

template <class T> int Count ( BTree<T> &t ) { DArray<T> *a = t.ConvertToDArray (); int n = a->NumUsed (); delete a; return n; }

std::string Describe ( News *n, CompanyUplink *cu )
{
    World *w = game->GetWorld ();
    std::string out;
    out += F ( "type=%d\n", n->NEWSTYPE );
    out += "date=" + Esc ( n->date.GetLongString () ) + "\n";
    out += "data1=" + Esc ( n->data1.c_str () ) + "\n";
    out += "data2=" + Esc ( n->data2.c_str () ) + "\n";
    out += "headline=" + Esc ( n->headline.c_str () ) + "\n";
    out += "details=" + Esc ( n->GetDetails () ) + "\n";
    out += F ( "stories=%d computers=%d companies=%d people=%d\n", cu->news.Size (), Count ( w->computers ), Count ( w->companies ),
               Count ( w->people ) );
    return out;
}

// One run: write the story with the given text mode, describe it, undo it. "" when no story was written.
std::string Run ( const Case &c, unsigned int seed, int mode )
{
    CompanyUplink *cu = Uplink ();
    if ( !cu ) return "";
    int delta = 0;
    if ( c.comp && c.hacks >= 0 ) { delta = c.hacks - c.comp->NumRecentHacks (); c.comp->AddToRecentHacks ( delta ); }
    int oldrating = c.person ? c.person->rating.uplinkrating : 0;
    if ( c.person ) c.person->rating.uplinkrating = c.rating;
    News *before = cu->news.Size () > 0 ? cu->news.GetData ( 0 ) : NULL;

    RiNewsTextForce ( mode );
    srand ( seed );
    Write ( c, (int) seed );
    News *story = cu->news.Size () > 0 ? cu->news.GetData ( 0 ) : NULL;
    if ( story == before ) story = NULL;                            // nothing posted
    std::string out;
    if ( story ) out = Describe ( story, cu ) + F ( "rand_after=%d\n", rand () );
    RiNewsTextForce ( -1 );

    if ( story ) { cu->news.RemoveData ( 0 ); delete story; }
    if ( c.person ) c.person->rating.uplinkrating = oldrating;
    if ( delta ) c.comp->AddToRecentHacks ( -delta );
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

int Applied ()
{
    std::string report = RiNewsTextReport ();
    size_t at = report.find ( "applied=" );
    return at == std::string::npos ? 0 : atoi ( report.c_str () + at + 8 );
}

std::string Clip ( const std::string &s, size_t n ) { return s.size () > n ? s.substr ( 0, n ) + "..." : s; }

std::string FirstDiff ( const std::string &a, const std::string &b, int &count )
{
    std::vector<std::string> la = Lines ( a ), lb = Lines ( b );
    std::string out;
    count = 0;
    for ( size_t i = 0; i < la.size () || i < lb.size (); ++i ) {
        std::string x = i < la.size () ? la [i] : "<missing>";
        std::string y = i < lb.size () ? lb [i] : "<missing>";
        if ( x == y ) continue;
        if ( ++count > 4 ) continue;
        size_t at = 0;
        while ( at < x.size () && at < y.size () && x [at] == y [at] ) ++at;
        size_t from = at > 40 ? at - 40 : 0;
        out += "    code: " + Clip ( x.substr ( from ), 200 ) + "\n";
        out += "    data: " + Clip ( y.substr ( from ), 200 ) + "\n";
    }
    return out;
}

}

std::string RiNewsTextParity ( const std::string &args )
{
    if ( !game || !game->GetWorld () || !game->GetWorld ()->GetPlayer () || !Uplink () ) return "error: no game running";
    // Arguments: [seeds=N] [kind ...]
    int seeds = 6;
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
        if ( !known ) return "error: unknown kind '" + w + "' (news text-parity [seeds=N] [kind ...])";
        kinds.push_back ( w );
    }
    if ( seeds < 1 ) seeds = 1;
    if ( seeds > 50 ) seeds = 50;
    bool all = kinds.empty ();
    if ( all ) for ( int k = 0; k < kNumKinds; ++k ) kinds.push_back ( kKinds [k] );

    RiNewsTextLoad ();
    RiNewsTextCoverageReset ();
    int appliedbefore = Applied ();
    unsigned int resume = (unsigned int) rand ();                // the rest of the game keeps a random sequence
    RiMarketSuspendHooks ( true );
    std::string out;
    int compared = 0, same = 0, differ = 0, unrepeatable = 0, skipped = 0;
    std::vector<std::string> never;
    for ( size_t k = 0; k < kinds.size (); ++k ) {
        const std::string &kind = kinds [k];
        std::string why;
        std::vector<Case> cases = Cases ( kind, why );
        if ( cases.empty () ) {
            ++skipped;
            never.push_back ( kind );
            out += "skip|" + kind + "|" + why + "\n";
            continue;
        }
        int made = 0;
        for ( size_t c = 0; c < cases.size (); ++c ) {
            for ( int s = 1; s <= seeds; ++s ) {
                unsigned int seed = (unsigned int) ( s * 7919 + 13 );
                std::string code = Run ( cases [c], seed, 1 );
                if ( code.empty () ) { ++skipped; out += F ( "skip|%s|%s|seed=%u|no story written\n", kind.c_str (), cases [c].label.c_str (), seed ); continue; }
                ++made;
                std::string data = Run ( cases [c], seed, 0 );
                std::string control = Run ( cases [c], seed, 1 );
                ++compared;
                int n = 0;
                if ( control != code ) {
                    ++unrepeatable;
                    out += F ( "UNREPEATABLE|%s|%s|seed=%u|the C++ text run twice differs (undo incomplete)\n", kind.c_str (),
                               cases [c].label.c_str (), seed ) + FirstDiff ( code, control, n );
                    continue;
                }
                if ( data != code ) {
                    std::string d = FirstDiff ( code, data, n );
                    ++differ;
                    out += F ( "DIFF|%s|%s|seed=%u|lines=%d\n", kind.c_str (), cases [c].label.c_str (), seed, n ) + d;
                    continue;
                }
                ++same;
                if ( s == 1 ) {
                    size_t h0 = code.find ( "headline=" ), h1 = code.find ( '\n', h0 );
                    std::string head = h0 == std::string::npos ? "" : code.substr ( h0 + 9, h1 - h0 - 9 );
                    out += F ( "same|%s|%s|", kind.c_str (), cases [c].label.c_str () ) + Clip ( head, 60 ) + "\n";
                }
            }
        }
        if ( !made ) never.push_back ( kind );
    }
    RiMarketSuspendHooks ( false );
    srand ( resume );
    // How many fields the data really replaced (a check that passes because nothing came from data proves nothing),
    // and which entries of the data were used at all.
    int datahits = Applied () - appliedbefore;
    int used = 0, total = 0;
    std::string unused;
    RiNewsTextCoverage ( used, total, unused );
    // Kinds with no data at all (file missing, removed by a mod) compare the C++ text with itself: say which.
    std::string report = RiNewsTextReport (), nodata;
    for ( size_t k = 0; k < kinds.size (); ++k )
        if ( report.find ( "kind|" + kinds [k] + "|" ) == std::string::npos ) nodata += ( nodata.empty () ? "" : "," ) + kinds [k];
    std::string nev;
    for ( size_t n = 0; n < never.size (); ++n ) nev += ( n ? "," : "" ) + never [n];
    bool pass = differ == 0 && unrepeatable == 0 && compared > 0 && datahits > 0;
    if ( !unused.empty () ) out += "unused|" + Clip ( unused, 2000 ) + "\n";
    out += F ( "text-parity kinds=%d seeds=%d compared=%d same=%d differ=%d unrepeatable=%d skipped=%d data_fields=%d entries=%d/%d never=%s nodata=%s locale=%s result=%s\n",
               (int) kinds.size (), seeds, compared, same, differ, unrepeatable, skipped, datahits, used, total, nev.empty () ? "-" : nev.c_str (), nodata.empty () ? "-" : nodata.c_str (),
               UtGetLocale () ? UtGetLocale () : "?", pass ? "PASS" : "FAIL" );
    return out;
}

std::string RiNewsTextBot ( const std::string &args )
{
    std::string a = args;
    while ( !a.empty () && a [0] == ' ' ) a.erase ( 0, 1 );
    if ( a.compare ( 0, 6, "reload" ) == 0 ) { RiNewsTextReload (); return RiNewsTextReport (); }
    // texts set <kind> <name> <index|-1> <text>: change one loaded text (tests; \n is a newline)
    if ( a.compare ( 0, 4, "set " ) == 0 ) {
        std::vector<std::string> w;
        size_t i = 4;
        for ( int n = 0; n < 3; ++n ) {
            while ( i < a.size () && a [i] == ' ' ) ++i;
            size_t j = i;
            while ( j < a.size () && a [j] != ' ' ) ++j;
            w.push_back ( a.substr ( i, j - i ) );
            i = j;
        }
        if ( i < a.size () ) ++i;
        std::string text;
        for ( ; i < a.size (); ++i ) {
            if ( a [i] == '\\' && i + 1 < a.size () && a [i + 1] == 'n' ) { text += '\n'; ++i; }
            else text += a [i];
        }
        if ( w [2].empty () ) return "error: news texts set <kind> <name> <index|-1> <text>";
        return RiNewsTextOverride ( w [0].c_str (), w [1].c_str (), atoi ( w [2].c_str () ), text.c_str () ) ? "set=1\n" : "error: no such text\n";
    }
    return RiNewsTextReport ();
}

// ---- bot command "news" ----------------------------------------------------------
//   news texts [reload | set <kind> <name> <index|-1> <text>]   story texts loaded from data/newstexts/
//   news text-parity [seeds=N] [kind ...]                      data texts give the same stories as the C++ texts

static std::string BotNews ( const std::string &args )
{
    std::string a = args;
    while ( !a.empty () && a [0] == ' ' ) a.erase ( 0, 1 );
    size_t sp = a.find ( ' ' );
    std::string sub = a.substr ( 0, sp );
    std::string rest = sp == std::string::npos ? "" : a.substr ( sp + 1 );
    if ( sub == "texts" )       return RiNewsTextBot ( rest );
    if ( sub == "text-parity" ) return RiNewsTextParity ( rest );
    return "news texts [reload|set <kind> <name> <index|-1> <text>]|text-parity [seeds=N] [kind ...]";
}

struct NewsBotRegistrar { NewsBotRegistrar () { RiBotRegisterCommand ( "news", BotNews ); } };
static NewsBotRegistrar g_newsBot;
