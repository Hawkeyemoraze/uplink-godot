// ReImagined: the record database screens as commands (docs/reimagined/COMMANDS.md).
//   record.search   type a name into a database's search dialog and press its OK (the screen then
//                   looks through the records over time, as in the game)
//   record.view     the record screen shown: which record, the fields as the screen shows them, what it allows
//   record.goto     the generic record screen's Prev / Next, to a record index
//   records.list    the generic record screen's records (index, name), optionally filtered by name
//   record.set      type new values into the screen's boxes and press its Commit
//   record.criminal the criminal record screen's Add conviction / Clear history / Authorise arrest
// Event record.found when a search stops (found or not). Smoke mode "cmdrecords".
//
// Every change goes through the screen's own button handler (proxy check, the change, its message box
// and access log), so a command and a click do the same thing. The message box it shows is read and
// closed, as clicking it away does.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/opengl_interface.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/academicscreen_interface.h"
#include "interface/remoteinterface/criminalscreen_interface.h"
#include "interface/remoteinterface/recordscreen_interface.h"
#include "interface/remoteinterface/socialsecurityscreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The search screens keep where they are protected; read it, never write it.
struct AcademicPeek : AcademicScreenInterface
{
    static int  Index     ( AcademicScreenInterface *s ) { return s->*( &AcademicPeek::recordindex ); }
    static bool Searching ( AcademicScreenInterface *s ) { return s->*( &AcademicPeek::searchname ) != NULL; }
};
struct CriminalPeek : CriminalScreenInterface
{
    static int  Index     ( CriminalScreenInterface *s ) { return s->*( &CriminalPeek::recordindex ); }
    static bool Searching ( CriminalScreenInterface *s ) { return s->*( &CriminalPeek::searchname ) != NULL; }
};
struct SocSecPeek : SocialSecurityScreenInterface
{
    static int  Index     ( SocialSecurityScreenInterface *s ) { return s->*( &SocSecPeek::recordindex ); }
    static bool Searching ( SocialSecurityScreenInterface *s ) { return s->*( &SocSecPeek::searchname ) != NULL; }
};
// The generic record screen keeps its record in a static; Prev / Next call CreateRecord.
struct RecordPeek : RecordScreenInterface
{
    static int  Index ()        { return recordindex; }
    static void Show ( int i )  { CreateRecord ( i ); }
};

// The record screen shown, if any: its kind, the interface, the computer.
struct Shown
{
    int type;
    RemoteInterfaceScreen *ui;
    Computer *comp;
};

bool Locate ( Shown &s, RiCmdReply &reply )
{
    s.type = -1; s.ui = NULL; s.comp = NULL;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    s.ui = ScreenPeek::Of ( Remote () );
    if ( !s.ui || !s.ui->IsVisible () ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    s.type = s.ui->ScreenID ();
    ComputerScreen *cs = s.ui->GetComputerScreen ();
    s.comp = cs ? cs->GetComputer () : NULL;
    if ( !s.comp ) return reply.Fail ( "not_ready", "the screen has no computer" );
    return true;
}

bool IsRecordScreen ( int type )
{
    return type == SCREEN_RECORDSCREEN || type == SCREEN_ACADEMICSCREEN || type == SCREEN_CRIMINALSCREEN || type == SCREEN_SOCSECSCREEN;
}

const char *KindName ( int type )
{
    switch ( type ) {
        case SCREEN_RECORDSCREEN:   return "record";
        case SCREEN_ACADEMICSCREEN: return "academic";
        case SCREEN_CRIMINALSCREEN: return "criminal";
        case SCREEN_SOCSECSCREEN:   return "socsec";
    }
    return "";
}

// The editable boxes of each search screen: record field -> button. The generic record screen pairs
// "recordscreen_title i" with "recordscreen_value i" instead.
struct Box { const char *field; const char *button; };
const Box kAcademic [] = { { "College", "academic_collegequals" }, { "University", "academic_uniquals" }, { "Other", "academic_otherquals" } };
const Box kSocSec []   = { { "Social Security", "ss_num" }, { "D.O.B", "ss_dob" }, { "Marital Status", "ss_marital" }, { "Personal Status", "ss_personal" } };

std::string Caption ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    return b && b->caption ? b->caption : "";
}

// Fills the reply with the record screen as it is shown.
void View ( const Shown &s, RiJson &out )
{
    int index = -1;
    bool searching = false;
    std::string name;
    RiJson fields = RiJson::Object ();
    std::string commit;
    std::vector<std::string> actions;

    if ( s.type == SCREEN_RECORDSCREEN ) {
        index = RecordPeek::Index ();
        for ( int i = 0; ; ++i ) {
            char t [64], v [64];
            snprintf ( t, sizeof ( t ), "recordscreen_title %d", i );
            snprintf ( v, sizeof ( v ), "recordscreen_value %d", i );
            if ( !EclGetButton ( t ) || !EclGetButton ( v ) ) break;
            fields.Set ( Caption ( t ).c_str (), RiJson::Str ( Caption ( v ) ) );
            if ( Caption ( t ) == RECORDBANK_NAME ) name = Caption ( v );
        }
        commit = "recordscreen_commit";
        actions.push_back ( "goto" );
        out.Set ( "count", RiJson::Num ( s.comp->recordbank.records.Size () ) );
    }
    else if ( s.type == SCREEN_ACADEMICSCREEN ) {
        AcademicScreenInterface *a = (AcademicScreenInterface *) s.ui;
        index = AcademicPeek::Index ( a ); searching = AcademicPeek::Searching ( a );
        name = Caption ( "academic_name" );
        for ( size_t k = 0; k < sizeof ( kAcademic ) / sizeof ( kAcademic [0] ); ++k ) fields.Set ( kAcademic [k].field, RiJson::Str ( Caption ( kAcademic [k].button ) ) );
        commit = "academic_commit";
    }
    else if ( s.type == SCREEN_SOCSECSCREEN ) {
        SocialSecurityScreenInterface *a = (SocialSecurityScreenInterface *) s.ui;
        index = SocSecPeek::Index ( a ); searching = SocSecPeek::Searching ( a );
        name = Caption ( "ss_name" );
        for ( size_t k = 0; k < sizeof ( kSocSec ) / sizeof ( kSocSec [0] ); ++k ) fields.Set ( kSocSec [k].field, RiJson::Str ( Caption ( kSocSec [k].button ) ) );
        commit = "ss_commit";
    }
    else if ( s.type == SCREEN_CRIMINALSCREEN ) {
        CriminalScreenInterface *a = (CriminalScreenInterface *) s.ui;
        index = CriminalPeek::Index ( a ); searching = CriminalPeek::Searching ( a );
        name = Caption ( "criminal_name" );
        fields.Set ( "Convictions", RiJson::Str ( Caption ( "criminal_history" ) ) );
        if ( EclGetButton ( (char *) "criminal_newconvictionadd" ) ) actions.push_back ( "add" );
        if ( EclGetButton ( (char *) "criminal_clear" ) ) actions.push_back ( "clear" );
        if ( EclGetButton ( (char *) "criminal_arrest" ) ) actions.push_back ( "arrest" );
    }
    bool editable = !commit.empty () && EclGetButton ( (char *) commit.c_str () ) != NULL;
    if ( editable ) actions.push_back ( "set" );
    RiJson acts = RiJson::Array ();
    for ( size_t i = 0; i < actions.size (); ++i ) acts.Push ( RiJson::Str ( actions [i] ) );
    // A name still being looked for shows whatever record the search is passing; say so.
    while ( !name.empty () && ( name [name.size () - 1] == ' ' || name [name.size () - 1] == '\n' ) ) name.erase ( name.size () - 1 );
    while ( !name.empty () && ( name [0] == ' ' || name [0] == '\n' ) ) name.erase ( 0, 1 );
    out.Set ( "kind", RiJson::Str ( KindName ( s.type ) ) ).Set ( "computer", RiJson::Str ( s.comp->name.str () ) )
       .Set ( "index", RiJson::Num ( index ) ).Set ( "searching", RiJson::Bool ( searching ) )
       .Set ( "name", RiJson::Str ( name ) ).Set ( "fields", fields ).Set ( "editable", RiJson::Bool ( editable ) ).Set ( "actions", acts );
}

// Reads and closes the message box a screen's handler showed (as clicking it away does).
void TakeMessage ( RiJson &out )
{
    if ( !isvisible_msgbox () ) return;
    out.Set ( "message_title", RiJson::Str ( Caption ( "msgbox_title" ) ) ).Set ( "message", RiJson::Str ( Caption ( "msgbox_text" ) ) );
    remove_msgbox ();
}

// The record screens answer a refusal (a proxy server running) with an "Error" box. Its text types itself
// in over time, so it can still be empty here: go by the title too.
bool Denied ( const RiJson &msg )
{
    return msg.GetString ( "message_title", "" ) == "Error" || msg.GetString ( "message", "" ).find ( "Denied" ) != std::string::npos;
}
std::string DeniedText ( const RiJson &msg )
{
    std::string t = msg.GetString ( "message", "" );
    return t.empty () ? "the computer refused the change (proxy server running)" : t;
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

// A search the watcher reports with record.found when it stops. Set by record.search too, since a
// search for an early record can end before the watcher next looks.
bool s_wasSearching = false;

// ---- record.search ----

bool Cmd_Search ( const RiJson &args, RiCmdReply &reply )
{
    std::string name = args.GetString ( "name", "" );
    if ( name.empty () ) return reply.Fail ( "bad_args", "name is required" );
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( s.type != SCREEN_DIALOGSCREEN ) return reply.Fail ( "wrong_screen", "open the database's search screen first" );
    DialogScreen *ds = (DialogScreen *) s.ui->GetComputerScreen ();
    // The search dialog: a text box and a script button running a record search (scripts 15, 16, 17).
    std::string box, ok;
    for ( int i = 0; i < ds->widgets.Size (); ++i ) {
        DialogScreenWidget *w = ds->widgets.ValidIndex ( i ) ? ds->widgets.GetData ( i ) : NULL;
        if ( !w ) continue;
        char plain [128], withip [160];
        snprintf ( plain, sizeof ( plain ), "%s %d %d", w->GetName (), w->data1, w->data2 );
        snprintf ( withip, sizeof ( withip ), "%s %d %d %s", w->GetName (), w->data1, w->data2, s.comp->ip.c_str () );
        std::string bn = EclGetButton ( plain ) ? plain : EclGetButton ( withip ) ? withip : "";
        if ( bn.empty () ) continue;
        if ( w->WIDGETTYPE == WIDGET_TEXTBOX && box.empty () ) box = bn;
        if ( w->WIDGETTYPE == WIDGET_SCRIPTBUTTON && ( w->data1 == 15 || w->data1 == 16 || w->data1 == 17 ) ) ok = bn;
    }
    if ( box.empty () || ok.empty () ) return reply.Fail ( "wrong_screen", "this dialog is not a record search" );
    // The scripts read the box into a name-sized buffer; the screen's box has the same limit.
    if ( name.size () >= SIZE_PERSON_NAME ) name.resize ( SIZE_PERSON_NAME - 1 );
    EclGetButton ( (char *) box.c_str () )->SetCaption ( name.c_str () );       // what typing the name does
    Click ( ok.c_str () );
    Shown after;
    if ( !Locate ( after, reply ) ) return false;
    s_wasSearching = IsRecordScreen ( after.type ) && after.type != SCREEN_RECORDSCREEN;
    View ( after, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "record.search", Cmd_Search, "name:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On a record database's search dialog, type a name and press OK; the record screen opens and searches (record.found when done)" );

// ---- record.view ----

bool Cmd_View ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( !IsRecordScreen ( s.type ) ) return reply.Fail ( "wrong_screen", "no record screen is shown" );
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "record.view", Cmd_View, "", RI_CMD_NEEDS_GAME,
                      "The record screen shown: kind, computer, index, searching, name, fields, editable, actions" );

// ---- records.list / record.goto (generic record screen) ----

bool Cmd_List ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( s.type != SCREEN_RECORDSCREEN ) return reply.Fail ( "wrong_screen", "open a records screen first" );
    std::string filter = args.GetString ( "name", "" );
    for ( size_t i = 0; i < filter.size (); ++i ) filter [i] = (char) tolower ( (unsigned char) filter [i] );
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < s.comp->recordbank.records.Size (); ++i ) {
        Record *r = s.comp->recordbank.GetRecord ( i );
        std::string nm = r ? Str ( r->GetField ( RECORDBANK_NAME ) ) : "";
        std::string low = nm;
        for ( size_t k = 0; k < low.size (); ++k ) low [k] = (char) tolower ( (unsigned char) low [k] );
        if ( !filter.empty () && low.find ( filter ) == std::string::npos ) continue;
        list.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "name", RiJson::Str ( nm ) ) );
    }
    reply.result.Set ( "computer", RiJson::Str ( s.comp->name.str () ) ).Set ( "current", RiJson::Num ( RecordPeek::Index () ) ).Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "records.list", Cmd_List, "name:string?", RI_CMD_NEEDS_GAME,
                      "The records screen's records: index, name (name = case-blind part of the name)" );

bool Cmd_Goto ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( s.type != SCREEN_RECORDSCREEN ) return reply.Fail ( "wrong_screen", "open a records screen first" );
    int index = args.GetInt ( "index", -1 );
    if ( index < 0 || !s.comp->recordbank.GetRecord ( index ) ) return reply.Fail ( "no_record", "no record with that index (see records.list)" );
    RecordPeek::Show ( index );                                 // what Prev / Next do
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "record.goto", Cmd_Goto, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Show record index on the records screen (its Prev / Next)" );

// ---- record.set ----

bool Cmd_Set ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( !IsRecordScreen ( s.type ) || s.type == SCREEN_CRIMINALSCREEN )
        return reply.Fail ( "wrong_screen", "open a records, academic or social security record screen (criminal records: record.criminal)" );
    const RiJson *fields = args.Get ( "fields" );
    if ( !fields || fields->type != RiJson::OBJECT || fields->members.empty () ) return reply.Fail ( "bad_args", "fields is an object of field: value" );
    const char *commit = s.type == SCREEN_RECORDSCREEN ? "recordscreen_commit" : s.type == SCREEN_ACADEMICSCREEN ? "academic_commit" : "ss_commit";
    if ( !EclGetButton ( (char *) commit ) ) return reply.Fail ( "read_only", "your access level cannot change records here" );
    if ( s.type == SCREEN_ACADEMICSCREEN && AcademicPeek::Searching ( (AcademicScreenInterface *) s.ui ) ) return reply.Fail ( "searching", "the search has not finished" );
    if ( s.type == SCREEN_SOCSECSCREEN && SocSecPeek::Searching ( (SocialSecurityScreenInterface *) s.ui ) ) return reply.Fail ( "searching", "the search has not finished" );
    if ( s.type != SCREEN_RECORDSCREEN ) {
        int index = s.type == SCREEN_ACADEMICSCREEN ? AcademicPeek::Index ( (AcademicScreenInterface *) s.ui ) : SocSecPeek::Index ( (SocialSecurityScreenInterface *) s.ui );
        if ( index < 0 ) return reply.Fail ( "no_record", "no record is shown" );
    }
    else if ( !s.comp->recordbank.GetRecord ( RecordPeek::Index () ) ) return reply.Fail ( "no_record", "no record is shown" );

    // Find every box first, so an unknown field changes nothing.
    std::vector<std::pair<std::string, std::string> > edits;
    for ( size_t m = 0; m < fields->members.size (); ++m ) {
        const std::string &field = fields->members [m].first;
        const RiJson &val = fields->members [m].second;
        if ( val.type != RiJson::STRING ) return reply.Fail ( "bad_args", "field values are strings" );
        std::string button;
        if ( s.type == SCREEN_RECORDSCREEN ) {
            for ( int i = 0; button.empty (); ++i ) {
                char t [64], v [64];
                snprintf ( t, sizeof ( t ), "recordscreen_title %d", i );
                snprintf ( v, sizeof ( v ), "recordscreen_value %d", i );
                if ( !EclGetButton ( t ) || !EclGetButton ( v ) ) break;
                if ( Caption ( t ) == field ) button = v;
            }
        }
        else {
            const Box *boxes = s.type == SCREEN_ACADEMICSCREEN ? kAcademic : kSocSec;
            size_t n = s.type == SCREEN_ACADEMICSCREEN ? sizeof ( kAcademic ) / sizeof ( kAcademic [0] ) : sizeof ( kSocSec ) / sizeof ( kSocSec [0] );
            for ( size_t k = 0; k < n; ++k ) if ( field == boxes [k].field ) button = boxes [k].button;
        }
        if ( button.empty () ) return reply.Fail ( "unknown_field", "this screen has no box for '" + field + "' (see record.view fields)" );
        edits.push_back ( std::make_pair ( button, val.string ) );
    }
    for ( size_t i = 0; i < edits.size (); ++i ) EclGetButton ( (char *) edits [i].first.c_str () )->SetCaption ( edits [i].second.c_str () );     // typing
    Click ( commit );
    RiJson msg = RiJson::Object ();
    TakeMessage ( msg );
    if ( Denied ( msg ) ) return reply.Fail ( "blocked", DeniedText ( msg ) );
    View ( s, reply.result );
    if ( msg.Get ( "message" ) ) reply.result.Set ( "message", RiJson::Str ( msg.GetString ( "message", "" ) ) );
    reply.result.Set ( "committed", RiJson::Bool ( true ) );
    return true;
}
RI_REGISTER_COMMAND ( "record.set", Cmd_Set, "fields:object", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Type new values into the record screen's boxes and press its Commit (fields = {field: value}, names as record.view shows)" );

// ---- record.criminal ----

bool Cmd_Criminal ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( s.type != SCREEN_CRIMINALSCREEN ) return reply.Fail ( "wrong_screen", "open a criminal record first" );
    CriminalScreenInterface *c = (CriminalScreenInterface *) s.ui;
    if ( CriminalPeek::Searching ( c ) ) return reply.Fail ( "searching", "the search has not finished" );
    if ( CriminalPeek::Index ( c ) < 0 ) return reply.Fail ( "no_record", "no record is shown" );
    std::string action = args.GetString ( "action", "" ), conviction = args.GetString ( "conviction", "" );
    const char *button = action == "add" ? "criminal_newconvictionadd" : action == "clear" ? "criminal_clear" : action == "arrest" ? "criminal_arrest" : NULL;
    if ( !button ) return reply.Fail ( "bad_args", "action is add, clear or arrest" );
    if ( action == "add" && conviction.empty () ) return reply.Fail ( "bad_args", "add needs a conviction" );
    if ( !EclGetButton ( (char *) button ) ) return reply.Fail ( "read_only", "your access level cannot change records here" );
    if ( action == "add" ) {
        Button *box = EclGetButton ( (char *) "criminal_newconvictiontext" );
        if ( !box ) return reply.Fail ( "read_only", "your access level cannot change records here" );
        box->SetCaption ( conviction.c_str () );
    }
    Click ( button );
    RiJson msg = RiJson::Object ();
    TakeMessage ( msg );
    if ( Denied ( msg ) ) return reply.Fail ( "blocked", DeniedText ( msg ) );
    View ( s, reply.result );
    if ( msg.Get ( "message" ) ) reply.result.Set ( "message_title", RiJson::Str ( msg.GetString ( "message_title", "" ) ) ).Set ( "message", RiJson::Str ( msg.GetString ( "message", "" ) ) );
    reply.result.Set ( "done", RiJson::Str ( action ) );
    return true;
}
RI_REGISTER_COMMAND ( "record.criminal", Cmd_Criminal, "action:string,conviction:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On a criminal record: add (a conviction), clear (the history) or arrest (authorise an arrest), as its buttons do" );

// ---- record.found ----

void Watch ()
{
    RemoteInterfaceScreen *ui = RiCmdInSession () ? ScreenPeek::Of ( Remote () ) : NULL;
    int type = ui && ui->IsVisible () ? ui->ScreenID () : -1;
    bool searching = false;
    int index = -1;
    if ( type == SCREEN_ACADEMICSCREEN )      { searching = AcademicPeek::Searching ( (AcademicScreenInterface *) ui ); index = AcademicPeek::Index ( (AcademicScreenInterface *) ui ); }
    else if ( type == SCREEN_CRIMINALSCREEN ) { searching = CriminalPeek::Searching ( (CriminalScreenInterface *) ui ); index = CriminalPeek::Index ( (CriminalScreenInterface *) ui ); }
    else if ( type == SCREEN_SOCSECSCREEN )   { searching = SocSecPeek::Searching ( (SocialSecurityScreenInterface *) ui ); index = SocSecPeek::Index ( (SocialSecurityScreenInterface *) ui ); }
    else { s_wasSearching = false; return; }
    if ( s_wasSearching && !searching ) {
        Shown s; s.type = type; s.ui = ui; s.comp = ui->GetComputerScreen () ? ui->GetComputerScreen ()->GetComputer () : NULL;
        RiJson data = RiJson::Object ();
        if ( s.comp ) View ( s, data );
        data.Set ( "found", RiJson::Bool ( index >= 0 ) );
        RiEventEmit ( "record.found", data );
    }
    s_wasSearching = searching;
}
void Watch_Tick () { Watch (); }
RI_REGISTER_TICK ( Watch_Tick );
void Watch_Reset () { s_wasSearching = false; }
struct Install { Install () { RiEventAddPollHook ( Watch ); RiAddGameResetListener ( Watch_Reset ); } } s_install;

}   // namespace
