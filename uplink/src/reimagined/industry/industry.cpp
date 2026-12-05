// ReImagined (parody companies): industries, industry-driven contracts. See industry.h.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/industry/industry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/market/market.h"
#include "reimagined/missions/missionhooks.h"
#include "reimagined/missions/missiontwists.h"

#include "mmgr.h"

namespace {

struct Asset { std::string file, text; };
struct News  { std::string headline, body; };

struct Industry
{
    std::string id, name, about, sector;
    std::map<std::string, double> bias;
    std::vector<Asset> assets;
    std::vector<std::string> client;
    std::vector<News> news;
};

std::vector<Industry>               g_industries;
std::map<std::string, std::string>  g_company;          // company name -> industry id
std::vector<std::string>            g_companyOrder;
bool                                g_loaded = false;

void ReadStrings ( const RiJson *arr, std::vector<std::string> &out )
{
    if ( !arr || !arr->IsArray () ) return;
    for ( size_t i = 0; i < arr->items.size (); ++i )
        if ( arr->items [i].IsString () ) out.push_back ( RiUtf8ToLatin1 ( arr->items [i].string ) );
}

void IndustryFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    const RiJson *list = root.Get ( "industries" );
    if ( !list || !list->IsArray () ) return;
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &j = list->items [i];
        if ( !j.IsObject () ) continue;
        std::string id = j.GetString ( "id", "" );
        if ( id.empty () ) { printf ( "DATA : %s line %d: industry without an id (skipped)\n", source.c_str (), j.line ); continue; }

        size_t at = g_industries.size ();
        for ( size_t k = 0; k < g_industries.size (); ++k ) if ( g_industries [k].id == id ) at = k;
        if ( j.GetBool ( "remove", false ) ) { if ( at < g_industries.size () ) g_industries.erase ( g_industries.begin () + at ); continue; }
        if ( at == g_industries.size () ) { g_industries.push_back ( Industry () ); g_industries [at].id = id; }
        Industry &in = g_industries [at];

        if ( j.Has ( "name" ) )   in.name   = RiUtf8ToLatin1 ( j.GetString ( "name", "" ) );
        if ( j.Has ( "about" ) )  in.about  = RiUtf8ToLatin1 ( j.GetString ( "about", "" ) );
        if ( j.Has ( "sector" ) ) in.sector = j.GetString ( "sector", "" );

        if ( const RiJson *b = j.Get ( "bias" ) ) {
            if ( b->IsObject () )
                for ( size_t m = 0; m < b->members.size (); ++m )
                    if ( b->members [m].second.IsNumber () ) in.bias [b->members [m].first] = b->members [m].second.number;
        }
        if ( const RiJson *a = j.Get ( "assets" ) ) {
            if ( a->IsArray () ) {
                in.assets.clear ();
                for ( size_t m = 0; m < a->items.size (); ++m ) {
                    Asset as;
                    as.file = a->items [m].GetString ( "file", "" );
                    as.text = RiUtf8ToLatin1 ( a->items [m].GetString ( "text", "" ) );
                    if ( !as.file.empty () && !as.text.empty () && as.file.size () < 40 ) in.assets.push_back ( as );
                }
            }
        }
        if ( const RiJson *c = j.Get ( "client" ) ) { in.client.clear (); ReadStrings ( c, in.client ); }
        if ( const RiJson *n = j.Get ( "news" ) ) {
            if ( n->IsArray () ) {
                in.news.clear ();
                for ( size_t m = 0; m < n->items.size (); ++m ) {
                    News ne;
                    ne.headline = RiUtf8ToLatin1 ( n->items [m].GetString ( "headline", "" ) );
                    ne.body     = RiUtf8ToLatin1 ( n->items [m].GetString ( "body", "" ) );
                    if ( !ne.headline.empty () ) in.news.push_back ( ne );
                }
            }
        }
    }
}

void CompanyFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    const RiJson *list = root.Get ( "companies" );
    if ( !list || !list->IsArray () ) return;
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &j = list->items [i];
        if ( !j.IsObject () || !j.Has ( "industry" ) ) continue;
        std::string name = RiUtf8ToLatin1 ( j.GetString ( "name", "" ) );
        if ( name.empty () ) continue;
        if ( g_company.find ( name ) == g_company.end () ) g_companyOrder.push_back ( name );
        g_company [name] = j.GetString ( "industry", "" );
    }
}

void Load ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    RiForEachDataFile ( "data/industries/", IndustryFile, NULL );
    RiForEachDataFile ( "data/companies/",  CompanyFile,  NULL );
}

const Industry *Find ( const char *id )
{
    Load ();
    if ( !id ) return NULL;
    for ( size_t i = 0; i < g_industries.size (); ++i ) if ( g_industries [i].id == id ) return &g_industries [i];
    return NULL;
}

const Industry *OfCompany ( const char *company )
{
    Load ();
    if ( !company ) return NULL;
    std::map<std::string, std::string>::const_iterator it = g_company.find ( company );
    return it == g_company.end () ? NULL : Find ( it->second.c_str () );
}

// Locale-aware text from the data: key is built from the industry id.
const char *Tr ( const Industry &in, const char *what, size_t index, const std::string &english )
{
    char key [128];
    snprintf ( key, sizeof ( key ), "industry.%s.%s.%d", in.id.c_str (), what, (int) index );
    return UT ( key, english.c_str () );
}

std::string Fill ( const std::string &tmpl, const char *company, const char *industry, const char *asset )
{
    std::string out;
    for ( size_t i = 0; i < tmpl.size (); ) {
        if ( tmpl [i] == '{' ) {
            size_t e = tmpl.find ( '}', i );
            if ( e != std::string::npos ) {
                std::string t = tmpl.substr ( i + 1, e - i - 1 );
                const char *v = t == "company" ? company : t == "industry" ? industry : t == "asset" ? asset : NULL;
                if ( v ) { out += v; i = e + 1; continue; }
            }
        }
        out += tmpl [i++];
    }
    return out;
}

std::string Lower ( const std::string &s )
{
    std::string r = s;
    for ( size_t i = 0; i < r.size (); ++i ) if ( r [i] >= 'A' && r [i] <= 'Z' ) r [i] = (char) ( r [i] + 32 );
    return r;
}

int SectorFromName ( const std::string &name )
{
    std::string n = Lower ( name );
    for ( int s = 0; s < RI_SECTOR_COUNT; ++s )
        if ( Lower ( RiMarket::SectorName ( s ) ) == n ) return s;
    if ( n == "tech" ) return RI_SECTOR_TECH;
    return -1;
}

} // namespace

// ---- queries -------------------------------------------------------------------

const char *RiIndustryOf ( const char *companyname )
{
    const Industry *in = OfCompany ( companyname );
    return in ? in->id.c_str () : "";
}

const char *RiIndustryNameOf ( const char *companyname )
{
    const Industry *in = OfCompany ( companyname );
    return in ? Tr ( *in, "name", 0, in->name ) : "";
}

const char *RiIndustryAboutOf ( const char *companyname )
{
    const Industry *in = OfCompany ( companyname );
    return in ? Tr ( *in, "about", 0, in->about ) : "";
}

int RiIndustrySectorOf ( const char *companyname )
{
    const Industry *in = OfCompany ( companyname );
    return in ? SectorFromName ( in->sector ) : -1;
}

int RiIndustryCount ()        { Load (); return (int) g_industries.size (); }
int RiIndustryCompanyCount () { Load (); return (int) g_company.size (); }

int RiIndustryMemberCount ( const char *industryid )
{
    Load ();
    int n = 0;
    for ( size_t i = 0; i < g_companyOrder.size (); ++i ) if ( g_company [g_companyOrder [i]] == ( industryid ? industryid : "" ) ) ++n;
    return n;
}

const char *RiIndustryMember ( const char *industryid, int index )
{
    Load ();
    int n = 0;
    for ( size_t i = 0; i < g_companyOrder.size (); ++i )
        if ( g_company [g_companyOrder [i]] == ( industryid ? industryid : "" ) && n++ == index ) return g_companyOrder [i].c_str ();
    return NULL;
}

bool RiIndustryRandomNews ( const char *companyname, std::string &headline, std::string &body )
{
    const Industry *in = OfCompany ( companyname );
    if ( !in || in->news.empty () ) return false;
    size_t k = (size_t) NumberGenerator::RandomNumber ( (int) in->news.size () );
    const char *nm = RiIndustryNameOf ( companyname );
    std::string lowname = Lower ( nm );
    headline = Fill ( Tr ( *in, "news.headline", k, in->news [k].headline ), companyname, lowname.c_str (), "" );
    body     = Fill ( Tr ( *in, "news.body",     k, in->news [k].body ),     companyname, lowname.c_str (), "" );
    return true;
}

extern int ( *g_riIndustrySectorHook ) ( const char *name );
static struct IndustrySectorHookInstaller { IndustrySectorHookInstaller () { g_riIndustrySectorHook = RiIndustrySectorOf; } } s_sectorHook;

// ---- contracts: who posts what ---------------------------------------------------

// An oil company posts more clean-up (and cover-up) jobs, a chipmaker more design theft, ...
static double IndustryWeight ( const RiMissionOffer &o, void * )
{
    const Industry *in = o.employer ? OfCompany ( o.employer->name ) : NULL;
    if ( !in || !o.id ) return 1.0;
    std::map<std::string, double>::const_iterator it = in->bias.find ( o.id );
    if ( it == in->bias.end () ) return 1.0;
    return it->second < 0.0 ? 0.0 : it->second;
}
static RiMissionHookRegistrar s_industryWeights ( "industry.weights", IndustryWeight, NULL, NULL );

// ---- contracts: what the text says -----------------------------------------------

static Computer *TargetOf ( Mission *m )
{
    if ( !m || m->links.Size () < 1 ) return NULL;
    char *ip = m->links.GetData ( 0 );
    VLocation *vl = ip ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
    return vl ? game->GetWorld ()->GetComputer ( vl->computer ) : NULL;
}

static void ReplaceAll ( std::string &s, const std::string &from, const std::string &to )
{
    if ( from.empty () ) return;
    for ( size_t p = s.find ( from ); p != std::string::npos; p = s.find ( from, p + to.size () ) ) s.replace ( p, from.size (), to );
}

// Gives the file a theme: "GPU_DieLayouts_412" instead of "Nov-data-12345", and says what it is.
static bool ThemeFile ( Mission *m, Computer *target, const Industry &tin, const Asset &asset )
{
    if ( m->TYPE != MISSION_STEALFILE && m->TYPE != MISSION_DESTROYFILE ) return false;
    if ( !m->completionB [0] ) return false;
    Data *d = target->databank.GetData ( m->completionB );
    if ( !d ) return false;                                 // "all files" contracts have no single file

    char title [SIZE_DATA_TITLE];
    snprintf ( title, sizeof ( title ), "%s_%d", asset.file.c_str (), 100 + NumberGenerator::RandomNumber ( 900 ) );
    if ( target->databank.GetData ( title ) ) return false;

    std::string oldtitle = m->completionB;
    d->SetTitle ( title );
    UplinkStrncpy ( m->completionB, title, sizeof ( m->completionB ) );
    if ( m->GetFullDetails () ) {
        std::string f = m->GetFullDetails ();
        ReplaceAll ( f, "FILENAME: " + oldtitle, std::string ( "FILENAME: " ) + title );
        m->SetFullDetails ( (char *) f.c_str () );
    }
    return true;
}

static void OnMissionPosted ( const RiMissionEventInfo &e, void * )
{
    if ( e.event != RI_MISSION_POSTED || !e.mission ) return;
    Mission *m = e.mission;

    const Industry *emp = OfCompany ( e.employer );
    Computer *target = TargetOf ( m );
    const Industry *tin = target ? OfCompany ( target->companyname ) : NULL;
    if ( !emp && !tin ) return;

    std::string fullnote;
    char buf [512];

    // What the target holds: the contract title and the file name say it.
    if ( tin && !tin->assets.empty () && target ) {
        size_t k = (size_t) NumberGenerator::RandomNumber ( (int) tin->assets.size () );
        const Asset &asset = tin->assets [k];
        const char *text = Tr ( *tin, "asset", k, asset.text );

        bool themed = ThemeFile ( m, target, *tin, asset );
        if ( themed ) {
            const char *tmpl = m->TYPE == MISSION_STEALFILE
                ? UT ( "industry.desc.steal",   "Steal {1} from {2}" )
                : UT ( "industry.desc.destroy", "Destroy {1} held by {2}" );
            UtFormat ( buf, sizeof ( buf ), tmpl, text, target->companyname );

            // keep a prefix added by a twist or a chain ("URGENT: ", "STAGE 1/2: "); the game's own titles have no colon
            std::string desc = buf;
            const char *colon = strstr ( m->description, ": " );
            if ( colon && colon - m->description < 24 ) desc = std::string ( m->description, colon + 2 - m->description ) + desc;
            RiMissionSetDescription ( m, desc.c_str () );
        }

        const char *ind = RiIndustryNameOf ( target->companyname );
        UtFormat ( buf, sizeof ( buf ), UT ( "industry.note.target", "TARGET: {1}, in the {2} business. It is believed to hold {3}." ),
                   target->companyname, Lower ( ind ).c_str (), text );
        fullnote += buf;
    }

    // What the employer says.
    if ( emp && !emp->client.empty () ) {
        size_t k = (size_t) NumberGenerator::RandomNumber ( (int) emp->client.size () );
        UtFormat ( buf, sizeof ( buf ), UT ( "industry.note.client", "{1} says: \"{2}\"" ), e.employer, Tr ( *emp, "client", k, emp->client [k] ) );
        if ( !fullnote.empty () ) fullnote += "\n\n";
        fullnote += buf;
        RiMissionAddNote ( m, buf, fullnote.c_str () );
    }
    else if ( !fullnote.empty () ) RiMissionAddNote ( m, NULL, fullnote.c_str () );
}
static RiMissionObserverRegistrar s_industryText ( "industry.text", OnMissionPosted, NULL );

// ---- self test ---------------------------------------------------------------------

bool RiIndustrySelfTest ( std::string &report )
{
    Load ();
    char buf [256];
    bool ok = true;
    if ( g_industries.empty () ) { report += "no industries loaded\n"; return false; }
    for ( size_t i = 0; i < g_industries.size (); ++i ) {
        const Industry &in = g_industries [i];
        if ( SectorFromName ( in.sector ) < 0 ) { snprintf ( buf, sizeof ( buf ), "industry %s: unknown sector \"%s\"\n", in.id.c_str (), in.sector.c_str () ); report += buf; ok = false; }
        if ( in.assets.empty () || in.client.empty () || in.name.empty () ) { snprintf ( buf, sizeof ( buf ), "industry %s: needs name, assets and client lines\n", in.id.c_str () ); report += buf; ok = false; }
    }
    for ( size_t i = 0; i < g_companyOrder.size (); ++i ) {
        const std::string &c = g_companyOrder [i];
        if ( !Find ( g_company [c].c_str () ) ) { snprintf ( buf, sizeof ( buf ), "company %s: unknown industry \"%s\"\n", c.c_str (), g_company [c].c_str () ); report += buf; ok = false; }
        if ( !game->GetWorld ()->GetCompany ( (char *) c.c_str () ) ) { snprintf ( buf, sizeof ( buf ), "company %s: not in this world\n", c.c_str () ); report += buf; ok = false; }
    }
    snprintf ( buf, sizeof ( buf ), "%d industries, %d companies with one\n", (int) g_industries.size (), (int) g_company.size () );
    report += buf;
    return ok;
}
