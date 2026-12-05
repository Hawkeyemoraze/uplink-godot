// ReImagined (C3): Social Engineering, engine side. Rules and state: serules.h.
#ifndef _included_segame_h
#define _included_segame_h

#define RI_SE_RESULT_UNKNOWN    0       // no such company (or one that cannot be targeted)
#define RI_SE_RESULT_ALERT      1       // company is on alert, no attempt made
#define RI_SE_RESULT_WIN        2       // a login was mailed to the player
#define RI_SE_RESULT_FAIL       3       // the target did not fall for it
#define RI_SE_RESULT_NOACCOUNT  4       // the staff cooperated but the company has no usable login

// One attempt against the staff of company. channel: RI_SE_EMAIL / RI_SE_PHONE, pretext 0..3.
int RiSeAttempt ( const char *company, int channel, int pretext, float version );

#endif
