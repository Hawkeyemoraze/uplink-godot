// ReImagined (UTF-8 strings phase): text probes for the interface, main menu and options group (docs/reimagined/TEXT.md).
// Each probe puts a long UTF-8 text into a fresh object through its setter, saves it, loads it into another object
// with the class's own Save()/Load() and returns the field that came back.
//
// Converted fields without a probe (their class has no Save/Load of its own, or it cannot run in isolation):
// - Options themeName/themeAuthor/themeTitle/themeDescription: Options::Save/Load write the player's real options
//   file (themeName as a length-prefixed string; the other three are read from theme.txt, never saved).
// - RemoteInterface::security_name: Load checks the screen against the live remote host and then builds the remote
//   screen (Create -> RunScreen), so a second object would open a second remote screen. Saved with SaveDynamicString.
// - OptionChange::name, GraphicOptionsInterface/GenericOptionsInterface::optionTYPE, ScrollBox::name,
//   LanInterfaceHighlight::text, ConsoleScreenInterface::currentdir, ClientStatusInterface text fields,
//   ClientConnection convictions/ip: not saved (ClientConnection::Save/Load are empty).
#include <string>

#include "options/options.h"

#include "reimagined/text/textcheck.h"

#include "mmgr.h"

namespace {

// A name longer than the old SIZE_OPTION_NAME slot takes the long-name form in the options file (Option::Save).
std::string Probe_OptionName ( const std::string &text )
{
    Option a, b;
    a.SetName ( text.c_str () );
    a.SetValue ( 7 );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    if ( b.value != 7 ) return "";              // the fields after the name must still line up
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "option.name", Probe_OptionName );

}
