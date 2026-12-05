// ReImagined (B8): see phonerules.h

#include "reimagined/world/phonerules.h"

RiPhoneOutcome RiPhoneOutcomeForStatus ( int personstatus )
{
    RiPhoneOutcome o;
    switch ( personstatus ) {
        case 0:  o.answers = true;  o.minrings = 2; o.ringspread = 3; o.endnote = RI_PHONE_NOTE_NONE;      break;
        case 1:  o.answers = false; o.minrings = 6; o.ringspread = 3; o.endnote = RI_PHONE_NOTE_CUSTODY;   break;
        case 2:  o.answers = false; o.minrings = 2; o.ringspread = 2; o.endnote = RI_PHONE_NOTE_NOSERVICE; break;
        default: o.answers = false; o.minrings = 6; o.ringspread = 3; o.endnote = RI_PHONE_NOTE_NOANSWER;  break;
    }
    return o;
}
