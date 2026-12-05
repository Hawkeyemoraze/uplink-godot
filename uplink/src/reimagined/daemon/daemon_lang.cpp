// ReImagined: Script Daemon command language (C3-AI). See daemon_lang.h.

#include "reimagined/daemon/daemon_lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void DaemonOrder::Clear ()
{
    verb = DV_NONE;
    error = DPE_OK;
    text.clear ();
    progs.clear ();
    all = false;
    off = false;
    preset = false;
    number = 0;
    event = DEV_NONE;
    eventArg = 0;
    body.clear ();
}

static char Lower ( char c ) { return ( c >= 'A' && c <= 'Z' ) ? (char) ( c - 'A' + 'a' ) : c; }

static std::string LowerStr ( const std::string &s )
{
    std::string out ( s );
    for ( size_t i = 0; i < out.size (); ++i ) out [i] = Lower ( out [i] );
    return out;
}

static std::string Trim ( const std::string &s )
{
    size_t b = s.find_first_not_of ( " \t\r\n" );
    if ( b == std::string::npos ) return std::string ();
    size_t e = s.find_last_not_of ( " \t\r\n" );
    return s.substr ( b, e - b + 1 );
}

static std::vector<std::string> Words ( const std::string &s )
{
    std::vector<std::string> out;
    std::string cur;
    for ( size_t i = 0; i <= s.size (); ++i ) {
        char c = i < s.size () ? s [i] : ' ';
        if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
            if ( !cur.empty () ) { out.push_back ( cur ); cur.clear (); }
        }
        else cur += c;
    }
    return out;
}

// The text after the first n words, original spacing inside kept.
static std::string AfterWords ( const std::string &s, int n )
{
    size_t i = 0;
    for ( int w = 0; w < n; ++w ) {
        while ( i < s.size () && ( s [i] == ' ' || s [i] == '\t' ) ) ++i;
        while ( i < s.size () && s [i] != ' ' && s [i] != '\t' ) ++i;
    }
    return Trim ( s.substr ( i ) );
}

std::string DaemonNormalize ( const std::string &s )
{
    std::string out;
    for ( size_t i = 0; i < s.size (); ++i ) {
        char c = Lower ( s [i] );
        if ( c == ' ' || c == '_' || c == '-' || c == '\t' ) continue;
        out += c;
    }
    return out;
}

struct VerbWord { const char *word; DaemonVerb verb; };

static const VerbWord kVerbs [] = {
    { "help", DV_HELP }, { "?", DV_HELP }, { "commands", DV_HELP },
    { "status", DV_STATUS },
    { "run", DV_RUN }, { "start", DV_RUN }, { "launch", DV_RUN }, { "execute", DV_RUN },
    { "stop", DV_STOP }, { "kill", DV_STOP }, { "close", DV_STOP },
    { "monitor", DV_MONITOR }, { "watch", DV_MONITOR },
    { "cpu", DV_CPU }, { "maintain", DV_CPU }, { "hold", DV_CPU }, { "split", DV_CPU },
    { "reconnect", DV_RECONNECT }, { "redial", DV_RECONNECT },
    { "disconnect", DV_DISCONNECT }, { "bail", DV_DISCONNECT },
    { "note", DV_NOTE },
    { "hint", DV_HINT },
    { "name", DV_NAME },
    { "quiet", DV_QUIET }, { "silence", DV_QUIET },
    { "chatty", DV_CHATTY }, { "talk", DV_CHATTY },
    { "clear", DV_CLEAR }, { "cls", DV_CLEAR },
    { "abort", DV_ABORT }, { "cancel", DV_ABORT },
    { "macro", DV_MACRO_DEF },
    { "do", DV_DO },
    { "macros", DV_MACROS },
    { "wait", DV_WAIT },
    { "connect", DV_CONNECT },
    { "when", DV_WHEN },
    { "rules", DV_RULES },
    { "loadout", DV_LOADOUT },
    { "loadouts", DV_LOADOUTS },
    { "forget", DV_FORGET_MACRO },
    { NULL, DV_NONE }
};

static DaemonVerb FindVerb ( const std::string &lowerword )
{
    for ( int i = 0; kVerbs [i].word; ++i )
        if ( lowerword == kVerbs [i].word ) return kVerbs [i].verb;
    return DV_NONE;
}

bool DaemonIsVerbWord ( const std::string &word )
{
    std::string w = LowerStr ( word );
    return FindVerb ( w ) != DV_NONE || w == "all" || w == "off" || w == "on" || w == "save" || w == "rule";
}

std::string DaemonCleanName ( const std::string &s )
{
    std::string w = LowerStr ( Trim ( s ) );
    if ( w.empty () || w.size () > 16 ) return std::string ();
    for ( size_t i = 0; i < w.size (); ++i ) {
        char c = w [i];
        bool ok = ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' || c == '-';
        if ( !ok ) return std::string ();
    }
    if ( DaemonIsVerbWord ( w ) ) return std::string ();
    return w;
}

int DaemonVerbTier ( DaemonVerb verb )
{
    switch ( verb ) {
        case DV_MACRO_DEF: case DV_DO: case DV_MACROS: case DV_FORGET_MACRO: case DV_WAIT:
        case DV_CONNECT: case DV_WHEN: case DV_RULES: case DV_FORGET_RULE:
            return 2;
        case DV_LOADOUT_SAVE: case DV_LOADOUT: case DV_LOADOUTS: case DV_FORGET_LOADOUT:
            return 3;
        default:
            return 1;
    }
}

bool DaemonVerbScriptable ( DaemonVerb verb )
{
    switch ( verb ) {
        case DV_RUN: case DV_STOP: case DV_MONITOR: case DV_CPU: case DV_RECONNECT: case DV_DISCONNECT:
        case DV_NOTE: case DV_QUIET: case DV_CHATTY: case DV_DO: case DV_WAIT: case DV_CONNECT: case DV_LOADOUT:
            return true;
        default:
            return false;
    }
}

std::vector<std::string> DaemonSplitOrders ( const std::string &line )
{
    std::vector<std::string> out;
    std::string rest = Trim ( line );
    while ( !rest.empty () ) {
        std::vector<std::string> w = Words ( rest );
        std::string first = w.empty () ? std::string () : LowerStr ( w [0] );
        if ( first == "macro" || first == "when" ) {        // these keep the rest of the line as their body
            out.push_back ( rest );
            break;
        }
        size_t semi = rest.find ( ';' );
        std::string one = Trim ( semi == std::string::npos ? rest : rest.substr ( 0, semi ) );
        if ( !one.empty () ) out.push_back ( one );
        if ( semi == std::string::npos ) break;
        rest = Trim ( rest.substr ( semi + 1 ) );
    }
    return out;
}

static bool IsNumber ( const std::string &s, double &value )
{
    if ( s.empty () ) return false;
    bool dot = false;
    for ( size_t i = 0; i < s.size (); ++i ) {
        if ( s [i] == '.' && !dot ) { dot = true; continue; }
        if ( s [i] < '0' || s [i] > '9' ) return false;
    }
    if ( s == "." ) return false;
    value = atof ( s.c_str () );
    return true;
}

// Splits "a b, c d and e" into items at ',' and " and ".
static std::vector<std::string> ListItems ( const std::string &s )
{
    std::vector<std::string> out;
    std::string cur;
    std::vector<std::string> w = Words ( s );
    for ( size_t i = 0; i < w.size (); ++i ) {
        std::string word = w [i];
        bool cut = false;
        if ( LowerStr ( word ) == "and" ) { cut = true; word.clear (); }
        while ( !word.empty () ) {
            size_t comma = word.find ( ',' );
            if ( comma == std::string::npos ) { if ( !cur.empty () ) cur += ' '; cur += word; break; }
            std::string head = word.substr ( 0, comma );
            if ( !head.empty () ) { if ( !cur.empty () ) cur += ' '; cur += head; }
            if ( !cur.empty () ) out.push_back ( cur );
            cur.clear ();
            word = word.substr ( comma + 1 );
        }
        if ( cut ) { if ( !cur.empty () ) out.push_back ( cur ); cur.clear (); }
    }
    if ( !cur.empty () ) out.push_back ( cur );
    return out;
}

// "trace tracker v2" -> query "trace tracker", version 2. wantPercent: "decrypter 60%" -> percent 60.
static bool ParseProg ( const std::string &item, bool wantPercent, DaemonProgArg &out )
{
    std::vector<std::string> w = Words ( item );
    if ( w.empty () ) return false;
    if ( wantPercent ) {
        std::string last = w.back ();
        if ( !last.empty () && last [ last.size () - 1 ] == '%' ) last.resize ( last.size () - 1 );
        double v;
        if ( w.size () < 2 || !IsNumber ( last, v ) || v < 1 || v > 100 ) return false;
        out.percent = (int) ( v + 0.5 );
        w.pop_back ();
    }
    else if ( w.size () >= 2 ) {
        std::string last = LowerStr ( w.back () );
        double v;
        if ( last.size () >= 2 && last [0] == 'v' && IsNumber ( last.substr ( 1 ), v ) && v >= 1 && v < 100 ) {
            out.version = (float) v;
            w.pop_back ();
        }
    }
    std::string q;
    for ( size_t i = 0; i < w.size (); ++i ) { if ( i ) q += ' '; q += w [i]; }
    if ( DaemonNormalize ( q ).empty () ) return false;
    out.query = q;
    return true;
}

static bool Usage ( DaemonOrder &out ) { out.error = DPE_USAGE; return false; }

bool DaemonParse ( const std::string &order, DaemonOrder &out )
{
    out.Clear ();
    std::string line = Trim ( order );
    std::vector<std::string> w = Words ( line );
    if ( w.empty () ) { out.error = DPE_EMPTY; return false; }

    std::vector<std::string> lw;
    for ( size_t i = 0; i < w.size (); ++i ) lw.push_back ( LowerStr ( w [i] ) );

    out.verb = FindVerb ( lw [0] );
    std::string rest = AfterWords ( line, 1 );

    switch ( out.verb ) {

        case DV_NONE:
            out.text = lw [0];
            out.error = DPE_UNKNOWN;
            return false;

        case DV_HELP:
            if ( w.size () > 1 ) out.text = lw [1];
            return true;

        case DV_STATUS: case DV_RECONNECT: case DV_DISCONNECT: case DV_HINT: case DV_QUIET:
        case DV_CHATTY: case DV_CLEAR: case DV_ABORT: case DV_MACROS: case DV_RULES: case DV_LOADOUTS:
            return true;

        case DV_RUN: {
            std::vector<std::string> items = ListItems ( rest );
            if ( items.empty () ) return Usage ( out );
            for ( size_t i = 0; i < items.size (); ++i ) {
                DaemonProgArg a;
                if ( !ParseProg ( items [i], false, a ) ) return Usage ( out );
                out.progs.push_back ( a );
            }
            return true;
        }

        case DV_STOP: {
            if ( w.size () < 2 ) return Usage ( out );
            if ( w.size () == 2 && ( lw [1] == "all" || lw [1] == "everything" ) ) { out.all = true; return true; }
            std::vector<std::string> items = ListItems ( rest );
            for ( size_t i = 0; i < items.size (); ++i ) {
                DaemonProgArg a;
                if ( !ParseProg ( items [i], false, a ) ) return Usage ( out );
                out.progs.push_back ( a );
            }
            return !out.progs.empty () || Usage ( out );
        }

        case DV_MONITOR: {
            // monitor [my] [trace] [on|off]
            for ( size_t i = 1; i < lw.size (); ++i ) {
                if ( lw [i] == "my" || lw [i] == "the" || lw [i] == "trace" || lw [i] == "traces" || lw [i] == "on" ) continue;
                if ( lw [i] == "off" ) { out.off = true; continue; }
                return Usage ( out );
            }
            return true;
        }

        case DV_CPU: {
            // "maintain cpu split a 60, b 40" also lands here: drop filler words
            std::string body = rest;
            for ( ;; ) {
                std::vector<std::string> bw = Words ( body );
                if ( bw.empty () ) break;
                std::string f = LowerStr ( bw [0] );
                if ( f == "cpu" || f == "split" || f == "this" || f == "my" || f == ":" ) body = AfterWords ( body, 1 );
                else break;
            }
            std::string lb = LowerStr ( body );
            if ( lb == "off" || lb == "release" || lb == "clear" || lb == "none" ) { out.off = true; return true; }
            {
                // (HW) "cpu preset cracking": a split saved in the CPU presets panel; "cpu presets" lists them
                std::vector<std::string> bw = Words ( body );
                std::string f = bw.empty () ? "" : LowerStr ( bw [0] );
                if ( f == "preset" || f == "presets" ) {
                    out.preset = true;
                    out.text = AfterWords ( body, 1 );
                    return true;
                }
            }
            std::vector<std::string> items = ListItems ( body );
            if ( items.empty () ) return Usage ( out );
            for ( size_t i = 0; i < items.size (); ++i ) {
                DaemonProgArg a;
                if ( !ParseProg ( items [i], true, a ) ) return Usage ( out );
                out.progs.push_back ( a );
            }
            return true;
        }

        case DV_NOTE:
            out.text = rest;
            return !rest.empty () || Usage ( out );

        case DV_NAME:
            out.text = rest;
            return w.size () == 2 || Usage ( out );

        case DV_MACRO_DEF: {
            // macro <name>: a; b; c      (':' or '=' ; may be glued to the name)
            size_t sep = rest.find_first_of ( ":=" );
            if ( sep == std::string::npos ) return Usage ( out );
            out.text = DaemonCleanName ( rest.substr ( 0, sep ) );
            out.body = Trim ( rest.substr ( sep + 1 ) );
            if ( out.text.empty () || out.body.empty () ) return Usage ( out );
            return true;
        }

        case DV_DO:
            if ( w.size () != 2 ) return Usage ( out );
            out.text = lw [1];
            return true;

        case DV_WAIT: {
            double v;
            if ( w.size () < 2 || !IsNumber ( lw [1], v ) || v < 1 || v > 60 ) return Usage ( out );
            out.number = (int) ( v + 0.5 );
            return true;
        }

        case DV_CONNECT:
            out.text = rest;
            if ( lw.size () > 2 && lw [1] == "to" ) out.text = AfterWords ( line, 2 );
            return !out.text.empty () || Usage ( out );

        case DV_WHEN: {
            // when <event> do <body>
            size_t dopos = 0;
            for ( size_t i = 1; i < lw.size (); ++i ) if ( lw [i] == "do" || lw [i] == "then" ) { dopos = i; break; }
            if ( dopos < 2 || dopos + 1 >= lw.size () ) return Usage ( out );
            out.body = AfterWords ( line, (int) dopos + 1 );
            const std::string &e0 = lw [1];
            std::string e1 = dopos > 2 ? lw [2] : std::string ();
            if ( e0 == "trace" || e0 == "traced" ) {
                std::string num = e1;
                if ( !num.empty () && num [ num.size () - 1 ] == '%' ) num.resize ( num.size () - 1 );
                double v;
                if ( e1 == "starts" || e1 == "start" || e1 == "begins" || e1 == "begun" ) out.event = DEV_TRACE_START;
                else if ( e1 == "imminent" ) out.event = DEV_TRACE_IMMINENT;
                else if ( IsNumber ( num, v ) && v >= 1 && v <= 99 ) { out.event = DEV_TRACE_PERCENT; out.eventArg = (int) ( v + 0.5 ); }
                else return Usage ( out );
            }
            else if ( e0 == "connected" || e0 == "connect" ) out.event = DEV_CONNECTED;
            else if ( e0 == "disconnected" || e0 == "disconnect" ) out.event = DEV_DISCONNECTED;
            else return Usage ( out );
            return true;
        }

        case DV_FORGET_MACRO: {
            // forget macro <name> | forget rule <n> | forget loadout <name>
            if ( w.size () != 3 ) return Usage ( out );
            if ( lw [1] == "macro" ) { out.text = lw [2]; return true; }
            if ( lw [1] == "loadout" ) { out.verb = DV_FORGET_LOADOUT; out.text = lw [2]; return true; }
            if ( lw [1] == "rule" ) {
                double v;
                out.verb = DV_FORGET_RULE;
                if ( !IsNumber ( lw [2], v ) || v < 1 || v > 99 ) return Usage ( out );
                out.number = (int) v;
                return true;
            }
            return Usage ( out );
        }

        case DV_LOADOUT: {
            if ( w.size () == 3 && lw [1] == "save" ) {
                out.verb = DV_LOADOUT_SAVE;
                out.text = DaemonCleanName ( w [2] );
                return !out.text.empty () || Usage ( out );
            }
            if ( w.size () == 3 && lw [1] == "load" ) { out.text = lw [2]; return true; }
            if ( w.size () != 2 ) return Usage ( out );
            out.text = lw [1];
            return true;
        }

        default:
            break;
    }

    out.error = DPE_UNKNOWN;
    return false;
}

std::string DaemonEventText ( DaemonEvent event, int arg )
{
    char buf [32];
    switch ( event ) {
        case DEV_TRACE_START:    return "trace starts";
        case DEV_TRACE_PERCENT:  snprintf ( buf, sizeof ( buf ), "trace %d%%", arg ); return buf;
        case DEV_TRACE_IMMINENT: return "trace imminent";
        case DEV_CONNECTED:      return "connected";
        case DEV_DISCONNECTED:   return "disconnected";
        default:                 return "?";
    }
}
