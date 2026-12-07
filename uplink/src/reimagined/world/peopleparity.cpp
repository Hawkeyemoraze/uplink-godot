// ReImagined (phase 2, people): bot commands "world people-parity [seeds=N] [kind ...]" and
// "world describe-people".
//
// people-parity checks that people and agents come out exactly the same from data/people/ as from the
// C++ (WorldGenerator::GeneratePerson / GenerateAgent, RecordGenerator, NameGenerator). Inside one
// process, for every kind, case and seed: empty the name lists (so they are loaded again, by the C++
// loader or from data), srand (seed), run the C++ path, describe everything the call created (the
// person or agent, every record on every computer, bank accounts and the logs added to other
// accounts, computers, locations, companies), the name lists and the next rand () value; undo all of
// it; the same with the data path; once more with the C++ path (a control: if that differs from the
// first run, the undo missed something). Kinds:
//   person, agent   the whole generator, once with the world date at WORLD_START_DATE (bank transfers
//                   are made up to the game start) and once at the current date
//   records         RecordGenerator::GenerateRecords for a test person of each age (both sides of
//                   every age threshold) and Uplink rating (0 = ordinary person, else agent tables)
//   player          RecordGenerator::GenerateRecords_Player
// Docs: docs/reimagined/BOT.md, MODDING.md ("People and agents"). Script: tools/ci/people-parity.sh.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/person.h"
#include "world/agent.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/bankaccount.h"
#include "world/computer/recordbank.h"
#include "world/computer/logbank.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/namegenerator.h"

#include "reimagined/world/peopledata.h"
#include "reimagined/world/worlddescribe.h"

namespace {

std::string F ( const char *fmt, ... )
{
    char buf [1024];
    va_list ap;
    va_start ( ap, fmt );
    vsnprintf ( buf, sizeof ( buf ), fmt, ap );
    va_end ( ap );
    return buf;
}

std::string Esc ( const char *s )
{
    std::string out;
    if ( !s ) return "(null)";
    for ( const char *p = s; *p; ++p ) {
        if ( *p == '\n' ) out += "\\n";
        else if ( *p == '\r' ) out += "\\r";
        else if ( *p == '\\' ) out += "\\\\";
        else out += *p;
    }
    return out;
}

template <class T> std::vector<T> Values ( BTree<T> &tree )
{
    std::vector<T> out;
    DArray<T> *a = tree.ConvertToDArray ();
    for ( int i = 0; i < a->Size (); ++i ) if ( a->ValidIndex ( i ) && a->GetData ( i ) ) out.push_back ( a->GetData ( i ) );
    delete a;
    return out;
}

template <class T> std::vector<std::pair<std::string, T> > Entries ( BTree<T> &tree )
{
    std::vector<std::pair<std::string, T> > out;
    DArray<char *> *keys = tree.ConvertIndexToDArray ();
    DArray<T> *values = tree.ConvertToDArray ();
    for ( int i = 0; i < values->Size (); ++i )
        if ( values->ValidIndex ( i ) && values->GetData ( i ) ) out.push_back ( std::make_pair ( std::string ( keys->GetData ( i ) ), values->GetData ( i ) ) );
    delete keys;
    delete values;
    return out;
}

// ---- descriptions ------------------------------------------------------------------------------

std::string DescribeRecord ( Record *r )
{
    std::string out;
    std::vector<std::pair<std::string, char *> > f = Entries ( r->fields );
    for ( size_t i = 0; i < f.size (); ++i ) out += Esc ( f [i].first.c_str () ) + ":" + Esc ( f [i].second ) + "; ";
    return out;
}

std::string DescribeLog ( AccessLog *l )
{
    if ( !l ) return "none";
    return Esc ( l->fromip ) + " | " + Esc ( l->fromname ) + " | " + Esc ( l->data1 ) + " | " + Esc ( l->data2 ) + " | " + Esc ( l->data3 ) +
           " | " + Esc ( l->date.GetLongString () ) + F ( " | type %d suspicious %d", l->TYPE, l->SUSPICIOUS );
}

std::string DescribeAccount ( const std::string &k, BankAccount *a, int fromlog )
{
    std::string out = F ( "%s=owner %s password %s security %d number %d balance %d loan %d logs %d\n", k.c_str (), Esc ( a->name ).c_str (),
                          Esc ( a->password ).c_str (), a->security, a->accountnumber, a->balance, a->loan, a->log.logs.Size () );
    for ( int i = fromlog; i < a->log.logs.Size (); ++i )
        out += F ( "%s.log[%d]=", k.c_str (), i ) + ( a->log.logs.ValidIndex ( i ) ? DescribeLog ( a->log.logs.GetData ( i ) ) : std::string ( "none" ) ) + "\n";
    return out;
}

std::string DescribePerson ( Person *p )
{
    std::string k = std::string ( "person[" ) + p->name + "]";
    std::string out;
    out += F ( "%s=age %d photo %d voice %d localhost %s remotehost %s phone %s targetable %d status %d\n", k.c_str (), p->age, p->photoindex,
               p->voiceindex, p->localhost.c_str (), p->remotehost.c_str (), p->phonenumber.c_str (), (int) p->istargetable, p->GetStatus () );
    out += F ( "%s.rating=uplink %d score %d neuromancer %d score %d credit %d\n", k.c_str (), p->rating.uplinkrating, p->rating.uplinkscore,
               p->rating.neuromancerrating, p->rating.neuromancerscore, p->rating.creditrating );
    out += F ( "%s.class=%d\n", k.c_str (), p->GetOBJECTID () );
    if ( p->GetOBJECTID () == OID_AGENT ) out += k + ".handle=" + Esc ( ( (Agent *) p )->handle ) + "\n";
    for ( int i = 0; i < p->accounts.Size (); ++i ) if ( p->accounts.ValidIndex ( i ) ) out += F ( "%s.account[%d]=%s\n", k.c_str (), i, p->accounts.GetData ( i ) );
    out += F ( "%s.messages=%d current_account=%d\n", k.c_str (), p->messages.Size (), p->currentaccount );
    return out;
}

// ---- snapshot and undo -------------------------------------------------------------------------

struct BankSnap { int previousaccno; std::set<void *> accounts; };

struct Snap
{
    std::set<void *> people, computers, locations, companies;
    std::map<Computer *, std::set<void *> > records;
    std::map<BankComputer *, BankSnap> banks;
    std::map<BankAccount *, int> logs;
};

template <class T> std::set<void *> Pointers ( BTree<T> &tree )
{
    std::set<void *> out;
    std::vector<T> v = Values ( tree );
    for ( size_t i = 0; i < v.size (); ++i ) out.insert ( (void *) v [i] );
    return out;
}

void Take ( Snap &s )
{
    World *w = game->GetWorld ();
    s.people = Pointers ( w->people );
    s.computers = Pointers ( w->computers );
    s.locations = Pointers ( w->locations );
    s.companies = Pointers ( w->companies );
    s.records.clear (); s.banks.clear (); s.logs.clear ();
    std::vector<Computer *> comps = Values ( w->computers );
    for ( size_t c = 0; c < comps.size (); ++c ) {
        std::set<void *> &recs = s.records [comps [c]];
        for ( int i = 0; i < comps [c]->recordbank.records.Size (); ++i ) recs.insert ( (void *) comps [c]->recordbank.records.GetData ( i ) );
        if ( comps [c]->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
        BankComputer *bank = (BankComputer *) comps [c];
        BankSnap &b = s.banks [bank];
        b.previousaccno = bank->RiPreviousAccNo ();
        std::vector<BankAccount *> accs = Values ( bank->accounts );
        for ( size_t a = 0; a < accs.size (); ++a ) { b.accounts.insert ( (void *) accs [a] ); s.logs [accs [a]] = accs [a]->log.logs.Size (); }
    }
}

template <class T> void RemoveAdded ( BTree<T> &tree, const std::set<void *> &before )
{
    std::vector<std::pair<std::string, T> > all = Entries ( tree );
    for ( size_t i = 0; i < all.size (); ++i ) {
        if ( before.count ( (void *) all [i].second ) ) continue;
        tree.RemoveData ( all [i].first.c_str (), all [i].second );     // by key and pointer: a duplicate name stays
        delete all [i].second;
    }
}

void TrimLogs ( DArray<AccessLog *> &logs, int size )
{
    for ( int i = size; i < logs.Size (); ++i ) if ( logs.ValidIndex ( i ) ) delete logs.GetData ( i );
    if ( logs.Size () > size ) logs.SetSize ( size );
}

void Restore ( const Snap &s )
{
    World *w = game->GetWorld ();
    RemoveAdded ( w->people, s.people );
    for ( std::map<Computer *, std::set<void *> >::const_iterator it = s.records.begin (); it != s.records.end (); ++it ) {
        LList<Record *> &recs = it->first->recordbank.records;
        for ( int i = recs.Size () - 1; i >= 0; --i ) {
            Record *r = recs.GetData ( i );
            if ( it->second.count ( (void *) r ) ) continue;
            recs.RemoveData ( i );
            delete r;
        }
    }
    for ( std::map<BankComputer *, BankSnap>::const_iterator it = s.banks.begin (); it != s.banks.end (); ++it ) {
        RemoveAdded ( it->first->accounts, it->second.accounts );
        it->first->RiSetPreviousAccNo ( it->second.previousaccno );
    }
    for ( std::map<BankAccount *, int>::const_iterator it = s.logs.begin (); it != s.logs.end (); ++it ) {
        TrimLogs ( it->first->log.logs, it->second );
        TrimLogs ( it->first->log.internallogs, it->second );
    }
    RemoveAdded ( w->computers, s.computers );
    RemoveAdded ( w->locations, s.locations );
    RemoveAdded ( w->companies, s.companies );
}

std::string DescribeAdded ( const Snap &s )
{
    World *w = game->GetWorld ();
    std::string out;
    std::vector<std::pair<std::string, Person *> > people = Entries ( w->people );
    for ( size_t i = 0; i < people.size (); ++i ) if ( !s.people.count ( (void *) people [i].second ) ) out += DescribePerson ( people [i].second );
    // Records: on computers that existed before (the databases, banks) and on new ones.
    std::vector<std::pair<std::string, Computer *> > comps = Entries ( w->computers );
    for ( size_t c = 0; c < comps.size (); ++c ) {
        Computer *comp = comps [c].second;
        std::map<Computer *, std::set<void *> >::const_iterator had = s.records.find ( comp );
        if ( had == s.records.end () ) { out += "created.computer=" + comps [c].first + "\n" + RiWorldDescribeComputer ( comp ); continue; }
        for ( int i = 0; i < comp->recordbank.records.Size (); ++i ) {
            Record *r = comp->recordbank.records.GetData ( i );
            if ( !had->second.count ( (void *) r ) ) out += F ( "record[%s][%d]=", comps [c].first.c_str (), i ) + DescribeRecord ( r ) + "\n";
        }
        if ( comp->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
        BankComputer *bank = (BankComputer *) comp;
        std::map<BankComputer *, BankSnap>::const_iterator b = s.banks.find ( bank );
        std::vector<std::pair<std::string, BankAccount *> > accs = Entries ( bank->accounts );
        for ( size_t a = 0; a < accs.size (); ++a ) {
            std::string k = "account[" + comps [c].first + "][" + accs [a].first + "]";
            if ( b == s.banks.end () || !b->second.accounts.count ( (void *) accs [a].second ) ) out += DescribeAccount ( k, accs [a].second, 0 );
            else {
                std::map<BankAccount *, int>::const_iterator l = s.logs.find ( accs [a].second );
                if ( l != s.logs.end () && accs [a].second->log.logs.Size () != l->second ) out += DescribeAccount ( k + ".new_logs", accs [a].second, l->second );
            }
        }
        if ( b != s.banks.end () && b->second.previousaccno != bank->RiPreviousAccNo () )
            out += F ( "bank[%s].previous_account=%d\n", comps [c].first.c_str (), bank->RiPreviousAccNo () );
    }
    std::vector<std::pair<std::string, VLocation *> > locs = Entries ( w->locations );
    for ( size_t i = 0; i < locs.size (); ++i )
        if ( !s.locations.count ( (void *) locs [i].second ) )
            out += F ( "created.location=%s at %d,%d listed %d computer %s\n", locs [i].first.c_str (), locs [i].second->x, locs [i].second->y,
                       (int) locs [i].second->listed, locs [i].second->computer.c_str () );
    std::vector<std::pair<std::string, Company *> > cos = Entries ( w->companies );
    for ( size_t i = 0; i < cos.size (); ++i )
        if ( !s.companies.count ( (void *) cos [i].second ) )
            out += F ( "created.company=%s type %d size %d growth %d alignment %d\n", cos [i].first.c_str (), cos [i].second->TYPE,
                       cos [i].second->size, cos [i].second->growth, cos [i].second->alignment );
    return out;
}

// ---- name lists: saved once, emptied before every run, put back at the end ------------------------

const char *kLists [3] = { "forenames", "surnames", "agent_handles" };
int g_detail = 4;                     // differing lines shown per comparison (detail=N)

void ClearList ( LList<char *> &l )
{
    for ( int i = 0; i < l.Size (); ++i ) if ( l.ValidIndex ( i ) ) delete [] l.GetData ( i );
    l.Empty ();
}

std::vector<std::string> SaveList ( LList<char *> &l )
{
    std::vector<std::string> out;
    for ( int i = 0; i < l.Size (); ++i ) out.push_back ( l.ValidIndex ( i ) && l.GetData ( i ) ? l.GetData ( i ) : "" );
    return out;
}

void PutList ( LList<char *> &l, const std::vector<std::string> &v )
{
    ClearList ( l );
    for ( size_t i = 0; i < v.size (); ++i ) {
        char *c = new char [ v [i].size () + 1 ];
        memcpy ( c, v [i].c_str (), v [i].size () + 1 );
        l.PutData ( c );
    }
}

std::string DescribeLists ()
{
    std::string out;
    for ( int i = 0; i < 3; ++i ) {
        LList<char *> &l = *RiPeopleNames::List ( kLists [i] );
        out += F ( "names.%s=%d", kLists [i], l.Size () );
        if ( l.Size () > 0 ) out += F ( " first %s last %s", l.GetData ( 0 ), l.GetData ( l.Size () - 1 ) );
        out += "\n";
    }
    return out;
}

// ---- one run -----------------------------------------------------------------------------------

const char *kKinds [] = { "person", "agent", "records", "player" };
const int kNumKinds = 4;

// records: every age threshold (college 16, other qualifications above 18, degree 21, convictions age / 10)
// with Uplink rating 0 (ordinary person tables) and above 0 (agent tables).
const int kAges [] = { 5, 15, 16, 18, 19, 20, 21, 22, 35, 61 };
const int kNumAges = (int) ( sizeof ( kAges ) / sizeof ( kAges [0] ) );
const int kRatings [] = { 0, 6 };
const int kNumRatings = 2;

int NumCases ( const std::string &kind )
{
    if ( kind == "person" || kind == "agent" ) return 2;            // world start date, current date
    if ( kind == "records" ) return kNumAges * kNumRatings;
    return 1;
}

std::string CaseName ( const std::string &kind, int c )
{
    if ( kind == "person" || kind == "agent" ) return c == 0 ? "date=world_start" : "date=now";
    if ( kind == "records" ) return F ( "age=%d rating=%d", kAges [c / kNumRatings], kRatings [c % kNumRatings] );
    return "player";
}

// mode 1: C++, 0: data. 'built' gets how many things the data path built during the call.
std::string Run ( const std::string &kind, int c, unsigned int seed, int mode, int &built )
{
    World *w = game->GetWorld ();
    Date saved;
    saved.SetDate ( &w->date );
    bool start = ( kind == "records" || kind == "player" || c == 0 );
    if ( start ) w->date.SetDate ( WORLD_START_DATE );

    Snap snap;
    Take ( snap );
    for ( int i = 0; i < 3; ++i ) ClearList ( *RiPeopleNames::List ( kLists [i] ) );

    char name [64] = "";
    if ( kind == "records" || kind == "player" ) {
        // A test person, made here (the same in every run), whose records are generated.
        snprintf ( name, sizeof ( name ), kind == "player" ? "Ppl Parity Player" : "Ppl Parity Person %d", c );
        Person *p = new Person ();
        p->SetName ( name );
        p->SetAge ( kind == "records" ? kAges [c / kNumRatings] : 30 );
        p->rating.SetUplinkRating ( kind == "records" ? kRatings [c % kNumRatings] : 0 );
        w->CreatePerson ( p );
    }

    int before = RiPeopleDataBuilds ();
    RiPeopleForce ( mode );
    srand ( seed );
    std::string out;
    if ( kind == "person" ) {
        Person *p = WorldGenerator::GeneratePerson ();
        out += std::string ( "returned=" ) + ( p ? p->name.c_str () : "none" ) + "\n";
    }
    else if ( kind == "agent" ) {
        Agent *a = WorldGenerator::GenerateAgent ();
        out += std::string ( "returned=" ) + ( a ? a->name.c_str () : "none" ) + "\n";
    }
    else if ( kind == "records" ) RecordGenerator::GenerateRecords ( name );
    else RecordGenerator::GenerateRecords_Player ( name );
    RiPeopleForce ( -1 );
    built = RiPeopleDataBuilds () - before;

    out += DescribeAdded ( snap );
    out += DescribeLists ();
    out += F ( "rand_after=%d\n", rand () );
    Restore ( snap );
    for ( int i = 0; i < 3; ++i ) ClearList ( *RiPeopleNames::List ( kLists [i] ) );
    w->date.SetDate ( &saved );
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

std::string FirstDiff ( const std::string &a, const std::string &b, const char *na, const char *nb, int &count )
{
    std::vector<std::string> la = Lines ( a ), lb = Lines ( b );
    std::string out;
    count = 0;
    for ( size_t i = 0; i < la.size () || i < lb.size (); ++i ) {
        std::string x = i < la.size () ? la [i] : "<missing>";
        std::string y = i < lb.size () ? lb [i] : "<missing>";
        if ( x == y ) continue;
        if ( ++count > g_detail ) continue;
        out += std::string ( "    " ) + na + ": " + Clip ( x, 220 ) + "\n";
        out += std::string ( "    " ) + nb + ": " + Clip ( y, 220 ) + "\n";
    }
    return out;
}

} // namespace

std::string RiPeopleParity ( const std::string &args )
{
    if ( !game || !game->GetWorld () ) return "error: no game running\n";
    int seeds = 3;
    g_detail = 4;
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
        if ( w.compare ( 0, 7, "detail=" ) == 0 ) { g_detail = atoi ( w.c_str () + 7 ); continue; }
        bool known = false;
        for ( int k = 0; k < kNumKinds; ++k ) if ( w == kKinds [k] ) known = true;
        if ( !known ) return "error: unknown kind '" + w + "' (world people-parity [seeds=N] [detail=N] [person|agent|records|player ...])\n";
        kinds.push_back ( w );
    }
    if ( seeds < 1 ) seeds = 1;
    if ( seeds > 50 ) seeds = 50;
    if ( g_detail < 1 ) g_detail = 4;
    if ( kinds.empty () ) for ( int k = 0; k < kNumKinds; ++k ) kinds.push_back ( kKinds [k] );

    unsigned int resume = (unsigned int) rand ();            // the rest of the game keeps a random sequence
    std::vector<std::string> saved [3];
    for ( int l = 0; l < 3; ++l ) saved [l] = SaveList ( *RiPeopleNames::List ( kLists [l] ) );

    std::string out;
    int compared = 0, same = 0, differ = 0, unrepeatable = 0, notdata = 0;
    for ( size_t k = 0; k < kinds.size (); ++k ) {
        const std::string &kind = kinds [k];
        int ksame = 0, kdiff = 0;
        for ( int c = 0; c < NumCases ( kind ); ++c ) {
            for ( int s = 1; s <= seeds; ++s ) {
                unsigned int seed = (unsigned int) ( s * 7919 + c * 31 + (int) k * 7 + 1 );
                int b1 = 0, b2 = 0, b3 = 0, n = 0;
                std::string code = Run ( kind, c, seed, 1, b1 );
                std::string data = Run ( kind, c, seed, 0, b2 );
                std::string control = Run ( kind, c, seed, 1, b3 );
                std::string where = F ( "%s|%s|seed=%u", kind.c_str (), CaseName ( kind, c ).c_str (), seed );
                ++compared;
                if ( b1 != 0 || b3 != 0 || b2 < 1 ) {
                    ++notdata; ++kdiff;
                    out += F ( "NOT_FROM_DATA|%s|data builds: code run %d, data run %d, control %d\n", where.c_str (), b1, b2, b3 );
                    continue;
                }
                if ( control != code ) {
                    ++unrepeatable; ++kdiff;
                    out += F ( "UNREPEATABLE|%s|the C++ run twice differs (undo incomplete)\n", where.c_str () ) + FirstDiff ( code, control, "code", "again", n );
                    continue;
                }
                if ( data != code ) {
                    std::string d = FirstDiff ( code, data, "code", "data", n );
                    ++differ; ++kdiff;
                    out += F ( "DIFF|%s|lines=%d\n", where.c_str (), n ) + d;
                    continue;
                }
                ++same; ++ksame;
            }
        }
        out += F ( "kind|%s|runs=%d|same=%d|differ=%d\n", kind.c_str (), ksame + kdiff, ksame, kdiff );
    }
    for ( int l = 0; l < 3; ++l ) PutList ( *RiPeopleNames::List ( kLists [l] ), saved [l] );
    srand ( resume );
    bool pass = differ == 0 && unrepeatable == 0 && notdata == 0 && compared > 0;
    out += F ( "people-parity kinds=%d seeds=%d compared=%d same=%d differ=%d unrepeatable=%d not_from_data=%d result=%s\n",
               (int) kinds.size (), seeds, compared, same, differ, unrepeatable, notdata, pass ? "PASS" : "FAIL" );
    return out;
}

std::string RiPeopleDescribeAll ()
{
    if ( !game || !game->GetWorld () ) return "error: no game running\n";
    World *w = game->GetWorld ();
    std::string out;
    std::vector<Person *> people = Values ( w->people );
    for ( size_t i = 0; i < people.size (); ++i ) out += DescribePerson ( people [i] );
    std::vector<std::pair<std::string, Computer *> > comps = Entries ( w->computers );
    for ( size_t c = 0; c < comps.size (); ++c ) {
        Computer *comp = comps [c].second;
        for ( int i = 0; i < comp->recordbank.records.Size (); ++i )
            out += F ( "record[%s][%d]=", comps [c].first.c_str (), i ) + DescribeRecord ( comp->recordbank.records.GetData ( i ) ) + "\n";
        if ( comp->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
        std::vector<std::pair<std::string, BankAccount *> > accs = Entries ( ( (BankComputer *) comp )->accounts );
        for ( size_t a = 0; a < accs.size (); ++a ) out += DescribeAccount ( "account[" + comps [c].first + "][" + accs [a].first + "]", accs [a].second, 0 );
    }
    return out;
}
