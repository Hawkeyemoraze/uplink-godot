// ReImagined (F-MAIL): matching the player's outgoing mail against what a contact
// (or a story mission) expects. No engine dependencies, unit tested.
//
//   "when": { "attachment_title": "Intercept export log",    exact title of the attached file
//             "attachment_prefix": "IBI case ",              or a title prefix
//             "allow_encrypted": false,                      default: an encrypted attachment does not match
//             "body_contains": "text", "subject_contains": "text",
//             "cond": { ...F-COND... } }                     and any world condition
//
// Text arguments are token-expanded ({cast:role}, {var:name}) before comparing.

#ifndef _included_reimagined_replies_h
#define _included_reimagined_replies_h

#include <string>

#include "reimagined/cond/cond.h"
#include "reimagined/data/rijson.h"

struct RiOutgoingMail
{
    RiOutgoingMail () : hasAttachment ( false ), attachEncrypted ( 0 ) {}
    std::string to;                 // address (a Person name)
    std::string subject;
    std::string body;
    bool        hasAttachment;
    std::string attachTitle;
    int         attachEncrypted;    // 0: plain
};

#define RI_MAILMATCH_YES            0
#define RI_MAILMATCH_NO             1
#define RI_MAILMATCH_ENCRYPTED      2       // everything fits but the attachment is still encrypted

int RiMailMatch ( const RiJson &when, const RiOutgoingMail &mail, const RiCondContext *ctx, const char *where = "" );

#endif
