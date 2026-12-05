// ReImagined (F-MAIL): see phonecall.h

#include <stdio.h>

#include "reimagined/corresp/phonecall.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/world/phonerules.h"

namespace {

struct Session
{
    Session () : active ( false ), dialogue ( 0 ), line ( -1 ) {}
    bool                 active;
    std::string          contact;
    const RiDialogueDef *dialogue;      // NULL: idle line only
    int                  line;
    std::string          idle;
    std::vector<int>     shown;         // indexes into the line's choices that are offered; -1 = Continue
};

Session g_call;

RiActionContext Context ( const Session &s )
{
    const RiContactDef *c = RiContactFind ( s.contact );
    std::string storyline = s.dialogue && !s.dialogue->storyline.empty () ? s.dialogue->storyline : c ? c->storyline : "";
    return RiCorrespContext ( storyline, s.dialogue ? s.dialogue->id : s.contact, s.dialogue ? s.dialogue->source : c ? c->source : "" );
}

void EnterLine ( int index )
{
    g_call.line = index;
    g_call.shown.clear ();
    if ( !g_call.dialogue || index < 0 || index >= (int) g_call.dialogue->lines.size () ) { g_call.line = -1; return; }
    const RiDialogueLine &l = g_call.dialogue->lines [index];
    RiActionContext ctx = Context ( g_call );
    if ( !l.actions.IsNull () ) RiActionsRun ( l.actions, ctx );

    for ( size_t i = 0; i < l.choices.size (); ++i )
        if ( !l.choices [i].when || RiCondEval ( l.choices [i].when, &ctx.cond ) ) g_call.shown.push_back ( (int) i );

    bool last = l.end || ( l.next.empty () && index + 1 >= (int) g_call.dialogue->lines.size () );
    if ( g_call.shown.empty () && !last ) g_call.shown.push_back ( -1 );        // Continue
}

int NextLine ( const std::string &next, int current )
{
    if ( !next.empty () ) return g_call.dialogue->LineIndex ( next );
    return current + 1 < (int) g_call.dialogue->lines.size () ? current + 1 : -1;
}

} // namespace

std::string RiCallDialogueFor ( const RiContactDef &c )
{
    RiActionContext ctx = RiCorrespContext ( c.storyline, c.id, c.source );
    for ( size_t i = 0; i < c.calls.size (); ++i )
        if ( !c.calls [i].when || RiCondEval ( c.calls [i].when, &ctx.cond ) ) return c.calls [i].dialogue;
    return "";
}

bool RiCallBeginDialogue ( const std::string &contact, const std::string &dialogue )
{
    const RiDialogueDef *d = RiDialogueFind ( dialogue );
    if ( !d ) return false;
    g_call = Session ();
    g_call.active = true;
    g_call.contact = contact;
    g_call.dialogue = d;
    EnterLine ( 0 );
    return true;
}

int RiCallBegin ( const std::string &contact, bool incoming )
{
    RiCallHangUp ();
    const RiContactDef *c = RiContactFind ( contact );
    if ( !c ) return RI_CALL_NOANSWER;

    RiPhoneOutcome outcome = RiPhoneOutcomeForStatus ( RiCorrespGetHost ()->PersonStatus ( c->address ) );
    if ( !outcome.answers ) return outcome.endnote == RI_PHONE_NOTE_NOSERVICE ? RI_CALL_NOSERVICE : outcome.endnote == RI_PHONE_NOTE_CUSTODY ? RI_CALL_CUSTODY : RI_CALL_NOANSWER;
    if ( RiCorrespIsHostile ( contact ) ) return RI_CALL_NOANSWER;

    RiActionContext ctx = RiCorrespContext ( c->storyline, c->id, c->source );
    if ( !incoming && c->answersCalls && !RiCondEval ( c->answersCalls, &ctx.cond ) ) return RI_CALL_NOANSWER;

    std::string dialogue = RiCorrespPendingCall ( contact );            // a call the contact wanted comes first
    if ( !dialogue.empty () ) RiCorrespSetPendingCall ( contact, "" );
    else if ( !incoming ) dialogue = RiCallDialogueFor ( *c );

    RiStatAdd ( incoming ? "corresp.calls_received" : "corresp.calls_made", 1 );
    if ( !dialogue.empty () && RiCallBeginDialogue ( contact, dialogue ) ) return RI_CALL_ANSWERED;

    g_call = Session ();
    g_call.active = true;
    g_call.contact = contact;
    g_call.idle = !c->idleLine.empty () ? RiCondExpand ( c->idleLine, &ctx.cond )
                                        : RiCorrespGetHost ()->Text ( "reimagined.corresp.idle_line", "Not now. I'll be in touch when there is something to say." );
    return RI_CALL_NOTHING;
}

bool RiCallActive () { return g_call.active; }

RiCallView RiCallCurrent ()
{
    RiCallView v;
    v.active = g_call.active;
    v.contact = g_call.contact;
    v.over = true;
    if ( !g_call.active ) return v;
    if ( !g_call.dialogue || g_call.line < 0 ) { v.text = g_call.idle; return v; }

    const RiDialogueLine &l = g_call.dialogue->lines [g_call.line];
    RiActionContext ctx = Context ( g_call );
    v.text = RiCondExpand ( l.say, &ctx.cond );
    for ( size_t i = 0; i < g_call.shown.size (); ++i ) {
        int c = g_call.shown [i];
        v.choices.push_back ( c < 0 ? RiCorrespGetHost ()->Text ( "reimagined.corresp.continue", "Continue" ) : RiCondExpand ( l.choices [c].text, &ctx.cond ) );
    }
    v.over = v.choices.empty ();
    return v;
}

void RiCallChoose ( int index )
{
    if ( !g_call.active || !g_call.dialogue || g_call.line < 0 ) return;
    if ( index < 0 || index >= (int) g_call.shown.size () ) return;
    const RiDialogueLine &l = g_call.dialogue->lines [g_call.line];
    int c = g_call.shown [index];
    int current = g_call.line;

    if ( c < 0 ) { EnterLine ( NextLine ( l.next, current ) ); }
    else {
        RiDialogueChoice choice = l.choices [c];        // copy: actions may reload data in tests
        RiActionContext ctx = Context ( g_call );
        if ( !choice.actions.IsNull () ) RiActionsRun ( choice.actions, ctx );
        if ( !g_call.active ) return;                   // an action ended the call
        if ( choice.end ) { RiCallHangUp (); return; }
        EnterLine ( NextLine ( choice.next, current ) );
    }
    if ( g_call.line < 0 ) RiCallHangUp ();
}

void RiCallHangUp () { g_call = Session (); }
