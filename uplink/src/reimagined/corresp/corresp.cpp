// ReImagined (F-MAIL): contacts, scripted mail, replies. See corresp.h.
// No engine dependencies, unit tested (ri_corresp_tests).

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "reimagined/core/saveio.h"
#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/mailtemplate.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/story/story.h"

namespace {

struct MailDef { std::string id, storyline, source; RiJson json; };

struct PendingMail { long long due; RiBuiltMail mail; };

std::vector<RiContactDef *>  g_contacts;
std::vector<RiDialogueDef *> g_dialogues;
std::vector<MailDef>         g_mails;

RiCorrespHost  g_nullHost;
RiCorrespHost *g_host = &g_nullHost;
std::vector<RiCorrespMailFn> g_handlers;

// state
std::set<std::string>              g_known;         // contact ids
std::set<std::string>              g_hostile;
std::map<std::string, std::string> g_pendingCalls;  // contact id -> dialogue id
std::set<std::string>              g_expectDone;    // "contact/expectation"
std::vector<PendingMail>           g_queue;

void Warn ( const std::string &source, int line, const std::string &msg )
{
    if ( line > 0 ) printf ( "DATA : %s:%d: %s\n", source.c_str (), line, msg.c_str () );
    else            printf ( "DATA : %s: %s\n", source.c_str (), msg.c_str () );
}

std::string Text ( const RiJson &j, const char *key, const char *def = "" )
{
    const RiJson *v = j.Get ( key );
    if ( !v ) return def;
    if ( v->IsString () ) return v->string;
    if ( v->IsArray () ) {
        std::string out;
        for ( size_t i = 0; i < v->items.size (); ++i ) {
            if ( i ) out += "\n";
            if ( v->items [i].IsString () ) out += v->items [i].string;
        }
        return out;
    }
    return def;
}

RiJson Member ( const RiJson &j, const char *key )
{
    const RiJson *v = j.Get ( key );
    return v ? *v : RiJson ();
}

void FreeContact ( RiContactDef *c )
{
    if ( !c ) return;
    RiCondFree ( c->answersCalls );
    for ( size_t i = 0; i < c->calls.size (); ++i ) RiCondFree ( c->calls [i].when );
    delete c;
}

void FreeDialogue ( RiDialogueDef *d )
{
    if ( !d ) return;
    for ( size_t i = 0; i < d->lines.size (); ++i )
        for ( size_t k = 0; k < d->lines [i].choices.size (); ++k ) RiCondFree ( d->lines [i].choices [k].when );
    delete d;
}

bool AddContact ( const RiJson &j, const std::string &source, const std::string &storyline )
{
    std::string id = j.GetString ( "id", "" );
    if ( id.empty () ) { Warn ( source, j.line, "contact needs an \"id\" (skipped)" ); return false; }
    size_t at = g_contacts.size ();
    for ( size_t i = 0; i < g_contacts.size (); ++i ) if ( g_contacts [i]->id == id ) { at = i; break; }
    if ( j.GetBool ( "remove", false ) ) {
        if ( at < g_contacts.size () ) { FreeContact ( g_contacts [at] ); g_contacts.erase ( g_contacts.begin () + at ); }
        return false;
    }

    RiContactDef *c = new RiContactDef ();
    c->id = id;
    c->source = source;
    c->storyline = j.GetString ( "storyline", storyline.c_str () );
    c->address = j.GetString ( "address", "" );
    c->name = j.GetString ( "name", c->address.c_str () );
    if ( c->address.empty () || c->address.size () >= 127 ) { Warn ( source, j.line, "contact \"" + id + "\" needs an \"address\" of 1 to 126 characters (skipped)" ); delete c; return false; }
    c->phone = j.GetString ( "phone", "auto" );
    c->photo = j.GetInt ( "photo", 0 );
    c->voice = j.GetInt ( "voice", 0 );
    c->exclusive = j.GetBool ( "exclusive", c->address.compare ( 0, 9, "internal@" ) != 0 );
    c->knownAtStart = j.GetBool ( "known", false );
    c->idleLine = Text ( j, "idle_line" );
    c->defaultReply = Member ( j, "default_reply" );
    std::string where = source + " (" + id + ")";
    if ( j.Has ( "answers_calls" ) ) c->answersCalls = RiCondParse ( *j.Get ( "answers_calls" ), where.c_str () );

    const RiJson *expects = j.Get ( "expects" );
    if ( expects && expects->IsArray () ) for ( size_t i = 0; i < expects->items.size (); ++i ) {
        const RiJson &e = expects->items [i];
        RiExpectation x;
        char autoid [16]; snprintf ( autoid, sizeof ( autoid ), "#%d", (int) i );
        x.id = e.GetString ( "id", autoid );
        x.when = Member ( e, "when" );
        x.actions = Member ( e, "do" );
        x.once = e.GetBool ( "once", false );
        if ( !x.when.IsObject () ) { Warn ( source, e.line, "expectation needs a \"when\" object (skipped)" ); continue; }
        c->expects.push_back ( x );
    }

    const RiJson *calls = j.Get ( "calls" );
    if ( calls && calls->IsArray () ) for ( size_t i = 0; i < calls->items.size (); ++i ) {
        const RiJson &e = calls->items [i];
        RiContactCall call;
        if ( e.IsString () ) call.dialogue = e.string;
        else if ( e.IsObject () ) {
            call.dialogue = e.GetString ( "dialogue", "" );
            if ( e.Has ( "when" ) ) call.when = RiCondParse ( *e.Get ( "when" ), where.c_str () );
        }
        if ( call.dialogue.empty () ) { Warn ( source, e.line, "call needs a \"dialogue\" (skipped)" ); RiCondFree ( call.when ); continue; }
        c->calls.push_back ( call );
    }

    if ( at < g_contacts.size () ) { FreeContact ( g_contacts [at] ); g_contacts [at] = c; }
    else g_contacts.push_back ( c );
    return true;
}

bool AddDialogue ( const RiJson &j, const std::string &source, const std::string &storyline )
{
    std::string id = j.GetString ( "id", "" );
    if ( id.empty () ) { Warn ( source, j.line, "dialogue needs an \"id\" (skipped)" ); return false; }
    size_t at = g_dialogues.size ();
    for ( size_t i = 0; i < g_dialogues.size (); ++i ) if ( g_dialogues [i]->id == id ) { at = i; break; }
    if ( j.GetBool ( "remove", false ) ) {
        if ( at < g_dialogues.size () ) { FreeDialogue ( g_dialogues [at] ); g_dialogues.erase ( g_dialogues.begin () + at ); }
        return false;
    }

    RiDialogueDef *d = new RiDialogueDef ();
    d->id = id;
    d->source = source;
    d->storyline = j.GetString ( "storyline", storyline.c_str () );
    d->contact = j.GetString ( "contact", "" );
    std::string where = source + " (" + id + ")";

    const RiJson *lines = j.Get ( "lines" );
    if ( lines && lines->IsArray () ) for ( size_t i = 0; i < lines->items.size (); ++i ) {
        const RiJson &l = lines->items [i];
        if ( !l.IsObject () ) continue;
        RiDialogueLine line;
        char autoid [16]; snprintf ( autoid, sizeof ( autoid ), "#%d", (int) i );
        line.id = l.GetString ( "id", autoid );
        line.say = Text ( l, "say" );
        line.next = l.GetString ( "next", "" );
        line.end = l.GetBool ( "end", false );
        line.actions = Member ( l, "actions" );
        const RiJson *choices = l.Get ( "choices" );
        if ( choices && choices->IsArray () ) for ( size_t k = 0; k < choices->items.size (); ++k ) {
            const RiJson &c = choices->items [k];
            if ( !c.IsObject () ) continue;
            RiDialogueChoice ch;
            ch.text = Text ( c, "text" );
            ch.next = c.GetString ( "next", "" );
            ch.end = c.GetBool ( "end", false );
            ch.actions = Member ( c, "actions" );
            if ( c.Has ( "when" ) ) ch.when = RiCondParse ( *c.Get ( "when" ), where.c_str () );
            line.choices.push_back ( ch );
        }
        d->lines.push_back ( line );
    }
    if ( d->lines.empty () ) { Warn ( source, j.line, "dialogue \"" + id + "\" has no lines (skipped)" ); FreeDialogue ( d ); return false; }

    if ( at < g_dialogues.size () ) { FreeDialogue ( g_dialogues [at] ); g_dialogues [at] = d; }
    else g_dialogues.push_back ( d );
    return true;
}

bool AddMail ( const RiJson &j, const std::string &source, const std::string &storyline )
{
    std::string id = j.GetString ( "id", "" );
    if ( id.empty () ) { Warn ( source, j.line, "mail needs an \"id\" (skipped)" ); return false; }
    size_t at = g_mails.size ();
    for ( size_t i = 0; i < g_mails.size (); ++i ) if ( g_mails [i].id == id ) { at = i; break; }
    if ( j.GetBool ( "remove", false ) ) {
        if ( at < g_mails.size () ) g_mails.erase ( g_mails.begin () + at );
        return false;
    }
    MailDef m;
    m.id = id;
    m.storyline = j.GetString ( "storyline", storyline.c_str () );
    m.source = source;
    m.json = j;
    if ( at < g_mails.size () ) g_mails [at] = m;
    else g_mails.push_back ( m );
    return true;
}

void AddStrings ( const RiJson *v, RiActionContext &ctx, std::vector<std::string> &out )
{
    if ( !v ) return;
    if ( v->IsString () ) out.push_back ( RiCondExpand ( v->string, &ctx.cond ) );
    else if ( v->IsArray () ) for ( size_t i = 0; i < v->items.size (); ++i ) if ( v->items [i].IsString () ) out.push_back ( RiCondExpand ( v->items [i].string, &ctx.cond ) );
}

void AddCode ( const RiJson &v, RiActionContext &ctx, RiBuiltMail &out )
{
    if ( !v.IsObject () ) return;
    std::string server = RiCondExpand ( v.GetString ( "server", "" ), &ctx.cond );
    if ( !server.empty () ) out.codes.push_back ( std::make_pair ( server, v.GetString ( "account", "admin" ) ) );
}

// Applies the fields of one spec object on top of 'out'.
void ApplyMailFields ( const RiJson &j, RiActionContext &ctx, RiBuiltMail &out, long long &delay )
{
    if ( j.Has ( "from" ) )    out.from = RiContactAddress ( RiCondExpand ( j.GetString ( "from", "" ), &ctx.cond ) );
    if ( j.Has ( "subject" ) ) out.subject = RiCondExpand ( Text ( j, "subject" ), &ctx.cond );
    if ( j.Has ( "body" ) )    out.body = RiCondExpand ( Text ( j, "body" ), &ctx.cond );
    const RiJson *a = j.Get ( "attach" );
    if ( a && a->IsObject () ) {
        out.hasAttachment = true;
        out.attachTitle = RiCondExpand ( a->GetString ( "title", "file" ), &ctx.cond );
        out.attachSize = a->GetInt ( "size", 1 );
        out.attachEncrypted = a->GetInt ( "encrypted", 0 );
        out.attachProgram = a->GetBool ( "program", false );
        const RiJson *ver = a->Get ( "version" );
        if ( ver && ver->IsNumber () ) out.attachVersion = ver->number;
    }
    else if ( a && a->IsString () ) {                   // a software name
        out.hasAttachment = true;
        out.attachTitle = RiCondExpand ( a->string, &ctx.cond );
        out.attachProgram = true;
    }
    AddStrings ( j.Get ( "give_link" ), ctx, out.links );
    const RiJson *code = j.Get ( "give_code" );
    if ( code && code->IsObject () ) AddCode ( *code, ctx, out );
    else if ( code && code->IsArray () ) for ( size_t i = 0; i < code->items.size (); ++i ) AddCode ( code->items [i], ctx, out );
    const RiJson *d = j.Get ( "delay" );
    if ( d && d->IsNumber () ) delay = (long long) d->number;
    else if ( d && d->IsString () ) { long long m = RiCondDurationMinutes ( d->string ); if ( m >= 0 ) delay = m; }
}

void Send ( const RiBuiltMail &mail, long long delay )
{
    const RiContactDef *c = RiContactByAddress ( mail.from );
    if ( c ) g_known.insert ( c->id );
    if ( delay > 0 ) {
        PendingMail p;
        p.due = g_host->Now () + delay;
        p.mail = mail;
        g_queue.push_back ( p );
    }
    else g_host->Deliver ( mail );
}

void DefaultReply ( const RiContactDef &c, const RiOutgoingMail &mail, int match )
{
    RiActionContext ctx = RiCorrespContext ( c.storyline, c.id, c.source );
    RiBuiltMail out;
    long long delay = 20;
    out.from = c.address;
    out.subject = "Re: " + mail.subject;
    out.body = match == RI_MAILMATCH_ENCRYPTED
        ? g_host->Text ( "reimagined.corresp.reply_encrypted", "The file you sent is still encrypted and I can't open it. Decrypt it and send it again." )
        : g_host->Text ( "reimagined.corresp.reply_default", "Got your message. I have nothing for you on that right now." );
    if ( match != RI_MAILMATCH_ENCRYPTED && c.defaultReply.IsObject () ) ApplyMailFields ( c.defaultReply, ctx, out, delay );
    else if ( match != RI_MAILMATCH_ENCRYPTED && c.defaultReply.IsString () ) out.body = RiCondExpand ( c.defaultReply.string, &ctx.cond );
    Send ( out, delay );
}

} // namespace


// ---- definitions -------------------------------------------------------------------------

int RiDialogueDef::LineIndex ( const std::string &lineid ) const
{
    for ( size_t i = 0; i < lines.size (); ++i ) if ( lines [i].id == lineid ) return (int) i;
    return -1;
}

void RiCorrespClearDefs ()
{
    for ( size_t i = 0; i < g_contacts.size (); ++i ) FreeContact ( g_contacts [i] );
    for ( size_t i = 0; i < g_dialogues.size (); ++i ) FreeDialogue ( g_dialogues [i] );
    g_contacts.clear ();
    g_dialogues.clear ();
    g_mails.clear ();
}

int RiCorrespAddFromJson ( const RiJson &root, const std::string &source, const std::string &storyline )
{
    int n = 0;
    struct { const char *list; bool (*add) ( const RiJson &, const std::string &, const std::string & ); } kinds [] = {
        { "contacts", AddContact }, { "dialogues", AddDialogue }, { "mails", AddMail } };
    for ( int k = 0; k < 3; ++k ) {
        const RiJson *list = root.Get ( kinds [k].list );
        if ( !list ) continue;
        if ( !list->IsArray () ) { Warn ( source, list->line, std::string ( "\"" ) + kinds [k].list + "\" must be a list" ); continue; }
        for ( size_t i = 0; i < list->items.size (); ++i ) {
            if ( !list->items [i].IsObject () ) { Warn ( source, list->items [i].line, "entry must be an object (skipped)" ); continue; }
            if ( kinds [k].add ( list->items [i], source, storyline ) ) ++n;
        }
    }
    return n;
}

int RiContactCount () { return (int) g_contacts.size (); }
const RiContactDef *RiContactAt ( int index ) { return index >= 0 && index < (int) g_contacts.size () ? g_contacts [index] : 0; }

const RiContactDef *RiContactFind ( const std::string &id )
{
    for ( size_t i = 0; i < g_contacts.size (); ++i ) if ( g_contacts [i]->id == id ) return g_contacts [i];
    return 0;
}

const RiContactDef *RiContactByAddress ( const std::string &address )
{
    for ( size_t i = 0; i < g_contacts.size (); ++i ) if ( g_contacts [i]->address == address ) return g_contacts [i];
    return 0;
}

const RiDialogueDef *RiDialogueFind ( const std::string &id )
{
    for ( size_t i = 0; i < g_dialogues.size (); ++i ) if ( g_dialogues [i]->id == id ) return g_dialogues [i];
    return 0;
}

const RiJson *RiMailTemplateFind ( const std::string &id, std::string *storyline )
{
    for ( size_t i = 0; i < g_mails.size (); ++i ) if ( g_mails [i].id == id ) {
        if ( storyline ) *storyline = g_mails [i].storyline;
        return &g_mails [i].json;
    }
    return 0;
}

std::string RiContactAddress ( const std::string &idOrAddress )
{
    const RiContactDef *c = RiContactFind ( idOrAddress );
    return c ? c->address : idOrAddress;
}

int RiCorrespValidate ()
{
    int problems = 0;
    for ( size_t i = 0; i < g_contacts.size (); ++i ) {
        const RiContactDef &c = *g_contacts [i];
        for ( size_t k = 0; k < i; ++k ) if ( g_contacts [k]->address == c.address ) { Warn ( c.source, 0, "contact \"" + c.id + "\": address already used by \"" + g_contacts [k]->id + "\"" ); ++problems; }
        for ( size_t k = 0; k < c.calls.size (); ++k )
            if ( !RiDialogueFind ( c.calls [k].dialogue ) ) { Warn ( c.source, 0, "contact \"" + c.id + "\": unknown dialogue \"" + c.calls [k].dialogue + "\"" ); ++problems; }
        for ( size_t k = 0; k < c.expects.size (); ++k ) problems += RiActionsValidate ( c.expects [k].actions, c.source.c_str () );
    }
    for ( size_t i = 0; i < g_dialogues.size (); ++i ) {
        const RiDialogueDef &d = *g_dialogues [i];
        if ( !d.contact.empty () && !RiContactFind ( d.contact ) ) { Warn ( d.source, 0, "dialogue \"" + d.id + "\": unknown contact \"" + d.contact + "\"" ); ++problems; }
        for ( size_t k = 0; k < d.lines.size (); ++k ) {
            const RiDialogueLine &l = d.lines [k];
            problems += RiActionsValidate ( l.actions, d.source.c_str () );
            if ( !l.next.empty () && d.LineIndex ( l.next ) < 0 ) { Warn ( d.source, 0, "dialogue \"" + d.id + "\": unknown line \"" + l.next + "\"" ); ++problems; }
            for ( size_t c = 0; c < l.choices.size (); ++c ) {
                const RiDialogueChoice &ch = l.choices [c];
                problems += RiActionsValidate ( ch.actions, d.source.c_str () );
                if ( !ch.next.empty () && d.LineIndex ( ch.next ) < 0 ) { Warn ( d.source, 0, "dialogue \"" + d.id + "\": unknown line \"" + ch.next + "\"" ); ++problems; }
                if ( ch.text.empty () ) { Warn ( d.source, 0, "dialogue \"" + d.id + "\": a choice has no text" ); ++problems; }
            }
        }
    }
    return problems;
}


// ---- mail --------------------------------------------------------------------------------

bool RiMailBuild ( const RiJson &spec, RiActionContext &ctx, RiBuiltMail &out, long long &delay )
{
    delay = 0;
    std::string tid;
    if ( spec.IsString () ) tid = spec.string;
    else if ( spec.IsObject () ) tid = spec.GetString ( "template", "" );
    else return false;

    if ( !tid.empty () ) {
        const RiJson *t = RiMailTemplateFind ( tid );
        if ( !t ) { printf ( "DATA : %s: unknown mail template \"%s\"\n", ctx.source.c_str (), tid.c_str () ); return false; }
        ApplyMailFields ( *t, ctx, out, delay );
    }
    if ( spec.IsObject () ) ApplyMailFields ( spec, ctx, out, delay );
    return !out.from.empty () && ( !out.subject.empty () || !out.body.empty () );
}

bool RiCorrespSendMail ( const RiJson &spec, RiActionContext &ctx )
{
    RiBuiltMail mail;
    long long delay = 0;
    if ( !RiMailBuild ( spec, ctx, mail, delay ) ) {
        printf ( "DATA : %s: mail in \"%s\" has no sender or no text (not sent)\n", ctx.source.c_str (), ctx.beat.c_str () );
        return false;
    }
    Send ( mail, delay );
    return true;
}

void RiCorrespTick ()
{
    long long now = g_host->Now ();
    for ( size_t i = 0; i < g_queue.size (); ) {
        if ( g_queue [i].due > now ) { ++i; continue; }
        RiBuiltMail mail = g_queue [i].mail;
        g_queue.erase ( g_queue.begin () + i );
        g_host->Deliver ( mail );
    }
}

int RiCorrespPendingMails () { return (int) g_queue.size (); }


// ---- behaviour ---------------------------------------------------------------------------

void RiCorrespSetHost ( RiCorrespHost *host ) { g_host = host ? host : &g_nullHost; }
RiCorrespHost *RiCorrespGetHost () { return g_host; }

void RiCorrespAddMailHandler ( RiCorrespMailFn fn )
{
    for ( size_t i = 0; i < g_handlers.size (); ++i ) if ( g_handlers [i] == fn ) return;
    if ( fn ) g_handlers.push_back ( fn );
}

RiActionContext RiCorrespContext ( const std::string &storyline, const std::string &what, const std::string &source )
{
    RiActionContext ctx = RiStoryActionContext ( storyline, what );
    ctx.source = source;
    return ctx;
}

bool RiCorrespOnPlayerMail ( const RiOutgoingMail &mail )
{
    const RiContactDef *c = RiContactByAddress ( mail.to );
    if ( !c ) return false;

    if ( RiCorrespIsHostile ( c->id ) ) return c->exclusive;           // no answer at all

    if ( RiStoryOnPlayerMail ( mail ) ) { RiStatAdd ( "corresp.replies", 1 ); return true; }
    for ( size_t i = 0; i < g_handlers.size (); ++i ) if ( g_handlers [i] ( mail ) ) { RiStatAdd ( "corresp.replies", 1 ); return true; }

    RiActionContext ctx = RiCorrespContext ( c->storyline, c->id, c->source );
    int best = RI_MAILMATCH_NO;
    for ( size_t i = 0; i < c->expects.size (); ++i ) {
        const RiExpectation &x = c->expects [i];
        std::string key = c->id + "/" + x.id;
        if ( x.once && g_expectDone.count ( key ) ) continue;
        int m = RiMailMatch ( x.when, mail, &ctx.cond, c->source.c_str () );
        if ( m == RI_MAILMATCH_ENCRYPTED ) best = m;
        if ( m != RI_MAILMATCH_YES ) continue;
        g_expectDone.insert ( key );
        ctx.beat = c->id + "/" + x.id;
        RiActionsRun ( x.actions, ctx );
        RiStatAdd ( "corresp.replies", 1 );
        return true;
    }

    if ( !c->exclusive && best != RI_MAILMATCH_ENCRYPTED ) return false;        // let the vanilla handling have it
    DefaultReply ( *c, mail, best );
    return true;
}

bool RiCorrespKnown ( const std::string &contact )
{
    if ( g_known.count ( contact ) ) return true;
    const RiContactDef *c = RiContactFind ( contact );
    return c && c->knownAtStart;
}

void RiCorrespSetKnown ( const std::string &contact, bool known )
{
    if ( known ) g_known.insert ( contact ); else g_known.erase ( contact );
}

bool RiCorrespIsHostile ( const std::string &contact ) { return g_hostile.count ( contact ) > 0; }

void RiCorrespSetHostile ( const std::string &contact, bool hostile )
{
    if ( hostile ) g_hostile.insert ( contact ); else g_hostile.erase ( contact );
}

std::string RiCorrespPendingCall ( const std::string &contact )
{
    std::map<std::string, std::string>::iterator it = g_pendingCalls.find ( contact );
    return it == g_pendingCalls.end () ? "" : it->second;
}

void RiCorrespSetPendingCall ( const std::string &contact, const std::string &dialogue )
{
    if ( dialogue.empty () ) g_pendingCalls.erase ( contact );
    else g_pendingCalls [contact] = dialogue;
}


// ---- save --------------------------------------------------------------------------------

void RiCorrespStateReset ()
{
    g_known.clear ();
    g_hostile.clear ();
    g_pendingCalls.clear ();
    g_expectDone.clear ();
    g_queue.clear ();
}

static void WriteSet ( FILE *f, const std::set<std::string> &s )
{
    RiWriteInt ( f, (int32_t) s.size () );
    for ( std::set<std::string>::const_iterator it = s.begin (); it != s.end (); ++it ) RiWriteStr ( f, *it );
}

static bool ReadSet ( FILE *f, std::set<std::string> &s )
{
    int32_t n = 0;
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) { std::string v; if ( !RiReadStr ( f, v ) ) return false; s.insert ( v ); }
    return true;
}

void RiCorrespStateSave ( FILE *f )
{
    WriteSet ( f, g_known );
    WriteSet ( f, g_hostile );
    WriteSet ( f, g_expectDone );
    RiWriteInt ( f, (int32_t) g_pendingCalls.size () );
    for ( std::map<std::string, std::string>::const_iterator it = g_pendingCalls.begin (); it != g_pendingCalls.end (); ++it ) { RiWriteStr ( f, it->first ); RiWriteStr ( f, it->second ); }

    RiWriteInt ( f, (int32_t) g_queue.size () );
    for ( size_t i = 0; i < g_queue.size (); ++i ) {
        const RiBuiltMail &m = g_queue [i].mail;
        RiWriteI64 ( f, g_queue [i].due );
        RiWriteStr ( f, m.from ); RiWriteStr ( f, m.subject ); RiWriteStr ( f, m.body );
        RiWriteInt ( f, m.hasAttachment ? 1 : 0 );
        RiWriteStr ( f, m.attachTitle );
        RiWriteInt ( f, m.attachSize ); RiWriteInt ( f, m.attachEncrypted ); RiWriteInt ( f, m.attachProgram ? 1 : 0 );
        RiWriteInt ( f, (int32_t) ( m.attachVersion * 100.0 + 0.5 ) );
        RiWriteInt ( f, (int32_t) m.links.size () );
        for ( size_t k = 0; k < m.links.size (); ++k ) RiWriteStr ( f, m.links [k] );
        RiWriteInt ( f, (int32_t) m.codes.size () );
        for ( size_t k = 0; k < m.codes.size (); ++k ) { RiWriteStr ( f, m.codes [k].first ); RiWriteStr ( f, m.codes [k].second ); }
    }
}

bool RiCorrespStateLoad ( FILE *f, int version )
{
    if ( version != 1 ) return false;
    RiCorrespStateReset ();
    if ( !ReadSet ( f, g_known ) || !ReadSet ( f, g_hostile ) || !ReadSet ( f, g_expectDone ) ) return false;
    int32_t n = 0;
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string k, v;
        if ( !RiReadStr ( f, k ) || !RiReadStr ( f, v ) ) return false;
        g_pendingCalls [k] = v;
    }
    if ( !RiReadCount ( f, n, 10000 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        PendingMail p; RiBuiltMail &m = p.mail;
        int64_t due = 0; int32_t has = 0, size = 0, enc = 0, prog = 0, ver = 0, count = 0;
        if ( !RiReadI64 ( f, due ) || !RiReadStr ( f, m.from ) || !RiReadStr ( f, m.subject ) || !RiReadStr ( f, m.body ) ) return false;
        if ( !RiReadInt ( f, has ) || !RiReadStr ( f, m.attachTitle ) || !RiReadInt ( f, size ) || !RiReadInt ( f, enc ) || !RiReadInt ( f, prog ) || !RiReadInt ( f, ver ) ) return false;
        p.due = due; m.hasAttachment = has != 0; m.attachSize = size; m.attachEncrypted = enc; m.attachProgram = prog != 0; m.attachVersion = ver / 100.0;
        if ( !RiReadCount ( f, count, 1000 ) ) return false;
        for ( int32_t k = 0; k < count; ++k ) { std::string s; if ( !RiReadStr ( f, s ) ) return false; m.links.push_back ( s ); }
        if ( !RiReadCount ( f, count, 1000 ) ) return false;
        for ( int32_t k = 0; k < count; ++k ) { std::string a, b; if ( !RiReadStr ( f, a ) || !RiReadStr ( f, b ) ) return false; m.codes.push_back ( std::make_pair ( a, b ) ); }
        g_queue.push_back ( p );
    }
    return true;
}
