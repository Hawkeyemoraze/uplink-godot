// ReImagined (UTF-8 strings phase): cut counter, text probes, RiString save helpers, the bot command "text"
// and the smoke mode "text" (docs/reimagined/TEXT.md).
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"

#include "reimagined/bot/bot.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/text/ristring.h"
#include "reimagined/text/textcheck.h"

#include "mmgr.h"

// ---- RiString in saves (declared in app/serialise.h) ----

void SaveDynamicString ( const RiString &string, FILE *file )
{
    // The same bytes as SaveDynamicString ( char * ): size including the terminator, the text, a '\0'.
    int size = (int) string.size () + 1;
    if ( size > MAX_LENGTH_DYMANIC_STRING ) {
        // Loading refuses longer strings; keep a whole UTF-8 character at the end.
        RiTextNoteCut ( __FILE__, __LINE__, size - 1, MAX_LENGTH_DYMANIC_STRING, true );
        size = MAX_LENGTH_DYMANIC_STRING;
        while ( size > 1 && ( ( (unsigned char) string.c_str () [size - 1] ) & 0xC0 ) == 0x80 ) --size;
    }
    fwrite ( &size, sizeof ( size ), 1, file );
    if ( size > 1 ) fwrite ( string.c_str (), size - 1, 1, file );
    char terminator = '\0';
    fwrite ( &terminator, 1, 1, file );
}

void SaveDynamicString ( const RiString &string, int, FILE *file )
{
    SaveDynamicString ( string, file );
}

bool LoadDynamicStringInt ( char *_file, int _line, RiString &string, FILE *file )
{
    char *text = NULL;
    bool ok = LoadDynamicStringInt ( _file, _line, &text, file );
    string = text;          // NULL loads as ""
    delete [] text;
    return ok;
}

bool LoadDynamicStringInt ( char *_file, int _line, RiString &string, int, FILE *file )
{
    return LoadDynamicStringInt ( _file, _line, string, file );
}

// ---- cut counter ----

namespace {

std::vector<RiTextCutSite> &Sites () { static std::vector<RiTextCutSite> s; return s; }
int s_cuts = 0;

struct Probe { std::string name; RiTextProbeFunc func; };
std::vector<Probe> &Probes () { static std::vector<Probe> p; return p; }

}   // namespace

void RiTextNoteCut ( const char *file, int line, int length, int room, bool cut )
{
    ++s_cuts;
    std::vector<RiTextCutSite> &sites = Sites ();
    for ( size_t i = 0; i < sites.size (); ++i ) {
        if ( sites [i].line == line && sites [i].file == ( file ? file : "" ) ) {
            ++sites [i].count;
            if ( length > sites [i].length ) sites [i].length = length;
            return;
        }
    }
    RiTextCutSite site;
    site.file = file ? file : "";
    site.line = line;
    site.length = length;
    site.room = room;
    site.count = 1;
    site.cut = cut;
    sites.push_back ( site );
    printf ( "ReImagined warning: text of %d chars %s to fit %d (%s:%d)\n", length, cut ? "cut" : "will be cut",
             room, site.file.c_str (), line );
}

int RiTextCutCount ()                        { return s_cuts; }
int RiTextCutSiteCount ()                    { return (int) Sites ().size (); }
const RiTextCutSite *RiTextGetCutSite ( int index )
{
    return index >= 0 && index < (int) Sites ().size () ? &Sites () [index] : NULL;
}
void RiTextResetCuts ()                      { s_cuts = 0; Sites ().clear (); }

// ---- probes ----

void RiTextRegisterProbe ( const char *name, RiTextProbeFunc func )
{
    if ( !name || !func ) return;
    Probe p;
    p.name = name;
    p.func = func;
    Probes ().push_back ( p );
}

int RiTextProbeCount ()                      { return (int) Probes ().size (); }
const char *RiTextProbeName ( int index )
{
    return index >= 0 && index < (int) Probes ().size () ? Probes () [index].name.c_str () : "";
}

const std::string &RiTextProbeText ()
{
    static std::string text;
    if ( text.empty () ) {
        // Escapes, not literal UTF-8: MSVC reads this file as Windows-1252.
        const char *piece = "Agent \xC3\x9C" "ber-\xC3\xB1" "ame \xE5\x90\x8D\xE5\x89\x8D \xE2\x9C\x93 "
                            "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xF0\x9F\x94\x92 | ";
        while ( text.size () < 600 ) text += piece;
        text += "END";
    }
    return text;
}

bool RiTextGameReady ()
{
    return game && game->IsRunning ();
}

const std::string &RiTextProbeSkip ()
{
    static const std::string skip = "\x01skip: needs a running game";
    return skip;
}

bool RiTextRunProbe ( int index, std::string &got )
{
    got.clear ();
    if ( index < 0 || index >= (int) Probes ().size () ) return false;
    got = Probes () [index].func ( RiTextProbeText () );
    return got == RiTextProbeText ();
}

FILE *RiTextOpenScratch ()
{
    std::string path = app ? std::string ( app->userpath ) + "ri_textprobe.tmp" : "ri_textprobe.tmp";
    return fopen ( path.c_str (), "w+b" );
}

void RiTextCloseScratch ( FILE *file )
{
    if ( !file ) return;
    fclose ( file );
    std::string path = app ? std::string ( app->userpath ) + "ri_textprobe.tmp" : "ri_textprobe.tmp";
    remove ( path.c_str () );
}

// ---- bot: text cuts [reset] | probes | roundtrip [name] | sample ----

namespace {

std::string BotText ( const std::string &args )
{
    std::string cmd = args.substr ( 0, args.find ( ' ' ) );
    std::string rest = args.find ( ' ' ) == std::string::npos ? "" : args.substr ( args.find ( ' ' ) + 1 );
    char buf [128];
    if ( cmd == "cuts" ) {
        if ( rest == "reset" ) { RiTextResetCuts (); return "cuts=0\n"; }
        snprintf ( buf, sizeof ( buf ), "cuts=%d sites=%d\n", RiTextCutCount (), RiTextCutSiteCount () );
        std::string out = buf;
        for ( int i = 0; i < RiTextCutSiteCount (); ++i ) {
            const RiTextCutSite *s = RiTextGetCutSite ( i );
            snprintf ( buf, sizeof ( buf ), ":%d|%d|%d|%d|%s\n", s->line, s->length, s->room, s->count, s->cut ? "cut" : "check" );
            out += "site|" + s->file + buf;
        }
        return out;
    }
    if ( cmd == "sample" ) return RiTextProbeText () + "\n";   // the probe text, for front ends to check decoding
    if ( cmd == "probes" ) {
        std::string out;
        for ( int i = 0; i < RiTextProbeCount (); ++i ) out += std::string ( "probe|" ) + RiTextProbeName ( i ) + "\n";
        snprintf ( buf, sizeof ( buf ), "probes=%d\n", RiTextProbeCount () );
        return out + buf;
    }
    if ( cmd == "roundtrip" ) {
        std::string out;
        int run = 0, ok = 0, skipped = 0;
        for ( int i = 0; i < RiTextProbeCount (); ++i ) {
            if ( !rest.empty () && rest != RiTextProbeName ( i ) ) continue;
            std::string got;
            bool same = RiTextRunProbe ( i, got );
            bool skip = got == RiTextProbeSkip ();
            ++run;
            if ( same ) ++ok;
            if ( skip ) { ++skipped; got.clear (); }
            snprintf ( buf, sizeof ( buf ), "|%s|got=%d|want=%d\n", same ? "ok" : skip ? "skip" : "CHANGED", (int) got.size (), (int) RiTextProbeText ().size () );
            out += std::string ( "probe|" ) + RiTextProbeName ( i ) + buf;
        }
        if ( run == 0 && !rest.empty () ) return "error: no text probe '" + rest + "'\n";
        snprintf ( buf, sizeof ( buf ), "probes=%d ok=%d skipped=%d\n", run, ok, skipped );
        return out + buf;
    }
    return "error: text cuts [reset]|probes|roundtrip [name]|sample\n";
}

struct BotReg { BotReg () { RiBotRegisterCommand ( "text", BotText ); } } s_botReg;

// ---- smoke mode "text" ----

bool AllProbesOk ( const char *when, std::string &error )
{
    std::string rt = RiBotExecute ( "text roundtrip" );
    char want [64];
    snprintf ( want, sizeof ( want ), "probes=%d ok=%d skipped=0", RiTextProbeCount (), RiTextProbeCount () );
    if ( RiTextProbeCount () < 1 || rt.find ( want ) == std::string::npos ) {
        error = std::string ( when ) + ": " + rt;
        return false;
    }
    RiSmokeLog ( "text: %s %d probes kept %d bytes of UTF-8", when, RiTextProbeCount (), (int) RiTextProbeText ().size () );
    return true;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    if ( !AllProbesOk ( "before save", error ) ) return -1;
    // Report-only until the conversion is finished (docs/reimagined/TEXT.md): text cut while making the world.
    std::string cuts = RiBotExecute ( "text cuts" );
    RiSmokeLog ( "text: %s", cuts.substr ( 0, cuts.find ( '\n' ) ).c_str () );
    return 0;   // the harness now saves, logs out and loads through the real paths
}

bool Smoke_AfterLoad ( std::string &error )
{
    return AllProbesOk ( "after load", error );
}

const RiSmokeMode kMode = { "text", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
