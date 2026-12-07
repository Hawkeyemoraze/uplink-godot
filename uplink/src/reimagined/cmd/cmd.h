/*

  ReImagined: the sim/UI command layer (docs/reimagined/COMMANDS.md).

  One way in and one way out between the simulation and any interface. The Godot front end,
  the test bot (text and JSON) and smoke modes all drive the game through the same named
  commands, and read what changed from the same event stream (events.h).

  A command takes a JSON object of arguments and returns a JSON object. Each one declares its
  arguments, so the layer checks names and types before the command runs, and cmd.list can
  describe every command to a bot or a UI:

      static bool Cmd_State ( const RiJson &args, RiCmdReply &reply )
      {
          reply.result.Set ( "handle", RiJson::Str ( ... ) );
          return true;                                   // or: return reply.Fail ( "no_target", "..." );
      }
      RI_REGISTER_COMMAND ( "agent.state", Cmd_State, "", RI_CMD_NEEDS_GAME, "The agent's handle, balance and rating" );

  Argument spec: comma-separated "name:type", a trailing '?' marks it optional. Types:
  string, int, number, bool, object, array, any. Example: "ip:string,hops:int?".
  Unknown argument names are refused, so a typo fails loudly instead of being ignored.

  Reply envelope (RiCmdRun):
      {"ok":true, "cmd":"agent.state", "result":{...}}
      {"ok":false,"cmd":"agent.state", "error":{"code":"no_game","message":"..."}}
  Error codes from the layer: bad_request, unknown_command, bad_args, no_game. Commands use
  their own short snake_case codes for everything else.

  Names: "<area>.<verb>" in lower case, never renamed once a bot scenario uses them.

  */

#ifndef _included_reimagined_cmd_h
#define _included_reimagined_cmd_h

#include <string>

#include "reimagined/core/registrar.h"
#include "reimagined/data/rijson.h"

enum
{
    RI_CMD_NEEDS_GAME = 1,      // refused with "no_game" unless an agent is logged in
    RI_CMD_ACTION     = 2,      // changes the game (otherwise a pure query); listed in cmd.list
};

struct RiCmdReply
{
    RiCmdReply () : result ( RiJson::Object () ) {}
    RiJson      result;         // the command fills this in
    std::string code;           // set by Fail
    std::string message;
    bool Fail ( const char *errorCode, const std::string &text ) { code = errorCode; message = text; return false; }
};

typedef bool (*RiCmdFn) ( const RiJson &args, RiCmdReply &reply );

struct RiCmdSpec
{
    const char *name;
    RiCmdFn     fn;
    const char *args;           // argument spec, "" for none
    unsigned    flags;          // RI_CMD_*
    const char *summary;        // one line, for cmd.list
};

bool RiRegisterCommand ( const RiCmdSpec &spec );

int              RiCommandCount ();
const RiCmdSpec *RiGetCommand  ( int index );     // sorted by name
const RiCmdSpec *RiFindCommand ( const std::string &name );

// Runs one command and returns the reply envelope. Never throws; a missing or bad argument
// is a bad_args reply.
RiJson      RiCmdRun     ( const std::string &name, const RiJson &args );
// The same, from and to text: {"cmd":"<name>","args":{...},"id":<any>} -> the envelope as one
// line of JSON, with "id" echoed when given. Used by the C API and the bot.
std::string RiCmdRunText ( const std::string &request );

// Checks args against a spec. Empty error = fine. Exposed for tests.
bool RiCmdCheckArgs ( const char *spec, const RiJson &args, std::string &error );

// Whether an agent is logged in. The game installs this (cmd_game.cpp); tests install their own.
typedef bool (*RiCmdGameCheckFn) ();
void RiCmdSetGameCheck ( RiCmdGameCheckFn fn );

// The game side (cmd_game.cpp): an agent's session is on, running or paused in the game (HUD
// pause, game.speed 0); false at the menu, after game over and before a game exists. Commands
// look the player up only when this is true (paused is still a session, not a log-out).
bool RiCmdInSession ();

struct RiCmdRegistrar { RiCmdRegistrar ( const RiCmdSpec &spec ) { RiRegisterCommand ( spec ); } };

#define RI_REGISTER_COMMAND(name, fn, args, flags, summary) \
    static RiCmdRegistrar RI_UNIQUE_NAME(ri_cmd_) ( RiCmdSpec { name, fn, args, flags, summary } )

#endif
