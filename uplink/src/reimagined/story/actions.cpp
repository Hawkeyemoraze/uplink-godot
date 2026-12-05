// ReImagined (F-BEATS): see actions.h

#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

#include "reimagined/story/actions.h"

namespace {

std::map<std::string, RiActionFn> &Registry ()
{
    static std::map<std::string, RiActionFn> r;
    return r;
}

int g_depth = 0;

bool IsControl ( const std::string &key ) { return key == "if" || key == "then" || key == "else"; }

int RunOne ( const RiJson &a, RiActionContext &ctx )
{
    if ( !a.IsObject () ) { printf ( "DATA : %s: action in \"%s\" must be an object (skipped)\n", ctx.source.c_str (), ctx.beat.c_str () ); return 0; }

    if ( a.Has ( "if" ) ) {
        RiCondContext cc = ctx.cond;
        cc.storyline = ctx.storyline;
        bool yes = RiCondCheck ( *a.Get ( "if" ), &cc, ctx.source.c_str () );
        const RiJson *branch = a.Get ( yes ? "then" : "else" );
        return branch ? RiActionsRun ( *branch, ctx ) : 0;
    }

    int n = 0;
    for ( size_t i = 0; i < a.members.size (); ++i ) {
        const std::string &key = a.members [i].first;
        std::map<std::string, RiActionFn>::iterator it = Registry ().find ( key );
        if ( it == Registry ().end () ) {
            printf ( "DATA : %s: unknown action \"%s\" in \"%s\" (skipped)\n", ctx.source.c_str (), key.c_str (), ctx.beat.c_str () );
            continue;
        }
        it->second ( a.members [i].second, ctx );
        ++n;
    }
    return n;
}

} // namespace

bool RiActionRegister ( const char *key, RiActionFn fn )
{
    if ( !key || !*key || !fn || IsControl ( key ) ) return false;
    if ( Registry ().count ( key ) ) { RiRegistryReportProblem ( "action", "duplicate key \"%s\"", key ); return false; }
    Registry () [key] = fn;
    return true;
}

bool RiActionKnown ( const char *key ) { return key && Registry ().count ( key ) > 0; }

int RiActionsRun ( const RiJson &list, RiActionContext &ctx )
{
    if ( g_depth > 16 ) { printf ( "DATA : %s: actions nested too deeply in \"%s\"\n", ctx.source.c_str (), ctx.beat.c_str () ); return 0; }
    ++g_depth;
    int n = 0;
    if ( list.IsArray () ) for ( size_t i = 0; i < list.items.size (); ++i ) n += RunOne ( list.items [i], ctx );
    else if ( list.IsObject () ) n += RunOne ( list, ctx );
    --g_depth;
    return n;
}

int RiActionsValidate ( const RiJson &list, const char *where )
{
    int problems = 0;
    if ( list.IsNull () ) return 0;
    if ( list.IsObject () ) {
        for ( size_t i = 0; i < list.members.size (); ++i ) {
            const std::string &key = list.members [i].first;
            if ( key == "if" ) continue;
            if ( key == "then" || key == "else" ) { problems += RiActionsValidate ( list.members [i].second, where ); continue; }
            if ( !Registry ().count ( key ) ) {
                printf ( "DATA : %s:%d: unknown action \"%s\"\n", where, list.members [i].second.line, key.c_str () );
                ++problems;
            }
        }
        return problems;
    }
    if ( !list.IsArray () ) { printf ( "DATA : %s:%d: actions must be a list\n", where, list.line ); return 1; }
    for ( size_t i = 0; i < list.items.size (); ++i ) {
        if ( !list.items [i].IsObject () ) { printf ( "DATA : %s:%d: an action must be an object\n", where, list.items [i].line ); ++problems; continue; }
        problems += RiActionsValidate ( list.items [i], where );
    }
    return problems;
}

std::string RiActionArg ( const RiJson &args, const char *field, RiActionContext &ctx, const char *def )
{
    return RiCondArg ( args, field, &ctx.cond, def );
}
