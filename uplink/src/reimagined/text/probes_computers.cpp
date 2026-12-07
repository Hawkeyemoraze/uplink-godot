// ReImagined (UTF-8 strings phase): text probes for computers' and screens' text fields (docs/reimagined/TEXT.md).
// Each probe puts a long UTF-8 text into a fresh object through its setter, saves it, loads it into another object
// with the class's own Save()/Load() and returns the field that came back.
// VLocation::Load and Gateway::Load ask the running game for the save version: with no game running they report a skip.
#include <string>

#include "game/game.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"

#include "reimagined/text/textcheck.h"

#include "mmgr.h"

namespace {

// ---- VLocation ----

std::string Probe_VLocationIp ( const std::string &text )
{
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    VLocation a, b;
    a.SetIP ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.ip.str ();
}
RI_REGISTER_TEXT_PROBE ( "vlocation.ip", Probe_VLocationIp );

std::string Probe_VLocationComputer ( const std::string &text )
{
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    VLocation a, b;
    a.SetComputer ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.computer.str ();
}
RI_REGISTER_TEXT_PROBE ( "vlocation.computer", Probe_VLocationComputer );

// ---- Computer ----

std::string Probe_ComputerName ( const std::string &text )
{
    Computer a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "computer.name", Probe_ComputerName );

std::string Probe_ComputerCompanyName ( const std::string &text )
{
    Computer a, b;
    a.companyname = text;                   // SetCompanyName asserts that the company exists in the world
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.companyname.str ();
}
RI_REGISTER_TEXT_PROBE ( "computer.companyname", Probe_ComputerCompanyName );

std::string Probe_ComputerIp ( const std::string &text )
{
    Computer a, b;
    a.ip = text;                            // SetIP asserts that the location exists in the world
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.ip.str ();
}
RI_REGISTER_TEXT_PROBE ( "computer.ip", Probe_ComputerIp );

// ---- ComputerScreen, PasswordScreen ----

std::string Probe_ScreenMainTitle ( const std::string &text )
{
    ComputerScreen a, b;
    a.SetMainTitle ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.maintitle.str ();
}
RI_REGISTER_TEXT_PROBE ( "computerscreen.maintitle", Probe_ScreenMainTitle );

std::string Probe_ScreenSubTitle ( const std::string &text )
{
    ComputerScreen a, b;
    a.SetSubTitle ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.subtitle.str ();
}
RI_REGISTER_TEXT_PROBE ( "computerscreen.subtitle", Probe_ScreenSubTitle );

std::string Probe_ScreenComputer ( const std::string &text )
{
    ComputerScreen a, b;
    a.SetComputer ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.computer.str ();
}
RI_REGISTER_TEXT_PROBE ( "computerscreen.computer", Probe_ScreenComputer );

std::string Probe_PasswordScreenPassword ( const std::string &text )
{
    PasswordScreen a, b;
    a.SetPassword ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.password.str ();
}
RI_REGISTER_TEXT_PROBE ( "passwordscreen.password", Probe_PasswordScreenPassword );

// ---- Data ----

std::string Probe_DataTitle ( const std::string &text )
{
    Data a, b;
    a.SetTitle ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.title.str ();
}
RI_REGISTER_TEXT_PROBE ( "data.title", Probe_DataTitle );

// ---- Gateway, GatewayDef ----

std::string Probe_GatewayModemType ( const std::string &text )
{
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    GatewayDef def;
    Gateway a, b;
    a.SetGateway ( &def );                  // Save needs a gateway definition (it is copied)
    a.SetModemType ( text.c_str (), 1 );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.modemtype.str ();
}
RI_REGISTER_TEXT_PROBE ( "gateway.modemtype", Probe_GatewayModemType );

std::string Probe_GatewayDefName ( const std::string &text )
{
    GatewayDef a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "gatewaydef.name", Probe_GatewayDefName );

std::string Probe_GatewayDefDescription ( const std::string &text )
{
    GatewayDef a, b;
    a.SetDescription ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.description.str ();
}
RI_REGISTER_TEXT_PROBE ( "gatewaydef.description", Probe_GatewayDefDescription );

std::string Probe_GatewayDefFilename ( const std::string &text )
{
    GatewayDef a, b;
    a.SetFilename ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.filename.str ();
}
RI_REGISTER_TEXT_PROBE ( "gatewaydef.filename", Probe_GatewayDefFilename );

std::string Probe_GatewayDefThumbnail ( const std::string &text )
{
    GatewayDef a, b;
    a.SetThumbnail ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.thumbnail.str ();
}
RI_REGISTER_TEXT_PROBE ( "gatewaydef.thumbnail", Probe_GatewayDefThumbnail );

}   // namespace
