// ReImagined (UTF-8 strings phase, docs/reimagined/TEXT.md): checks that text is never cut.
//
// - Cut counter: UplinkStrncpy / UplinkTextFits (app/globals.h) report every cut here, per call site.
// - Text probes: each converted RiString field registers a probe that puts a long UTF-8 text into a fresh
//   object, saves it and loads it into another one through the object's own Save()/Load(), and returns what
//   came back. The bot command "text roundtrip" and the smoke mode "text" run every probe.
//
//   static std::string Probe_PersonName ( const std::string &text )
//   {
//       Person a, b;  a.SetName ( text.c_str () );
//       if ( !RiTextSaveLoad ( a, b ) ) return "";
//       return b.name.str ();
//   }
//   RI_REGISTER_TEXT_PROBE ( "person.name", Probe_PersonName );
#ifndef REIMAGINED_TEXT_TEXTCHECK_H
#define REIMAGINED_TEXT_TEXTCHECK_H

#include <stdio.h>
#include <string>

// ---- cut counter ----
struct RiTextCutSite { std::string file; int line; int length; int room; int count; bool cut; };
int  RiTextCutCount ();                       // total cuts and would-be cuts since start or the last reset
int  RiTextCutSiteCount ();
const RiTextCutSite *RiTextGetCutSite ( int index );
void RiTextResetCuts ();

// ---- probes ----
typedef std::string (*RiTextProbeFunc) ( const std::string &text );
void RiTextRegisterProbe ( const char *name, RiTextProbeFunc func );
int  RiTextProbeCount ();
const char *RiTextProbeName ( int index );
// The probe text: well over 255 bytes of 2-, 3- and 4-byte UTF-8, ending in an ASCII marker.
const std::string &RiTextProbeText ();
// Runs one probe; true when the text came back byte for byte. 'got' receives what came back.
bool RiTextRunProbe ( int index, std::string &got );

// A probe that needs a running game (a loaded world) returns RiTextProbeSkip () when there is none: the bot
// reports it as "skip", not as a pass. The smoke mode runs with a game and requires every probe to pass.
bool RiTextGameReady ();
const std::string &RiTextProbeSkip ();

// A scratch file for probes (in the user folder, since tmpfile() needs admin rights on some Windows setups).
FILE *RiTextOpenScratch ();
void  RiTextCloseScratch ( FILE *file );

// Saves 'from' and loads the bytes into 'to' with the objects' own Save()/Load().
template <class T> bool RiTextSaveLoad ( T &from, T &to )
{
    FILE *file = RiTextOpenScratch ();
    if ( !file ) return false;
    from.Save ( file );
    fflush ( file );
    rewind ( file );
    bool ok = to.Load ( file );
    RiTextCloseScratch ( file );
    return ok;
}

struct RiTextProbeRegistrar { RiTextProbeRegistrar ( const char *name, RiTextProbeFunc func ) { RiTextRegisterProbe ( name, func ); } };
#define RI_TEXT_PROBE_CAT2(a, b) a##b
#define RI_TEXT_PROBE_CAT(a, b) RI_TEXT_PROBE_CAT2(a, b)
#define RI_REGISTER_TEXT_PROBE(name, func) \
    static RiTextProbeRegistrar RI_TEXT_PROBE_CAT ( ri_text_probe_, __LINE__ ) ( name, func )

#endif
