// ReImagined (F-BEATS): story engine rules and state. See story.h.
// No engine dependencies, unit tested (ri_story_tests).

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "reimagined/core/saveio.h"
#include "reimagined/corresp/mailtemplate.h"
#include "reimagined/corresp/replies.h"
#include "reimagined/story/story.h"

namespace {

// ---- state -----------------------------------------------------------------------------

struct BeatState
{
    BeatState () : done ( 0 ), doneAt ( -1 ), wasTrue ( 0 ) {}
    int       done;         // times run
    long long doneAt;
    int       wasTrue;      // repeat beats: 'when' was true at the last tick
};

struct MissionState
{
    MissionState () : state ( RI_STORY_MISSION_NONE ), changedAt ( -1 ), acceptedAt ( -1 ) {}
    int       state;
    long long changedAt;
    long long acceptedAt;
};

struct LineState
{
    LineState () : started ( false ), startedAt ( -1 ) {}
    bool      started;
    long long startedAt;
    std::map<std::string, std::string>  cast, vars;
    std::map<std::string, BeatState>    beats;
    std::map<std::string, MissionState> missions;
};

std::map<std::string, int>       g_flags;
std::map<std::string, LineState> g_lines;       // also holds state of storylines whose data file is gone

std::vector<RiStorylineDef *> g_defs;
RiStoryHost  g_nullHost;
RiStoryHost *g_host = &g_nullHost;
bool         g_ticking = false;

void Warn ( const std::string &source, int line, const std::string &msg, std::vector<std::string> *problems = 0 )
{
    if ( line > 0 ) printf ( "DATA : %s:%d: %s\n", source.c_str (), line, msg.c_str () );
    else            printf ( "DATA : %s: %s\n", source.c_str (), msg.c_str () );
    if ( problems ) problems->push_back ( msg );
}

void FreeDef ( RiStorylineDef *d )
{
    if ( !d ) return;
    RiCondFree ( d->startWhen );
    for ( size_t i = 0; i < d->missions.size (); ++i ) {
        RiCondFree ( d->missions [i].complete );
        RiCondFree ( d->missions [i].fallback );
        RiCondFree ( d->missions [i].failWhen );
    }
    for ( size_t i = 0; i < d->beats.size (); ++i ) RiCondFree ( d->beats [i].when );
    delete d;
}

RiJson Member ( const RiJson &j, const char *key )
{
    const RiJson *v = j.Get ( key );
    return v ? *v : RiJson ();
}

std::string Text ( const RiJson &j, const char *key, const char *def = "" )
{
    const RiJson *v = j.Get ( key );
    if ( !v ) return def;
    if ( v->IsString () ) return v->string;
    if ( v->IsArray () ) {                              // list of lines, joined with newlines (easier to write long mails)
        std::string out;
        for ( size_t i = 0; i < v->items.size (); ++i ) {
            if ( i ) out += "\n";
            if ( v->items [i].IsString () ) out += v->items [i].string;
        }
        return out;
    }
    return def;
}

long long Duration ( const RiJson *v, long long def )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (long long) v->number;
    if ( v->IsString () ) { long long d = RiCondDurationMinutes ( v->string ); return d >= 0 ? d : def; }
    return def;
}

bool TokenFn ( const std::string &token, std::string &out, void *user )
{
    const std::string *storyline = (const std::string *) user;
    if ( !storyline ) return false;
    if ( token.compare ( 0, 5, "cast:" ) == 0 ) { out = RiStoryCast ( *storyline, token.substr ( 5 ) ); return !out.empty (); }
    if ( token.compare ( 0, 4, "var:" ) == 0 )  { out = RiStoryVar  ( *storyline, token.substr ( 4 ) ); return !out.empty (); }
    return false;
}

// The context's 'user' points at a storyline id kept alive here (ids of loaded defs and of state entries).
const std::string *StableId ( const std::string &storyline )
{
    static std::set<std::string> ids;
    return &*ids.insert ( storyline ).first;
}

std::string ExpandFn ( const std::string &text, void *user ) { return RiTokenExpand ( text, TokenFn, user ); }

RiCondContext CondContext ( const std::string &storyline, long long beatMinutes )
{
    RiCondContext c;
    c.beatMinutes = beatMinutes;
    c.expand = ExpandFn;
    c.user = (void *) StableId ( storyline );
    c.storyline = storyline;
    return c;
}

void SetMissionState ( const RiStorylineDef &def, const RiStoryMissionDef &m, int state )
{
    MissionState &ms = g_lines [def.id].missions [m.id];
    ms.state = state;
    ms.changedAt = g_host->Now ();
    if ( state == RI_STORY_MISSION_ACCEPTED ) ms.acceptedAt = ms.changedAt;
}

void RunList ( const RiStorylineDef &def, const std::string &what, const RiJson &actions, long long beatMinutes )
{
    if ( actions.IsNull () ) return;
    RiActionContext ctx = RiStoryActionContext ( def.id, what );
    ctx.source = def.source;
    ctx.cond.beatMinutes = beatMinutes;
    RiActionsRun ( actions, ctx );
}

void Accept ( const RiStorylineDef &def, const RiStoryMissionDef &m )
{
    SetMissionState ( def, m, RI_STORY_MISSION_ACCEPTED );
    RunList ( def, m.id, m.onAccept, g_host->Now () );
}

void Complete ( const RiStorylineDef &def, const RiStoryMissionDef &m )
{
    int state = RiStoryMissionState ( def.id, m.id );
    if ( state == RI_STORY_MISSION_DONE || state == RI_STORY_MISSION_FAILED ) return;
    SetMissionState ( def, m, RI_STORY_MISSION_DONE );
    g_host->RemoveMission ( def, m );
    g_host->MissionDone ( def, m );
    RunList ( def, m.id, m.onDone, g_host->Now () );
}

void Fail ( const RiStorylineDef &def, const RiStoryMissionDef &m )
{
    int state = RiStoryMissionState ( def.id, m.id );
    if ( state == RI_STORY_MISSION_DONE || state == RI_STORY_MISSION_FAILED ) return;
    SetMissionState ( def, m, RI_STORY_MISSION_FAILED );
    g_host->RemoveMission ( def, m );
    g_host->MissionFailed ( def, m );
    RunList ( def, m.id, m.onFail, g_host->Now () );
}

void RunBeat ( const RiStorylineDef &def, const RiStoryBeatDef &b, long long basis )
{
    BeatState &bs = g_lines [def.id].beats [b.id];
    bs.done++;
    bs.doneAt = g_host->Now ();
    RunList ( def, b.id, b.actions, basis );
}

void StartLine ( const RiStorylineDef &def )
{
    LineState &ls = g_lines [def.id];
    if ( ls.started ) return;
    ls.started = true;
    ls.startedAt = g_host->Now ();
    g_host->FillCast ( def );
    RunList ( def, "on_start", def.onStart, ls.startedAt );
}

void TickMissions ( const RiStorylineDef &def )
{
    long long now = g_host->Now ();
    for ( size_t i = 0; i < def.missions.size (); ++i ) {
        const RiStoryMissionDef &m = def.missions [i];
        MissionState ms = g_lines [def.id].missions [m.id];

        if ( ms.state == RI_STORY_MISSION_OFFERED ) {
            if ( g_host->PlayerHasMission ( def, m ) ) Accept ( def, m );
            continue;
        }
        if ( ms.state != RI_STORY_MISSION_ACCEPTED ) continue;

        RiCondContext cc = CondContext ( def.id, ms.acceptedAt );
        const RiCond *complete = ( m.fallback && !g_host->PuzzlesAvailable () ) ? m.fallback : m.complete;
        if ( complete && RiCondEval ( complete, &cc ) ) { Complete ( def, m ); continue; }
        if ( ( m.failWhen && RiCondEval ( m.failWhen, &cc ) ) || ( m.deadline >= 0 && now > ms.acceptedAt + m.deadline ) ) { Fail ( def, m ); continue; }

        // A story mission cannot be abandoned: it comes back.
        if ( !g_host->PlayerHasMission ( def, m ) ) g_host->GiveMission ( def, m );
    }
}

// Time the beat's "after" was satisfied, or -1 if not yet.
long long Basis ( const RiStorylineDef &def, const RiStoryBeatDef &b )
{
    LineState &ls = g_lines [def.id];
    if ( !b.afterBeat.empty () ) {
        std::map<std::string, BeatState>::iterator it = ls.beats.find ( b.afterBeat );
        return it != ls.beats.end () && it->second.done > 0 ? it->second.doneAt : -1;
    }
    if ( !b.afterMission.empty () ) {
        std::map<std::string, MissionState>::iterator it = ls.missions.find ( b.afterMission );
        if ( it == ls.missions.end () ) return -1;
        int want = b.afterMissionState == "failed" ? RI_STORY_MISSION_FAILED : b.afterMissionState == "accepted" ? RI_STORY_MISSION_ACCEPTED : RI_STORY_MISSION_DONE;
        if ( want == RI_STORY_MISSION_ACCEPTED && it->second.state >= RI_STORY_MISSION_ACCEPTED ) return it->second.acceptedAt;
        return it->second.state == want ? it->second.changedAt : -1;
    }
    return ls.startedAt;
}

void TickBeats ( const RiStorylineDef &def )
{
    long long now = g_host->Now ();
    for ( size_t i = 0; i < def.beats.size (); ++i ) {
        const RiStoryBeatDef &b = def.beats [i];
        BeatState bs = g_lines [def.id].beats [b.id];
        if ( bs.done > 0 && !b.repeat ) continue;

        long long basis = Basis ( def, b );
        bool ready = basis >= 0 && now >= basis + b.delay;
        if ( ready && b.when ) {
            RiCondContext cc = CondContext ( def.id, basis );
            ready = RiCondEval ( b.when, &cc );
        }
        if ( b.repeat ) {
            bool edge = ready && !bs.wasTrue;
            g_lines [def.id].beats [b.id].wasTrue = ready ? 1 : 0;
            if ( !b.when ) edge = ready && bs.done == 0;            // nothing to re-arm it: once
            if ( edge ) RunBeat ( def, b, basis );
        }
        else if ( ready ) RunBeat ( def, b, basis );
    }
}

// ---- pure actions ----------------------------------------------------------------------

void A_SetFlag ( const RiJson &a, RiActionContext &ctx )
{
    std::string name = RiActionArg ( a, "name", ctx );
    int value = 1;
    const RiJson *v = a.Get ( "value" );
    if ( v && v->IsNumber () ) value = (int) v->number;
    if ( v && v->IsBool () ) value = v->boolean ? 1 : 0;
    if ( !name.empty () ) RiStorySetFlag ( name.c_str (), value );
}

void A_ClearFlag ( const RiJson &a, RiActionContext &ctx )
{
    std::string name = RiActionArg ( a, "name", ctx );
    if ( !name.empty () ) RiStorySetFlag ( name.c_str (), 0 );
}

void A_SetVar ( const RiJson &a, RiActionContext &ctx )
{
    if ( !a.IsObject () ) return;
    RiStorySetVar ( ctx.storyline, RiActionArg ( a, "name", ctx ), RiActionArg ( a, "value", ctx ) );
}

void A_Start ( const RiJson &a, RiActionContext &ctx ) { RiStoryStart ( RiActionArg ( a, "storyline", ctx ).c_str () ); }

const RiStorylineDef *LineFor ( RiActionContext &ctx, std::string &id )
{
    std::string storyline = ctx.storyline;
    size_t dot = id.find ( '.' );
    if ( dot != std::string::npos ) { storyline = id.substr ( 0, dot ); id = id.substr ( dot + 1 ); }
    return RiStoryFind ( storyline );
}

void A_Mission ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "id", ctx );
    const RiStorylineDef *def = LineFor ( ctx, id );
    const RiStoryMissionDef *m = def ? def->Mission ( id ) : 0;
    if ( !m ) { printf ( "DATA : %s: action \"mission\": unknown mission \"%s\"\n", ctx.source.c_str (), id.c_str () ); return; }
    if ( RiStoryMissionState ( def->id, m->id ) != RI_STORY_MISSION_NONE ) return;         // idempotent

    std::string how = a.IsObject () ? a.GetString ( "post", m->bbs ? "bbs" : "give" ) : ( m->bbs ? "bbs" : "give" );
    if ( how == "bbs" ) {
        SetMissionState ( *def, *m, RI_STORY_MISSION_OFFERED );
        g_host->OfferMission ( *def, *m );
    }
    else {
        g_host->GiveMission ( *def, *m );
        Accept ( *def, *m );
    }
}

void A_CompleteMission ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "id", ctx );
    const RiStorylineDef *def = LineFor ( ctx, id );
    if ( def ) RiStoryCompleteMission ( def->id, id );
}

void A_FailMission ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "id", ctx );
    const RiStorylineDef *def = LineFor ( ctx, id );
    if ( def ) RiStoryFailMission ( def->id, id );
}

void A_RunBeat ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "id", ctx );
    const RiStorylineDef *def = LineFor ( ctx, id );
    if ( def ) RiStoryRunBeat ( def->id, id );
}

RI_REGISTER_ACTION ( "set_flag", A_SetFlag );
RI_REGISTER_ACTION ( "clear_flag", A_ClearFlag );
RI_REGISTER_ACTION ( "set_var", A_SetVar );
RI_REGISTER_ACTION ( "start", A_Start );
RI_REGISTER_ACTION ( "mission", A_Mission );
RI_REGISTER_ACTION ( "complete_mission", A_CompleteMission );
RI_REGISTER_ACTION ( "fail_mission", A_FailMission );
RI_REGISTER_ACTION ( "run_beat", A_RunBeat );

// ---- conditions on story state ---------------------------------------------------------

bool SplitId ( const RiJson &a, const RiCondContext *ctx, const char *field, std::string &storyline, std::string &id )
{
    id = RiCondArg ( a, field, ctx );
    storyline = ctx ? ctx->storyline : "";
    size_t dot = id.find ( '.' );
    if ( dot != std::string::npos ) { storyline = id.substr ( 0, dot ); id = id.substr ( dot + 1 ); }
    return !id.empty ();
}

bool C_Beat ( const RiJson &a, const RiCondContext *ctx )           // { "beat": "invite" } or "sinkhole.invite"
{
    std::string storyline, id;
    return SplitId ( a, ctx, "id", storyline, id ) && RiStoryBeatDone ( storyline, id );
}

bool C_Storyline ( const RiJson &a, const RiCondContext *ctx )      // { "storyline": "echoes" }: started
{
    return RiStoryStarted ( RiCondArg ( a, "id", ctx ) );
}

bool C_Var ( const RiJson &a, const RiCondContext *ctx )            // { "var": { "name": "x", "equals": "y" } }; without equals: is set
{
    std::string value = RiStoryVar ( ctx ? ctx->storyline : "", RiCondArg ( a, "name", ctx ) );
    if ( RiCondHasArg ( a, "equals" ) ) return value == RiCondArg ( a, "equals", ctx );
    return !value.empty ();
}

RI_REGISTER_COND ( "beat", C_Beat );
RI_REGISTER_COND ( "storyline", C_Storyline );
RI_REGISTER_COND ( "var", C_Var );

} // namespace


// ---- definitions -------------------------------------------------------------------------

const RiStoryMissionDef *RiStorylineDef::Mission ( const std::string &mid ) const
{
    for ( size_t i = 0; i < missions.size (); ++i ) if ( missions [i].id == mid ) return &missions [i];
    return 0;
}

const RiStoryBeatDef *RiStorylineDef::Beat ( const std::string &bid ) const
{
    int i = BeatIndex ( bid );
    return i >= 0 ? &beats [i] : 0;
}

int RiStorylineDef::BeatIndex ( const std::string &bid ) const
{
    for ( size_t i = 0; i < beats.size (); ++i ) if ( beats [i].id == bid ) return (int) i;
    return -1;
}

void RiStoryClearDefs ()
{
    for ( size_t i = 0; i < g_defs.size (); ++i ) FreeDef ( g_defs [i] );
    g_defs.clear ();
}

int RiStoryCount () { return (int) g_defs.size (); }
const RiStorylineDef *RiStoryAt ( int index ) { return index >= 0 && index < (int) g_defs.size () ? g_defs [index] : 0; }

const RiStorylineDef *RiStoryFind ( const std::string &id )
{
    for ( size_t i = 0; i < g_defs.size (); ++i ) if ( g_defs [i]->id == id ) return g_defs [i];
    return 0;
}

bool RiStoryAddFromJson ( const RiJson &root, const std::string &source, std::string &error )
{
    const RiJson *s = root.Get ( "storyline" );
    if ( !s || !s->IsObject () ) { error = "no \"storyline\" object"; return false; }
    std::string id = s->GetString ( "id", "" );
    if ( id.empty () || id.find ( '.' ) != std::string::npos || id.find ( ' ' ) != std::string::npos ) { error = "storyline needs an \"id\" without dots or spaces"; return false; }

    size_t at = g_defs.size ();
    for ( size_t i = 0; i < g_defs.size (); ++i ) if ( g_defs [i]->id == id ) { at = i; break; }
    if ( s->GetBool ( "remove", false ) ) {
        if ( at < g_defs.size () ) { FreeDef ( g_defs [at] ); g_defs.erase ( g_defs.begin () + at ); }
        return true;
    }

    RiStorylineDef *d = new RiStorylineDef ();
    d->id = id;
    d->source = source;
    d->act = s->GetInt ( "act", 0 );
    d->cast = Member ( *s, "cast" );
    d->onStart = Member ( *s, "on_start" );
    std::string where = source + " (" + id + ")";

    const RiJson *start = s->Get ( "start" );
    if ( start && start->IsString () && ( start->string == "new_game" || start->string == "always" ) ) d->startMode = RI_STORY_START_ALWAYS;
    else if ( start && start->IsObject () ) { d->startMode = RI_STORY_START_WHEN; d->startWhen = RiCondParse ( *start, where.c_str () ); }
    else d->startMode = RI_STORY_START_MANUAL;

    const RiJson *missions = s->Get ( "missions" );
    if ( missions && missions->IsArray () ) for ( size_t i = 0; i < missions->items.size (); ++i ) {
        const RiJson &j = missions->items [i];
        RiStoryMissionDef m;
        m.id = j.GetString ( "id", "" );
        m.title = Text ( j, "title" );
        if ( m.id.empty () || m.title.empty () ) { Warn ( source, j.line, "mission needs \"id\" and \"title\" (skipped)" ); continue; }
        if ( d->Mission ( m.id ) ) { Warn ( source, j.line, "duplicate mission \"" + m.id + "\" (skipped)" ); continue; }
        m.employer = Text ( j, "employer", "Unknown" );
        m.contact = Text ( j, "contact" );
        m.details = Text ( j, "details" );
        m.fullDetails = Text ( j, "full_details", m.details.c_str () );
        m.payment = j.GetInt ( "payment", 0 );
        m.difficulty = j.GetInt ( "difficulty", 4 );
        m.minRating = j.GetInt ( "min_rating", 0 );
        m.bbs = j.GetBool ( "bbs", false );
        if ( j.Has ( "complete" ) )  m.complete = RiCondParse ( *j.Get ( "complete" ), where.c_str () );
        if ( j.Has ( "fallback" ) )  m.fallback = RiCondParse ( *j.Get ( "fallback" ), where.c_str () );
        if ( j.Has ( "fail_when" ) ) m.failWhen = RiCondParse ( *j.Get ( "fail_when" ), where.c_str () );
        m.deadline = Duration ( j.Get ( "deadline" ), -1 );
        m.reply = Member ( j, "reply" );
        m.onDone = Member ( j, "on_done" );
        m.onFail = Member ( j, "on_fail" );
        m.onAccept = Member ( j, "on_accept" );
        m.links = Member ( j, "links" );
        m.doneSubject = Text ( j, "done_subject" );
        m.doneBody = Text ( j, "done_body" );
        m.failSubject = Text ( j, "fail_subject" );
        m.failBody = Text ( j, "fail_body" );
        d->missions.push_back ( m );
    }

    const RiJson *beats = s->Get ( "beats" );
    if ( beats && beats->IsArray () ) for ( size_t i = 0; i < beats->items.size (); ++i ) {
        const RiJson &j = beats->items [i];
        RiStoryBeatDef b;
        b.id = j.GetString ( "id", "" );
        if ( b.id.empty () ) { Warn ( source, j.line, "beat needs an \"id\" (skipped)" ); continue; }
        if ( d->Beat ( b.id ) ) { Warn ( source, j.line, "duplicate beat \"" + b.id + "\" (skipped)" ); continue; }
        const RiJson *after = j.Get ( "after" );
        if ( after && after->IsString () ) b.afterBeat = after->string;
        else if ( after && after->IsObject () ) {
            b.afterBeat = after->GetString ( "beat", "" );
            b.afterMission = after->GetString ( "mission", "" );
            b.afterMissionState = after->GetString ( "state", "done" );
            b.delay = Duration ( after->Get ( "delay" ), 0 );
        }
        if ( j.Has ( "delay" ) ) b.delay = Duration ( j.Get ( "delay" ), 0 );
        if ( j.Has ( "when" ) ) b.when = RiCondParse ( *j.Get ( "when" ), where.c_str () );
        b.actions = Member ( j, "do" );
        b.repeat = j.GetBool ( "repeat", false );
        d->beats.push_back ( b );
    }

    if ( at < g_defs.size () ) { FreeDef ( g_defs [at] ); g_defs [at] = d; }
    else g_defs.push_back ( d );
    return true;
}

int RiStoryValidate ( const RiStorylineDef &def, std::vector<std::string> *problems )
{
    int before = problems ? (int) problems->size () : 0, count = 0;
    std::vector<std::string> local;
    std::vector<std::string> &out = problems ? *problems : local;

    if ( def.act != 0 && def.act < 100 ) Warn ( def.source, 0, "storyline \"" + def.id + "\": \"act\" must be 100 or more", &out );
    for ( int i = 0; i < RiStoryCount (); ++i ) {
        const RiStorylineDef *o = RiStoryAt ( i );
        if ( o != &def && def.act != 0 && o->act == def.act ) Warn ( def.source, 0, "storyline \"" + def.id + "\": act number already used by \"" + o->id + "\"", &out );
    }
    if ( def.startMode == RI_STORY_START_WHEN && RiCondIsConstFalse ( def.startWhen ) ) Warn ( def.source, 0, "storyline \"" + def.id + "\": \"start\" condition is always false", &out );
    count += RiActionsValidate ( def.onStart, def.source.c_str () );

    for ( size_t i = 0; i < def.missions.size (); ++i ) {
        const RiStoryMissionDef &m = def.missions [i];
        if ( !m.complete && !m.reply.IsObject () ) Warn ( def.source, 0, "mission \"" + m.id + "\" has no \"complete\" condition and no \"reply\"", &out );
        if ( m.complete && RiCondIsConstFalse ( m.complete ) && !m.reply.IsObject () ) Warn ( def.source, 0, "mission \"" + m.id + "\": \"complete\" is always false", &out );
        if ( m.title.size () >= 128 ) Warn ( def.source, 0, "mission \"" + m.id + "\": title longer than 127 characters", &out );
        for ( size_t k = 0; k < i; ++k ) if ( def.missions [k].title == m.title ) Warn ( def.source, 0, "mission \"" + m.id + "\": title must be unique", &out );
        count += RiActionsValidate ( m.onDone, def.source.c_str () ) + RiActionsValidate ( m.onFail, def.source.c_str () ) + RiActionsValidate ( m.onAccept, def.source.c_str () );
    }

    for ( size_t i = 0; i < def.beats.size (); ++i ) {
        const RiStoryBeatDef &b = def.beats [i];
        if ( !b.afterBeat.empty () && !def.Beat ( b.afterBeat ) ) Warn ( def.source, 0, "beat \"" + b.id + "\": \"after\" names unknown beat \"" + b.afterBeat + "\"", &out );
        if ( !b.afterMission.empty () && !def.Mission ( b.afterMission ) ) Warn ( def.source, 0, "beat \"" + b.id + "\": \"after\" names unknown mission \"" + b.afterMission + "\"", &out );
        if ( b.when && RiCondIsConstFalse ( b.when ) ) Warn ( def.source, 0, "beat \"" + b.id + "\": \"when\" is always false", &out );
        count += RiActionsValidate ( b.actions, def.source.c_str () );

        // cycle in the "after" chain
        std::set<std::string> seen;
        const RiStoryBeatDef *p = &b;
        while ( p && !p->afterBeat.empty () ) {
            if ( !seen.insert ( p->id ).second ) { Warn ( def.source, 0, "beat \"" + b.id + "\": cycle in \"after\"", &out ); break; }
            p = def.Beat ( p->afterBeat );
        }
    }
    return count + (int) out.size () - before;
}


// ---- state -------------------------------------------------------------------------------

void RiStorySetHost ( RiStoryHost *host ) { g_host = host ? host : &g_nullHost; }

bool RiStoryFlag ( const char *name ) { return RiStoryFlagValue ( name ) != 0; }

int RiStoryFlagValue ( const char *name )
{
    std::map<std::string, int>::iterator it = g_flags.find ( name ? name : "" );
    return it == g_flags.end () ? 0 : it->second;
}

void RiStorySetFlag ( const char *name, int value )
{
    if ( !name || !*name ) return;
    if ( value == 0 ) g_flags.erase ( name );
    else g_flags [name] = value;
}

const std::map<std::string, int> &RiStoryFlags () { return g_flags; }

std::string RiStoryVar ( const std::string &storyline, const std::string &name )
{
    std::map<std::string, LineState>::iterator l = g_lines.find ( storyline );
    if ( l == g_lines.end () ) return "";
    std::map<std::string, std::string>::iterator it = l->second.vars.find ( name );
    return it == l->second.vars.end () ? "" : it->second;
}

void RiStorySetVar ( const std::string &storyline, const std::string &name, const std::string &value )
{
    if ( name.empty () ) return;
    g_lines [storyline].vars [name] = value;
}

std::string RiStoryCast ( const std::string &storyline, const std::string &role )
{
    std::map<std::string, LineState>::iterator l = g_lines.find ( storyline );
    if ( l == g_lines.end () ) return "";
    std::map<std::string, std::string>::iterator it = l->second.cast.find ( role );
    return it == l->second.cast.end () ? "" : it->second;
}

void RiStorySetCast ( const std::string &storyline, const std::string &role, const std::string &person )
{
    if ( role.empty () ) return;
    g_lines [storyline].cast [role] = person;
}

bool RiStoryStarted ( const std::string &storyline )
{
    std::map<std::string, LineState>::iterator l = g_lines.find ( storyline );
    return l != g_lines.end () && l->second.started;
}

long long RiStoryBeatTime ( const std::string &storyline, const std::string &beat )
{
    std::map<std::string, LineState>::iterator l = g_lines.find ( storyline );
    if ( l == g_lines.end () ) return -1;
    std::map<std::string, BeatState>::iterator it = l->second.beats.find ( beat );
    return it != l->second.beats.end () && it->second.done > 0 ? it->second.doneAt : -1;
}

bool RiStoryBeatDone ( const std::string &storyline, const std::string &beat ) { return RiStoryBeatTime ( storyline, beat ) >= 0; }

int RiStoryMissionState ( const std::string &storyline, const std::string &mission )
{
    std::map<std::string, LineState>::iterator l = g_lines.find ( storyline );
    if ( l == g_lines.end () ) return RI_STORY_MISSION_NONE;
    std::map<std::string, MissionState>::iterator it = l->second.missions.find ( mission );
    return it == l->second.missions.end () ? RI_STORY_MISSION_NONE : it->second.state;
}


// ---- engine ------------------------------------------------------------------------------

RiActionContext RiStoryActionContext ( const std::string &storyline, const std::string &beat )
{
    RiActionContext ctx;
    ctx.storyline = storyline;
    ctx.beat = beat;
    const RiStorylineDef *def = RiStoryFind ( storyline );
    if ( def ) ctx.source = def->source;
    long long t = RiStoryBeatTime ( storyline, beat );
    ctx.cond = CondContext ( storyline, t >= 0 ? t : g_host->Now () );
    return ctx;
}

std::string RiStoryExpand ( const std::string &storyline, const std::string &text )
{
    return RiTokenExpand ( text, TokenFn, (void *) StableId ( storyline ) );
}

void RiStoryStart ( const char *storyline )
{
    const RiStorylineDef *def = RiStoryFind ( storyline ? storyline : "" );
    if ( def ) StartLine ( *def );
}

void RiStoryTick ()
{
    if ( g_ticking ) return;                    // an action must not re-enter the engine
    g_ticking = true;
    for ( size_t i = 0; i < g_defs.size (); ++i ) {
        const RiStorylineDef &def = *g_defs [i];
        if ( !RiStoryStarted ( def.id ) ) {
            bool start = def.startMode == RI_STORY_START_ALWAYS;
            if ( def.startMode == RI_STORY_START_WHEN ) {
                RiCondContext cc = CondContext ( def.id, -1 );
                start = RiCondEval ( def.startWhen, &cc );
            }
            if ( !start ) continue;
            StartLine ( def );
        }
        TickMissions ( def );
        TickBeats ( def );
    }
    g_ticking = false;
}

bool RiStoryRunBeat ( const std::string &storyline, const std::string &beat )
{
    const RiStorylineDef *def = RiStoryFind ( storyline );
    const RiStoryBeatDef *b = def ? def->Beat ( beat ) : 0;
    if ( !b ) return false;
    StartLine ( *def );
    RunBeat ( *def, *b, g_host->Now () );
    return true;
}

bool RiStoryRunScene ( int act, int scene )
{
    if ( act < 100 ) return false;
    for ( size_t i = 0; i < g_defs.size (); ++i ) {
        if ( g_defs [i]->act != act ) continue;
        if ( scene >= 0 && scene < (int) g_defs [i]->beats.size () ) RiStoryRunBeat ( g_defs [i]->id, g_defs [i]->beats [scene].id );
        return true;
    }
    printf ( "ReImagined story: no storyline for act %d (scene %d ignored)\n", act, scene );
    return true;                                // still ours: vanilla must not see act >= 100
}

void RiStoryCompleteMission ( const std::string &storyline, const std::string &mission )
{
    const RiStorylineDef *def = RiStoryFind ( storyline );
    const RiStoryMissionDef *m = def ? def->Mission ( mission ) : 0;
    if ( m ) Complete ( *def, *m );
}

void RiStoryFailMission ( const std::string &storyline, const std::string &mission )
{
    const RiStorylineDef *def = RiStoryFind ( storyline );
    const RiStoryMissionDef *m = def ? def->Mission ( mission ) : 0;
    if ( m ) Fail ( *def, *m );
}

bool RiStoryOnPlayerMail ( const RiOutgoingMail &mail )
{
    for ( size_t i = 0; i < g_defs.size (); ++i ) {
        const RiStorylineDef &def = *g_defs [i];
        if ( !RiStoryStarted ( def.id ) ) continue;
        for ( size_t k = 0; k < def.missions.size (); ++k ) {
            const RiStoryMissionDef &m = def.missions [k];
            if ( !m.reply.IsObject () || RiStoryMissionState ( def.id, m.id ) != RI_STORY_MISSION_ACCEPTED ) continue;
            RiCondContext cc = CondContext ( def.id, g_host->Now () );
            if ( RiMailMatch ( m.reply, mail, &cc, def.source.c_str () ) != RI_MAILMATCH_YES ) continue;
            Complete ( def, m );
            return true;
        }
    }
    return false;
}


// ---- save --------------------------------------------------------------------------------

void RiStoryStateReset ()
{
    g_flags.clear ();
    g_lines.clear ();
    g_ticking = false;
}

static void WriteMap ( FILE *f, const std::map<std::string, std::string> &m )
{
    RiWriteInt ( f, (int32_t) m.size () );
    for ( std::map<std::string, std::string>::const_iterator it = m.begin (); it != m.end (); ++it ) { RiWriteStr ( f, it->first ); RiWriteStr ( f, it->second ); }
}

static bool ReadMap ( FILE *f, std::map<std::string, std::string> &m )
{
    int32_t n = 0;
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string k, v;
        if ( !RiReadStr ( f, k ) || !RiReadStr ( f, v ) ) return false;
        m [k] = v;
    }
    return true;
}

void RiStoryStateSave ( FILE *f )
{
    RiWriteInt ( f, (int32_t) g_flags.size () );
    for ( std::map<std::string, int>::const_iterator it = g_flags.begin (); it != g_flags.end (); ++it ) { RiWriteStr ( f, it->first ); RiWriteInt ( f, it->second ); }

    RiWriteInt ( f, (int32_t) g_lines.size () );
    for ( std::map<std::string, LineState>::const_iterator l = g_lines.begin (); l != g_lines.end (); ++l ) {
        const LineState &ls = l->second;
        RiWriteStr ( f, l->first );
        RiWriteInt ( f, ls.started ? 1 : 0 );
        RiWriteI64 ( f, ls.startedAt );
        WriteMap ( f, ls.cast );
        WriteMap ( f, ls.vars );
        RiWriteInt ( f, (int32_t) ls.beats.size () );
        for ( std::map<std::string, BeatState>::const_iterator b = ls.beats.begin (); b != ls.beats.end (); ++b ) {
            RiWriteStr ( f, b->first ); RiWriteInt ( f, b->second.done ); RiWriteI64 ( f, b->second.doneAt ); RiWriteInt ( f, b->second.wasTrue );
        }
        RiWriteInt ( f, (int32_t) ls.missions.size () );
        for ( std::map<std::string, MissionState>::const_iterator m = ls.missions.begin (); m != ls.missions.end (); ++m ) {
            RiWriteStr ( f, m->first ); RiWriteInt ( f, m->second.state ); RiWriteI64 ( f, m->second.changedAt ); RiWriteI64 ( f, m->second.acceptedAt );
        }
    }
}

bool RiStoryStateLoad ( FILE *f, int version )
{
    if ( version != 1 ) return false;
    RiStoryStateReset ();
    int32_t n = 0;
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string k; int32_t v = 0;
        if ( !RiReadStr ( f, k ) || !RiReadInt ( f, v ) ) return false;
        g_flags [k] = v;
    }
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string id; int32_t started = 0, count = 0; int64_t at = 0;
        if ( !RiReadStr ( f, id ) || !RiReadInt ( f, started ) || !RiReadI64 ( f, at ) ) return false;
        LineState &ls = g_lines [id];
        ls.started = started != 0;
        ls.startedAt = at;
        if ( !ReadMap ( f, ls.cast ) || !ReadMap ( f, ls.vars ) ) return false;
        if ( !RiReadCount ( f, count ) ) return false;
        for ( int32_t k = 0; k < count; ++k ) {
            std::string bid; BeatState bs; int32_t done = 0, was = 0; int64_t t = 0;
            if ( !RiReadStr ( f, bid ) || !RiReadInt ( f, done ) || !RiReadI64 ( f, t ) || !RiReadInt ( f, was ) ) return false;
            bs.done = done; bs.doneAt = t; bs.wasTrue = was;
            ls.beats [bid] = bs;
        }
        if ( !RiReadCount ( f, count ) ) return false;
        for ( int32_t k = 0; k < count; ++k ) {
            std::string mid; MissionState ms; int32_t state = 0; int64_t c = 0, a = 0;
            if ( !RiReadStr ( f, mid ) || !RiReadInt ( f, state ) || !RiReadI64 ( f, c ) || !RiReadI64 ( f, a ) ) return false;
            ms.state = state; ms.changedAt = c; ms.acceptedAt = a;
            ls.missions [mid] = ms;
        }
    }
    return true;
}
