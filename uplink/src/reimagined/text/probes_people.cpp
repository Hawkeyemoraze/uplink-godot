// ReImagined (UTF-8 strings phase): text probes for people's text fields (docs/reimagined/TEXT.md).
// Each probe puts a long UTF-8 text into a fresh object, saves it, loads it into another and returns the result.
#include <string>

#include "world/connection.h"
#include "world/rating.h"

#include "reimagined/text/textcheck.h"

#include "mmgr.h"

namespace {

std::string Probe_RatingOwner ( const std::string &text )
{
    Rating a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.owner.str ();
}
RI_REGISTER_TEXT_PROBE ( "rating.owner", Probe_RatingOwner );

std::string Probe_ConnectionOwner ( const std::string &text )
{
    Connection a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.owner.str ();
}
RI_REGISTER_TEXT_PROBE ( "connection.owner", Probe_ConnectionOwner );

}   // namespace
