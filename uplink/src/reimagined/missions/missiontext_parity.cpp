// ReImagined (phase 2, mission texts): bot commands "mission texts" and "mission text-parity".
//
// text-parity checks that every vanilla mission kind posts exactly the same contract with its text
// from data/missiontexts/ as with the C++ text. Inside one process, after a world exists, for each
// kind and seed: srand (seed), generate with the C++ text, describe the mission (every text field,
// payment, difficulty, ratings, completion strings, links, codes, the next rand () value), undo it
// (remove the mission and whatever the generator created: files, a file server, accounts); then the
// same with the data text, then once more with the C++ text (a control: if that differs from the
// first run, the undo missed something and the check itself is wrong). Docs: docs/reimagined/BOT.md.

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
#include "world/world.h"
#include "world/vlocation.h"
#include "world/player.h"
#include "world/agent.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/bankaccount.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiontext.h"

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

// ---- world snapshot and undo ---------------------------------------------------

struct BankSnap
{
    DArray<Data *> files;
    DArray<int> fat;
    int records;
};

struct WorldSnap
{
    std::set<std::string> computers, locations;
    std::map<Computer *, BankSnap> banks;
    std::map<BankAccount *, std::pair<int, int> > balances;
};

std::vector<Computer *> AllComputers ()
{
    std::vector<Computer *> out;
    DArray<Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i ) if ( comps->ValidIndex ( i ) && comps->GetData ( i ) ) out.push_back ( comps->GetData ( i ) );
    delete comps;
    return out;
}

std::set<std::string> Keys ( DArray<char *> *a )
{
    std::set<std::string> out;
    for ( int i = 0; i < a->Size (); ++i ) if ( a->ValidIndex ( i ) && a->GetData ( i ) ) out.insert ( a->GetData ( i ) );
    delete a;
    return out;
}

void Take ( WorldSnap &s )
{
    s.computers = Keys ( game->GetWorld ()->computers.ConvertIndexToDArray () );
    s.locations = Keys ( game->GetWorld ()->locations.ConvertIndexToDArray () );
    std::vector<Computer *> comps = AllComputers ();
    for ( size_t c = 0; c < comps.size (); ++c ) {
        Computer *comp = comps [c];
        BankSnap &b = s.banks [comp];
        comp->databank.RiCopyTables ( b.files, b.fat );
        b.records = comp->recordbank.records.Size ();
        if ( comp->GetOBJECTID () == OID_BANKCOMPUTER ) {
            DArray<BankAccount *> *accs = ( (BankComputer *) comp )->accounts.ConvertToDArray ();
            for ( int i = 0; i < accs->Size (); ++i )
                if ( accs->ValidIndex ( i ) && accs->GetData ( i ) )
                    s.balances [accs->GetData ( i )] = std::make_pair ( accs->GetData ( i )->balance, accs->GetData ( i )->loan );
            delete accs;
        }
    }
}

void Restore ( const WorldSnap &s )
{
    World *w = game->GetWorld ();
    // Computers and locations the generator made (a file server for stolen files).
    std::set<std::string> now = Keys ( w->computers.ConvertIndexToDArray () );
    for ( std::set<std::string>::iterator it = now.begin (); it != now.end (); ++it ) {
        if ( s.computers.count ( *it ) ) continue;
        Computer *comp = w->GetComputer ( (char *) it->c_str () );
        w->computers.RemoveData ( it->c_str () );
        delete comp;
    }
    now = Keys ( w->locations.ConvertIndexToDArray () );
    for ( std::set<std::string>::iterator it = now.begin (); it != now.end (); ++it ) {
        if ( s.locations.count ( *it ) ) continue;
        VLocation *vl = w->GetVLocation ( (char *) it->c_str () );
        w->locations.RemoveData ( it->c_str () );
        delete vl;
    }
    // Files, records and balances of the computers that were there before.
    for ( std::map<Computer *, BankSnap>::const_iterator it = s.banks.begin (); it != s.banks.end (); ++it ) {
        Computer *comp = it->first;
        const BankSnap &b = it->second;
        DataBank &db = comp->databank;
        std::set<Data *> keep;
        for ( int i = 0; i < b.files.Size (); ++i ) if ( b.files.ValidIndex ( i ) ) keep.insert ( b.files.GetData ( i ) );
        for ( int i = 0; i < db.GetDataSize (); ++i ) {
            Data *d = db.GetDataFile ( i );
            if ( d && !keep.count ( d ) ) delete d;           // a file the generator added
        }
        db.RiRestoreTables ( b.files, b.fat );
        LList<Record *> &recs = comp->recordbank.records;
        while ( recs.Size () > b.records ) {
            int last = recs.Size () - 1;
            Record *r = recs.GetData ( last );
            recs.RemoveData ( last );
            delete r;
        }
    }
    for ( std::map<BankAccount *, std::pair<int, int> >::const_iterator it = s.balances.begin (); it != s.balances.end (); ++it ) {
        it->first->balance = it->second.first;
        it->first->loan = it->second.second;
    }
}

// ---- describing a mission --------------------------------------------------------

std::string Describe ( Mission *m )
{
    std::string out;
    out += F ( "type=%d\n", m->TYPE );
    out += "employer=" + Esc ( m->employer ) + "\n";
    out += "contact=" + Esc ( m->contact ) + "\n";
    out += F ( "payment=%d maxpayment=%d method=%d\n", m->payment, m->maxpayment, m->paymentmethod );
    out += F ( "difficulty=%d minrating=%d acceptrating=%d npcpriority=%d\n", m->difficulty, m->minuplinkrating, m->acceptrating,
               m->npcpriority ? 1 : 0 );
    out += "created=" + Esc ( m->createdate.GetLongString () ) + "\n";
    out += "due=" + std::string ( m->GetDueDate () ? Esc ( m->GetDueDate ()->GetLongString () ) : "<none>" ) + "\n";
    out += "completion=" + Esc ( m->completionA ) + "|" + Esc ( m->completionB ) + "|" + Esc ( m->completionC ) + "|" +
           Esc ( m->completionD ) + "|" + Esc ( m->completionE ) + "\n";
    out += "description=" + Esc ( m->description ) + "\n";
    out += "details=" + Esc ( m->GetDetails () ) + "\n";
    out += "fulldetails=" + Esc ( m->GetFullDetails () ) + "\n";
    out += "whysomuchmoney=" + Esc ( m->GetWhySoMuchMoney () ) + "\n";
    out += "howsecure=" + Esc ( m->GetHowSecure () ) + "\n";
    out += "whoisthetarget=" + Esc ( m->GetWhoIsTheTarget () ) + "\n";
    for ( int i = 0; i < m->links.Size (); ++i ) out += "link=" + Esc ( m->links.GetData ( i ) ) + "\n";
    DArray<char *> *ips = m->codes.ConvertIndexToDArray ();
    DArray<char *> *cds = m->codes.ConvertToDArray ();
    for ( int i = 0; i < ips->Size (); ++i )
        if ( ips->ValidIndex ( i ) ) out += "code=" + Esc ( ips->GetData ( i ) ) + " " + Esc ( cds->ValidIndex ( i ) ? cds->GetData ( i ) : NULL ) + "\n";
    delete ips;
    delete cds;
    return out;
}

// ---- generating one kind -----------------------------------------------------------

const char *kKinds [] = { "steal_single", "steal_all", "destroy_single", "destroy_all", "find_financial", "change_academic",
                          "change_social", "change_criminal", "frameuser", "traceuser", "payfine", "tracehacker",
                          "changeaccount", "removecomputer", "removeuser" };
const int kNumKinds = (int) ( sizeof ( kKinds ) / sizeof ( kKinds [0] ) );

Company *Employer ()
{
    for ( int i = 0; i < 40; ++i ) {
        Company *c = WorldGenerator::GetRandomCompany ();
        if ( c && strcmp ( c->name, "Uplink" ) != 0 && strcmp ( c->name, "Government" ) != 0 ) return c;
    }
    return NULL;
}

BankComputer *Bank ()
{
    Computer *c = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
    return c && c->GetOBJECTID () == OID_BANKCOMPUTER ? (BankComputer *) c : NULL;
}

Agent *NpcAgent ()
{
    for ( int i = 0; i < 10; ++i ) {
        Agent *a = WorldGenerator::GetRandomAgent ();
        if ( a && a != (Agent *) game->GetWorld ()->GetPlayer () && strcmp ( a->name, "PLAYER" ) != 0 ) return a;
    }
    return NULL;
}

// Returns the mission (posted on the BBS, except payfine) or NULL when this world gave no contract.
Mission *Generate ( const std::string &kind, bool &posted )
{
    posted = true;
    Company *employer = Employer ();
    if ( !employer ) return NULL;
    const int ISM = COMPUTER_TYPE_INTERNALSERVICESMACHINE;
    const int ALLF = COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_LAN;
    if ( kind == "steal_single" || kind == "destroy_single" ) {
        Computer *t = WorldGenerator::GetRandomLowSecurityComputer ( ISM );
        if ( !t ) return NULL;
        return kind == "steal_single" ? MissionGenerator::Generate_StealSingleFile ( employer, t )
                                      : MissionGenerator::Generate_DestroySingleFile ( employer, t );
    }
    if ( kind == "steal_all" || kind == "destroy_all" ) {
        Computer *t = WorldGenerator::GetRandomComputer ( ALLF );
        if ( !t ) return NULL;
        return kind == "steal_all" ? MissionGenerator::Generate_StealAllFiles ( employer, t )
                                   : MissionGenerator::Generate_DestroyAllFiles ( employer, t );
    }
    if ( kind == "find_financial" ) {
        BankComputer *b = Bank ();
        return b ? MissionGenerator::Generate_FindData_FinancialRecord ( employer, b ) : NULL;
    }
    if ( kind == "change_academic" ) return MissionGenerator::Generate_ChangeData_AcademicRecord ( employer );
    if ( kind == "change_social" )   return MissionGenerator::Generate_ChangeData_SocialSecurity ( employer );
    if ( kind == "change_criminal" ) return MissionGenerator::Generate_ChangeData_CriminalRecord ( employer );
#ifndef DEMOGAME
    if ( kind == "frameuser" ) {
        Person *p = WorldGenerator::GetRandomPerson ();
        if ( !p || p == (Person *) game->GetWorld ()->GetPlayer () || !p->localhost [0] ) return NULL;
        return MissionGenerator::Generate_FrameUser ( employer, p );
    }
    if ( kind == "traceuser" ) {
        BankComputer *s = Bank (), *t = Bank ();
        BankAccount *sa = s ? s->GetRandomAccount () : NULL;
        BankAccount *ta = t ? t->GetRandomAccount () : NULL;
        Agent *hacker = NpcAgent ();
        if ( !sa || !ta || !hacker ) return NULL;
        int amount = 1000 + 100 * NumberGenerator::RandomNumber ( 100 );
        return MissionGenerator::Generate_TraceUser_MoneyTransfer ( employer, s, t, sa, ta, amount, hacker );
    }
    if ( kind == "payfine" ) {
        posted = false;
        Date due;
        due.SetDate ( &game->GetWorld ()->date );
        due.AdvanceDay ( 7 );
        char reason [] = "You were found guilty of a test offence.";
        int amount = 1000 + 100 * NumberGenerator::RandomNumber ( 50 );
        return MissionGenerator::Generate_PayFine ( game->GetWorld ()->GetPlayer (), employer, amount, &due, reason );
    }
    if ( kind == "tracehacker" ) {
        Computer *hacked = WorldGenerator::GetRandomComputer ( ISM | COMPUTER_TYPE_CENTRALMAINFRAME );
        Agent *hacker = NpcAgent ();
        if ( !hacked || !hacker ) return NULL;
        return MissionGenerator::Generate_TraceHacker ( hacked, hacker );
    }
    if ( kind == "changeaccount" ) {
        BankComputer *s = Bank (), *t = Bank ();
        if ( !s || !t ) return NULL;
        return MissionGenerator::Generate_ChangeAccount ( employer, s, t );
    }
    if ( kind == "removecomputer" ) {
        Computer *t = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_CENTRALMAINFRAME );
        return t ? MissionGenerator::Generate_RemoveComputer ( employer, t ) : NULL;
    }
    if ( kind == "removeuser" ) return MissionGenerator::Generate_RemoveUser ( employer );
#endif
    return NULL;
}

// One run: generate with the given text mode, describe, undo. "" when nothing was generated.
std::string Run ( const std::string &kind, unsigned int seed, int mode )
{
    WorldSnap snap;
    Take ( snap );
    RiMissionTextForce ( mode );
    srand ( seed );
    bool posted = true;
    Mission *m = Generate ( kind, posted );
    std::string out;
    if ( m ) out = Describe ( m ) + F ( "rand_after=%d\n", rand () );
    RiMissionTextForce ( -1 );
    if ( m ) {
        CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
        if ( posted && cu ) {
            for ( int i = 0; i < cu->missions.Size (); ++i ) if ( cu->missions.GetData ( i ) == m ) { cu->missions.RemoveData ( i ); break; }
        }
        delete m;
    }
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

int Applied ()
{
    std::string report = RiMissionTextReport ();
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

std::string RiMissionTextParity ( const std::string &args )
{
    if ( !game || !game->GetWorld () || !game->GetWorld ()->GetPlayer () ) return "error: no game running";
    // Arguments: [seeds=N] [kind ...]
    int seeds = 4;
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
        if ( !known ) return "error: unknown kind '" + w + "' (mission text-parity [seeds=N] [kind ...])";
        kinds.push_back ( w );
    }
    if ( seeds < 1 ) seeds = 1;
    if ( seeds > 50 ) seeds = 50;
    if ( kinds.empty () ) for ( int k = 0; k < kNumKinds; ++k ) kinds.push_back ( kKinds [k] );

    RiMissionTextLoad ();
    int appliedbefore = Applied ();
    unsigned int resume = (unsigned int) rand ();                // the rest of the game keeps a random sequence
    std::string out;
    int compared = 0, same = 0, differ = 0, unrepeatable = 0, skipped = 0, datahits = 0;
    std::vector<std::string> never;
    for ( size_t k = 0; k < kinds.size (); ++k ) {
        const std::string &kind = kinds [k];
        int made = 0;
        for ( int s = 1; s <= seeds; ++s ) {
            // Some worlds give no contract for a seed (no target, the employer is the target...): try the next few.
            std::string code, data, control;
            unsigned int seed = 0;
            for ( int attempt = 0; attempt < 10 && code.empty (); ++attempt ) {
                seed = (unsigned int) ( s * 1000 + attempt );
                code = Run ( kind, seed, 1 );
            }
            if ( code.empty () ) { ++skipped; out += F ( "skip|%s|seed=%d|no contract in this world\n", kind.c_str (), s ); continue; }
            ++made;
            data = Run ( kind, seed, 0 );
            control = Run ( kind, seed, 1 );
            ++compared;
            int n = 0;
            if ( control != code ) {
                ++unrepeatable;
                out += F ( "UNREPEATABLE|%s|seed=%u|the C++ text run twice differs (undo incomplete)\n", kind.c_str (), seed ) + FirstDiff ( code, control, n );
                continue;
            }
            if ( data != code ) {
                std::string d = FirstDiff ( code, data, n );
                ++differ;
                out += F ( "DIFF|%s|seed=%u|lines=%d\n", kind.c_str (), seed, n ) + d;
                continue;
            }
            ++same;
            size_t d0 = code.find ( "description=" ), d1 = code.find ( '\n', d0 );
            std::string desc = d0 == std::string::npos ? "" : code.substr ( d0 + 12, d1 - d0 - 12 );
            out += F ( "same|%s|seed=%u|", kind.c_str (), seed ) + Clip ( desc, 60 ) + "\n";
        }
        if ( !made ) never.push_back ( kind );
    }
    srand ( resume );
    // How many fields the data really replaced (a check that passes because nothing came from data proves nothing).
    datahits = Applied () - appliedbefore;
    std::string nev;
    for ( size_t n = 0; n < never.size (); ++n ) nev += ( n ? "," : "" ) + never [n];
    bool pass = differ == 0 && unrepeatable == 0 && compared > 0 && datahits > 0;
    out += F ( "text-parity kinds=%d seeds=%d compared=%d same=%d differ=%d unrepeatable=%d skipped=%d data_fields=%d never=%s locale=%s result=%s\n",
               (int) kinds.size (), seeds, compared, same, differ, unrepeatable, skipped, datahits, nev.empty () ? "-" : nev.c_str (),
               UtGetLocale () ? UtGetLocale () : "?", pass ? "PASS" : "FAIL" );
    return out;
}

std::string RiMissionTextBot ( const std::string &args )
{
    std::string a = args;
    while ( !a.empty () && a [0] == ' ' ) a.erase ( 0, 1 );
    if ( a.compare ( 0, 6, "reload" ) == 0 ) { RiMissionTextReload (); return RiMissionTextReport (); }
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
        if ( w [2].empty () ) return "error: mission texts set <kind> <name> <index|-1> <text>";
        return RiMissionTextOverride ( w [0].c_str (), w [1].c_str (), atoi ( w [2].c_str () ), text.c_str () ) ? "set=1\n" : "error: no such text\n";
    }
    return RiMissionTextReport ();
}
