// ReImagined (F-MAIL): see replies.h

#include "reimagined/corresp/replies.h"

static bool Has ( const RiJson &when, const char *field ) { return when.IsObject () && when.Has ( field ); }

int RiMailMatch ( const RiJson &when, const RiOutgoingMail &mail, const RiCondContext *ctx, const char *where )
{
    if ( !when.IsObject () ) return RI_MAILMATCH_NO;

    bool wantsAttachment = false;
    if ( Has ( when, "attachment_title" ) ) {
        wantsAttachment = true;
        if ( !mail.hasAttachment || mail.attachTitle != RiCondArg ( when, "attachment_title", ctx ) ) return RI_MAILMATCH_NO;
    }
    if ( Has ( when, "attachment_prefix" ) ) {
        wantsAttachment = true;
        std::string prefix = RiCondArg ( when, "attachment_prefix", ctx );
        if ( !mail.hasAttachment || mail.attachTitle.compare ( 0, prefix.size (), prefix ) != 0 ) return RI_MAILMATCH_NO;
    }
    if ( Has ( when, "body_contains" ) && mail.body.find ( RiCondArg ( when, "body_contains", ctx ) ) == std::string::npos ) return RI_MAILMATCH_NO;
    if ( Has ( when, "subject_contains" ) && mail.subject.find ( RiCondArg ( when, "subject_contains", ctx ) ) == std::string::npos ) return RI_MAILMATCH_NO;
    if ( Has ( when, "cond" ) && !RiCondCheck ( *when.Get ( "cond" ), ctx, where ) ) return RI_MAILMATCH_NO;

    if ( wantsAttachment && mail.attachEncrypted > 0 && !when.GetBool ( "allow_encrypted", false ) ) return RI_MAILMATCH_ENCRYPTED;
    return RI_MAILMATCH_YES;
}
