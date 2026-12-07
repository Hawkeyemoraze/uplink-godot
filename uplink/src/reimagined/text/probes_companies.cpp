// ReImagined (UTF-8 strings phase): text probes for companies, missions, news and sales (docs/reimagined/TEXT.md).
// Each probe puts a long UTF-8 text into a fresh object, saves it, loads it into another and returns the result.
#include <string>

#include "game/game.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"

#include "reimagined/text/textcheck.h"

#include "mmgr.h"

namespace {

// ---- Company ----

std::string Probe_CompanyName ( const std::string &text )
{
    Company a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "company.name", Probe_CompanyName );

std::string Probe_CompanyBoss ( const std::string &text )
{
    Company a, b;
    a.SetBoss ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.boss.str ();
}
RI_REGISTER_TEXT_PROBE ( "company.boss", Probe_CompanyBoss );

std::string Probe_CompanyAdministrator ( const std::string &text )
{
    Company a, b;
    a.SetAdmin ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.administrator.str ();
}
RI_REGISTER_TEXT_PROBE ( "company.administrator", Probe_CompanyAdministrator );

// ---- Mission ----
// Mission::Load reads the loaded save version from the running game, so these need one (RiTextProbeSkip () without).

enum MissionField { MF_EMPLOYER, MF_CONTACT, MF_DESCRIPTION, MF_A, MF_B, MF_C, MF_D, MF_E };

std::string MissionRoundTrip ( MissionField field, const std::string &text )
{
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    Mission a, b;
    const char *t = text.c_str ();
    switch ( field ) {
        // SetEmployer / SetContact assert that a company / person of that name exists in the world;
        // the probe tests the field's own Save/Load, so it writes the field directly.
        case MF_EMPLOYER:    a.employer = t;                            break;
        case MF_CONTACT:     a.contact = t;                             break;
        case MF_DESCRIPTION: a.SetDescription ( t );                    break;
        case MF_A:           a.SetCompletion ( t, NULL, NULL, NULL, NULL ); break;
        case MF_B:           a.SetCompletion ( NULL, t, NULL, NULL, NULL ); break;
        case MF_C:           a.SetCompletion ( NULL, NULL, t, NULL, NULL ); break;
        case MF_D:           a.SetCompletion ( NULL, NULL, NULL, t, NULL ); break;
        case MF_E:           a.SetCompletion ( NULL, NULL, NULL, NULL, t ); break;
    }
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    switch ( field ) {
        case MF_EMPLOYER:    return b.employer.str ();
        case MF_CONTACT:     return b.contact.str ();
        case MF_DESCRIPTION: return b.description.str ();
        case MF_A:           return b.completionA.str ();
        case MF_B:           return b.completionB.str ();
        case MF_C:           return b.completionC.str ();
        case MF_D:           return b.completionD.str ();
        case MF_E:           return b.completionE.str ();
    }
    return "";
}

std::string Probe_MissionEmployer    ( const std::string &text ) { return MissionRoundTrip ( MF_EMPLOYER, text ); }
std::string Probe_MissionContact     ( const std::string &text ) { return MissionRoundTrip ( MF_CONTACT, text ); }
std::string Probe_MissionDescription ( const std::string &text ) { return MissionRoundTrip ( MF_DESCRIPTION, text ); }
std::string Probe_MissionCompletionA ( const std::string &text ) { return MissionRoundTrip ( MF_A, text ); }
std::string Probe_MissionCompletionB ( const std::string &text ) { return MissionRoundTrip ( MF_B, text ); }
std::string Probe_MissionCompletionC ( const std::string &text ) { return MissionRoundTrip ( MF_C, text ); }
std::string Probe_MissionCompletionD ( const std::string &text ) { return MissionRoundTrip ( MF_D, text ); }
std::string Probe_MissionCompletionE ( const std::string &text ) { return MissionRoundTrip ( MF_E, text ); }
RI_REGISTER_TEXT_PROBE ( "mission.employer",    Probe_MissionEmployer );
RI_REGISTER_TEXT_PROBE ( "mission.contact",     Probe_MissionContact );
RI_REGISTER_TEXT_PROBE ( "mission.description", Probe_MissionDescription );
RI_REGISTER_TEXT_PROBE ( "mission.completionA", Probe_MissionCompletionA );
RI_REGISTER_TEXT_PROBE ( "mission.completionB", Probe_MissionCompletionB );
RI_REGISTER_TEXT_PROBE ( "mission.completionC", Probe_MissionCompletionC );
RI_REGISTER_TEXT_PROBE ( "mission.completionD", Probe_MissionCompletionD );
RI_REGISTER_TEXT_PROBE ( "mission.completionE", Probe_MissionCompletionE );

// ---- News ----

std::string Probe_NewsHeadline ( const std::string &text )
{
    News a, b;
    a.SetHeadline ( text.c_str () );
    a.SetDetails ( (char *) "probe" );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.headline.str ();
}
RI_REGISTER_TEXT_PROBE ( "news.headline", Probe_NewsHeadline );

std::string Probe_NewsData1 ( const std::string &text )
{
    News a, b;
    a.SetData ( NEWS_TYPE_NONE, text.c_str (), NULL );
    a.SetDetails ( (char *) "probe" );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.data1.str ();
}
RI_REGISTER_TEXT_PROBE ( "news.data1", Probe_NewsData1 );

std::string Probe_NewsData2 ( const std::string &text )
{
    News a, b;
    a.SetData ( NEWS_TYPE_NONE, NULL, text.c_str () );
    a.SetDetails ( (char *) "probe" );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.data2.str ();
}
RI_REGISTER_TEXT_PROBE ( "news.data2", Probe_NewsData2 );

// ---- Sale ----

std::string Probe_SaleTitle ( const std::string &text )
{
    Sale a, b;
    a.SetTitle ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.title.str ();
}
RI_REGISTER_TEXT_PROBE ( "sale.title", Probe_SaleTitle );

}   // namespace
