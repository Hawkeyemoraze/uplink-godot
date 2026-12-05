// ReImagined: difficulty knobs (F-DIFF). See difficulty.h.

#include <map>
#include <string>

#include "reimagined/difficulty/difficulty.h"

static std::map<std::string, float> &Knobs ()
{
    static std::map<std::string, float> knobs;
    return knobs;
}

float RiDiff ( const char *knob )
{
    if ( !knob ) return 1.0f;
    std::map<std::string, float>::const_iterator it = Knobs ().find ( knob );
    return it == Knobs ().end () ? 1.0f : it->second;
}

int RiDiffI ( const char *knob, int vanilla )
{
    int v = (int) ( vanilla * RiDiff ( knob ) + 0.5f );
    if ( vanilla >= 1 && v < 1 ) v = 1;
    return v;
}

const char *RiDiffPreset ()
{
    return Knobs ().empty () ? "agent" : "custom";
}

void RiDiffSet ( const char *knob, float value )
{
    if ( knob ) Knobs () [knob] = value;
}

void RiDiffReset ()
{
    Knobs ().clear ();
}
