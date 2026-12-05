// ReImagined (B8): what happens when the player phones a person, by the
// person's state. Pure function, unit tested.
//
//   alive      answers after a few rings, voice can be recorded
//   jailed     never answers: rings a long time, then "no answer" and a note that the
//              line is forwarded to a detention facility
//   dead       never answers: the number has been disconnected, so only a couple of
//              rings, then a "not in service" message
//
// Status values are the PERSON_STATUS_* of world/person.h (0 none, 1 in jail, 2 dead).

#ifndef _included_reimagined_phonerules_h
#define _included_reimagined_phonerules_h

struct RiPhoneOutcome
{
    bool answers;
    int  minrings;      // plus a random 0..ringspread-1
    int  ringspread;
    int  endnote;       // RI_PHONE_NOTE_*
};

#define RI_PHONE_NOTE_NONE      0       // "Connection lost (Receiver hung up)" after talking
#define RI_PHONE_NOTE_NOANSWER  1       // "No answer"
#define RI_PHONE_NOTE_CUSTODY   2       // "No answer" + forwarded to a detention facility
#define RI_PHONE_NOTE_NOSERVICE 3       // "This number is not in service"

RiPhoneOutcome RiPhoneOutcomeForStatus ( int personstatus );

#endif
