// ReImagined: the event stream of the sim/UI command layer. See events.h.
// Self-contained (no game headers), so tests/reimagined can link it on its own.

#include "reimagined/cmd/events.h"

#include <deque>
#include <vector>

namespace {

const int CAPACITY = 2048;

struct Event { long long seq; RiJson json; };

std::deque<Event> &Ring ()
{
    static std::deque<Event> ring;
    return ring;
}

long long s_lastSeq = 0;
RiEventStampFn s_stamp = NULL;
RiEventPollHookFn s_pollHook = NULL;
bool s_inPoll = false;

std::vector<RiEventPollHookFn> &ExtraHooks ()
{
    static std::vector<RiEventPollHookFn> hooks;
    return hooks;
}

}   // namespace

void RiEventEmit ( const char *type, const RiJson &data )
{
    Event e;
    e.seq = ++s_lastSeq;
    e.json = RiJson::Object ();
    e.json.Set ( "seq", RiJson::Num ( (double) e.seq ) ).Set ( "type", RiJson::Str ( type ? type : "" ) );
    if ( s_stamp ) s_stamp ( e.json );
    e.json.Set ( "data", data.IsNull () ? RiJson::Object () : data );
    Ring ().push_back ( e );
    while ( (int) Ring ().size () > CAPACITY ) Ring ().pop_front ();
}

RiJson RiEventsSince ( long long since, int max )
{
    if ( !s_inPoll ) {
        s_inPoll = true;
        if ( s_pollHook ) s_pollHook ();
        for ( size_t i = 0; i < ExtraHooks ().size (); ++i ) ExtraHooks () [i] ();
        s_inPoll = false;
    }
    if ( max <= 0 ) max = 1;
    RiJson events = RiJson::Array ();
    long long oldest = Ring ().empty () ? s_lastSeq + 1 : Ring ().front ().seq;
    long long dropped = since + 1 < oldest ? oldest - ( since + 1 ) : 0;
    if ( dropped > s_lastSeq ) dropped = 0;
    long long next = since > s_lastSeq ? s_lastSeq : since;     // a cursor from the future (another process) restarts at now
    for ( size_t i = 0; i < Ring ().size () && (int) events.items.size () < max; ++i ) {
        const Event &e = Ring () [i];
        if ( e.seq <= since ) continue;
        events.Push ( e.json );
        next = e.seq;
    }
    if ( (int) events.items.size () < max ) next = s_lastSeq;      // nothing newer is kept
    RiJson out = RiJson::Object ();
    out.Set ( "next", RiJson::Num ( (double) next ) ).Set ( "dropped", RiJson::Num ( (double) dropped ) ).Set ( "events", events );
    return out;
}

long long RiEventLastSeq ()  { return s_lastSeq; }
int       RiEventCapacity () { return CAPACITY; }
void      RiEventClear ()    { Ring ().clear (); }
void      RiEventSetStamp ( RiEventStampFn fn ) { s_stamp = fn; }
void      RiEventSetPollHook ( RiEventPollHookFn fn ) { s_pollHook = fn; }
void      RiEventAddPollHook ( RiEventPollHookFn fn ) { if ( fn ) ExtraHooks ().push_back ( fn ); }
