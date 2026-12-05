// ReImagined (F-MAIL): tests for token expansion, mail matching, replies and phone calls.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/mailtemplate.h"
#include "reimagined/corresp/phonecall.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/story/story.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

struct FlagWorld : RiCondWorld
{
    int Flag ( const std::string &n ) { return RiStoryFlagValue ( n.c_str () ); }
};

struct Host : RiCorrespHost
{
    long long now;
    std::vector<RiBuiltMail> inbox;
    int status;
    Host () : now ( 100 ), status ( 0 ) {}
    long long Now () { return now; }
    void Deliver ( const RiBuiltMail &m ) { inbox.push_back ( m ); }
    int  PersonStatus ( const std::string & ) { return status; }
};

static bool GameTokens ( const std::string &token, std::string &out, void * )
{
    if ( token == "player" ) { out = "Agent Smith"; return true; }
    if ( token.compare ( 0, 3, "ip:" ) == 0 ) { out = "10.0.0." + std::string ( 1, (char) ( '0' + token.size () % 10 ) ); return true; }
    return false;
}

static RiJson J ( const char *text )
{
    RiJson j; std::string e;
    if ( !RiJsonParse ( text, j, e ) ) { printf ( "bad test json: %s\n", e.c_str () ); ++failures; }
    return j;
}

static const char *kData =
"{ \"contacts\": ["
"   { \"id\": \"t.wren\", \"name\": \"Wren\", \"address\": \"wren@lattice.net\", \"photo\": 7, \"voice\": 2,"
"     \"answers_calls\": { \"flag\": \"t.met\" },"
"     \"default_reply\": { \"subject\": \"Not now\", \"body\": \"Later, {player}.\", \"delay\": \"+30m\" },"
"     \"calls\": [ { \"dialogue\": \"t.second\", \"when\": { \"flag\": \"t.joined\" } }, \"t.first\" ],"
"     \"expects\": ["
"        { \"id\": \"log\", \"once\": true, \"when\": { \"attachment_title\": \"Export log\" },"
"          \"do\": [ { \"set_flag\": \"t.got_log\" }, { \"mail\": \"t.thanks\" } ] },"
"        { \"id\": \"word\", \"when\": { \"body_contains\": \"lantern\", \"cond\": { \"flag\": \"t.met\" } }, \"do\": [ { \"set_flag\": \"t.word\" } ] } ] },"
"   { \"id\": \"t.chief\", \"name\": \"Chief\", \"address\": \"internal@Arunmor.net\","
"     \"expects\": [ { \"when\": { \"attachment_prefix\": \"IBI case \" }, \"do\": [ { \"set_flag\": \"t.case\" } ] } ] } ],"
"  \"dialogues\": ["
"   { \"id\": \"t.first\", \"lines\": ["
"      { \"id\": \"a\", \"say\": \"Do you want in, {player}?\", \"choices\": ["
"          { \"text\": \"I'm in.\", \"next\": \"b\", \"actions\": [ { \"set_flag\": \"t.joined\" } ] },"
"          { \"text\": \"Secret option\", \"next\": \"b\", \"when\": { \"flag\": \"t.never\" } },"
"          { \"text\": \"Not interested.\", \"end\": true, \"actions\": [ { \"set_flag\": \"t.refused\" } ] } ] },"
"      { \"id\": \"b\", \"say\": \"Good.\", \"actions\": [ { \"set_flag\": \"t.heard_b\" } ] },"
"      { \"id\": \"c\", \"say\": \"Check your mail in an hour.\", \"end\": true },"
"      { \"id\": \"d\", \"say\": \"never reached\" } ] },"
"   { \"id\": \"t.second\", \"lines\": [ { \"say\": \"We already spoke.\" } ] } ],"
"  \"mails\": [ { \"id\": \"t.thanks\", \"from\": \"t.wren\", \"subject\": \"Thanks\", \"body\": [ \"Got it, {player}.\", \"Pay: {money:10000}\" ],"
"                \"give_link\": \"Night Owl Exchange\", \"attach\": { \"title\": \"key\", \"size\": 2 } } ] }";

static void TestTokens ()
{
    CHECK ( RiFormatMoney ( 12000 ) == "12,000c" && RiFormatMoney ( 999 ) == "999c" && RiFormatMoney ( 1234567 ) == "1,234,567c" && RiFormatMoney ( -1500 ) == "-1,500c" );
    CHECK ( RiTokenExpand ( "Hello {player}, pay {money:35000}." ) == "Hello Agent Smith, pay 35,000c." );
    CHECK ( RiTokenExpand ( "{unknown} stays, {{ is a brace, lone { too" ) == "{unknown} stays, { is a brace, lone { too" );
    CHECK ( RiTokenExpand ( "at {ip:Some Server}" ).compare ( 0, 8, "at 10.0." ) == 0 );
    CHECK ( RiTokenExpand ( "" ) == "" && RiTokenExpand ( "plain" ) == "plain" );
}

static void TestMatch ()
{
    RiOutgoingMail m;
    m.to = "x"; m.subject = "Report"; m.body = "the word is lantern-nine";
    CHECK ( RiMailMatch ( J ( "{ \"body_contains\": \"lantern\" }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "{ \"body_contains\": \"moth\" }" ), m, 0 ) == RI_MAILMATCH_NO );
    CHECK ( RiMailMatch ( J ( "{ \"subject_contains\": \"Rep\", \"body_contains\": \"nine\" }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "{ \"attachment_title\": \"Export log\" }" ), m, 0 ) == RI_MAILMATCH_NO );
    m.hasAttachment = true; m.attachTitle = "Export log";
    CHECK ( RiMailMatch ( J ( "{ \"attachment_title\": \"Export log\" }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "{ \"attachment_prefix\": \"Export\" }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "{ \"attachment_prefix\": \"Import\" }" ), m, 0 ) == RI_MAILMATCH_NO );
    m.attachEncrypted = 3;
    CHECK ( RiMailMatch ( J ( "{ \"attachment_title\": \"Export log\" }" ), m, 0 ) == RI_MAILMATCH_ENCRYPTED );
    CHECK ( RiMailMatch ( J ( "{ \"attachment_title\": \"Export log\", \"allow_encrypted\": true }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "{ \"cond\": false }" ), m, 0 ) == RI_MAILMATCH_NO && RiMailMatch ( J ( "{ \"cond\": true }" ), m, 0 ) == RI_MAILMATCH_YES );
    CHECK ( RiMailMatch ( J ( "\"text\"" ), m, 0 ) == RI_MAILMATCH_NO );
}

static void A_Mail ( const RiJson &a, RiActionContext &ctx ) { RiCorrespSendMail ( a, ctx ); }
RI_REGISTER_ACTION ( "mail", A_Mail );

int main ()
{
    RiStatsSetFile ( "" );
    FlagWorld world;
    RiCondSetWorld ( &world );
    Host host;
    RiCorrespSetHost ( &host );
    RiTokenSetFallback ( GameTokens );

    TestTokens ();
    TestMatch ();

    CHECK ( RiCorrespAddFromJson ( J ( kData ), "test.json" ) == 5 );
    CHECK ( RiContactCount () == 2 && RiContactFind ( "t.wren" ) && RiContactByAddress ( "wren@lattice.net" ) == RiContactFind ( "t.wren" ) );
    CHECK ( RiContactAddress ( "t.wren" ) == "wren@lattice.net" && RiContactAddress ( "someone@else.net" ) == "someone@else.net" );
    CHECK ( RiContactFind ( "t.wren" )->exclusive && !RiContactFind ( "t.chief" )->exclusive );
    CHECK ( RiDialogueFind ( "t.first" ) && RiDialogueFind ( "t.first" )->lines.size () == 4 && RiMailTemplateFind ( "t.thanks" ) );
    CHECK ( RiCorrespValidate () == 0 );

    // --- player mail: not a contact
    RiOutgoingMail m;
    m.to = "nobody@nowhere.net"; m.subject = "Hi"; m.body = "x";
    CHECK ( !RiCorrespOnPlayerMail ( m ) );

    // --- unmatched mail to an exclusive contact: default reply after its delay
    m.to = "wren@lattice.net";
    CHECK ( RiCorrespOnPlayerMail ( m ) && host.inbox.empty () && RiCorrespPendingMails () == 1 );
    host.now = 129; RiCorrespTick (); CHECK ( host.inbox.empty () );
    host.now = 130; RiCorrespTick ();
    CHECK ( host.inbox.size () == 1 && host.inbox [0].from == "wren@lattice.net" && host.inbox [0].subject == "Not now" && host.inbox [0].body == "Later, Agent Smith." );
    CHECK ( RiCorrespPendingMails () == 0 && RiCorrespKnown ( "t.wren" ) );

    // --- expectation with an encrypted attachment: told to decrypt, expectation not used up
    m.hasAttachment = true; m.attachTitle = "Export log"; m.attachEncrypted = 2;
    CHECK ( RiCorrespOnPlayerMail ( m ) && !RiStoryFlag ( "t.got_log" ) );
    host.now += 60; RiCorrespTick ();
    CHECK ( host.inbox.size () == 2 && host.inbox [1].body.find ( "encrypted" ) != std::string::npos );

    // --- matching: actions run, template mail with tokens, link and attachment
    m.attachEncrypted = 0;
    CHECK ( RiCorrespOnPlayerMail ( m ) && RiStoryFlag ( "t.got_log" ) );
    CHECK ( host.inbox.size () == 3 && host.inbox [2].subject == "Thanks" && host.inbox [2].body == "Got it, Agent Smith.\nPay: 10,000c" );
    CHECK ( host.inbox [2].links.size () == 1 && host.inbox [2].links [0] == "Night Owl Exchange" && host.inbox [2].hasAttachment && host.inbox [2].attachTitle == "key" && host.inbox [2].attachSize == 2 );
    CHECK ( RiStatGet ( "corresp.replies" ) == 1 );
    // once: the same mail again falls through to the default reply
    RiStorySetFlag ( "t.got_log", 0 );
    CHECK ( RiCorrespOnPlayerMail ( m ) && !RiStoryFlag ( "t.got_log" ) && RiCorrespPendingMails () == 1 );
    host.now += 60; RiCorrespTick ();

    // --- an expectation with a world condition
    RiOutgoingMail w;
    w.to = "wren@lattice.net"; w.body = "lantern";
    CHECK ( RiCorrespOnPlayerMail ( w ) && !RiStoryFlag ( "t.word" ) );
    RiStorySetFlag ( "t.met", 1 );
    CHECK ( RiCorrespOnPlayerMail ( w ) && RiStoryFlag ( "t.word" ) );
    host.now += 60; RiCorrespTick ();

    // --- a non-exclusive contact only takes what it expects
    RiOutgoingMail c;
    c.to = "internal@Arunmor.net"; c.body = "mission mail";
    CHECK ( !RiCorrespOnPlayerMail ( c ) );
    c.hasAttachment = true; c.attachTitle = "IBI case Jane Doe";
    CHECK ( RiCorrespOnPlayerMail ( c ) && RiStoryFlag ( "t.case" ) );

    // --- hostile contacts do not answer
    size_t inbox = host.inbox.size ();
    RiCorrespSetHostile ( "t.wren", true );
    CHECK ( RiCorrespIsHostile ( "t.wren" ) && RiCorrespOnPlayerMail ( w ) && RiCorrespPendingMails () == 0 && host.inbox.size () == inbox );
    CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_NOANSWER );
    RiCorrespSetHostile ( "t.wren", false );

    // --- phone: status, answers_calls
    RiStorySetFlag ( "t.met", 0 );
    CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_NOANSWER && !RiCallActive () );
    CHECK ( RiCallBegin ( "t.nobody", false ) == RI_CALL_NOANSWER );
    RiStorySetFlag ( "t.met", 1 );
    host.status = 1; CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_CUSTODY );
    host.status = 2; CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_NOSERVICE );
    host.status = 0;

    // --- phone: walking the tree
    CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_ANSWERED && RiCallActive () );
    RiCallView v = RiCallCurrent ();
    CHECK ( v.text == "Do you want in, Agent Smith?" && v.choices.size () == 2 && v.choices [0] == "I'm in." && v.choices [1] == "Not interested." && !v.over );
    RiCallChoose ( 7 );                                             // out of range: ignored
    CHECK ( RiCallCurrent ().text == v.text );
    RiCallChoose ( 0 );
    CHECK ( RiStoryFlag ( "t.joined" ) && RiStoryFlag ( "t.heard_b" ) );
    v = RiCallCurrent ();
    CHECK ( v.text == "Good." && v.choices.size () == 1 && v.choices [0] == "Continue" );
    RiCallChoose ( 0 );
    v = RiCallCurrent ();
    CHECK ( v.text == "Check your mail in an hour." && v.over && v.choices.empty () );
    RiCallHangUp ();
    CHECK ( !RiCallActive () && RiStatGet ( "corresp.calls_made" ) == 1 );

    // the second call picks the dialogue whose condition now holds
    CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_ANSWERED && RiCallCurrent ().text == "We already spoke." && RiCallCurrent ().over );
    RiCallHangUp ();

    // a choice that ends the call
    RiStorySetFlag ( "t.joined", 0 );
    CHECK ( RiCallBegin ( "t.wren", false ) == RI_CALL_ANSWERED );
    RiCallChoose ( 1 );
    CHECK ( RiStoryFlag ( "t.refused" ) && !RiCallActive () );

    // a pending (incoming) call wins over the usual dialogue, and ignores answers_calls
    RiStorySetFlag ( "t.met", 0 );
    RiCorrespSetPendingCall ( "t.wren", "t.second" );
    CHECK ( RiCorrespPendingCall ( "t.wren" ) == "t.second" );
    CHECK ( RiCallBegin ( "t.wren", true ) == RI_CALL_ANSWERED && RiCallCurrent ().text == "We already spoke." && RiCorrespPendingCall ( "t.wren" ) == "" );
    RiCallHangUp ();
    CHECK ( RiStatGet ( "corresp.calls_received" ) == 1 );

    // a contact with nothing to say
    CHECK ( RiCallBegin ( "t.chief", false ) == RI_CALL_NOTHING && RiCallActive () && RiCallCurrent ().over && !RiCallCurrent ().text.empty () );
    RiCallHangUp ();

    // --- save / load
    RiCorrespSetHostile ( "t.chief", true );
    RiCorrespSetPendingCall ( "t.wren", "t.first" );
    RiActionContext ctx = RiCorrespContext ( "", "test", "test" );
    CHECK ( RiCorrespSendMail ( J ( "{ \"from\": \"t.wren\", \"subject\": \"Later\", \"body\": \"x\", \"delay\": \"+2d\", \"give_code\": { \"server\": \"Bank\", \"account\": \"admin\" }, \"attach\": \"Decrypter\" }" ), ctx ) );
    CHECK ( !RiCorrespSendMail ( J ( "{ \"subject\": \"no sender\" }" ), ctx ) && !RiCorrespSendMail ( J ( "\"no.such.template\"" ), ctx ) );
    CHECK ( RiCorrespPendingMails () == 1 );
    FILE *f = tmpfile ();
    CHECK ( f != 0 );
    if ( f ) {
        RiCorrespStateSave ( f );
        RiCorrespStateReset ();
        CHECK ( !RiCorrespIsHostile ( "t.chief" ) && RiCorrespPendingMails () == 0 && !RiCorrespKnown ( "t.wren" ) );
        rewind ( f );
        CHECK ( RiCorrespStateLoad ( f, RI_CORRESP_SAVE_VERSION ) );
        fclose ( f );
        CHECK ( RiCorrespIsHostile ( "t.chief" ) && RiCorrespKnown ( "t.wren" ) && RiCorrespPendingCall ( "t.wren" ) == "t.first" && RiCorrespPendingMails () == 1 );
        inbox = host.inbox.size ();
        host.now += 2 * 24 * 60; RiCorrespTick ();
        CHECK ( host.inbox.size () == inbox + 1 && host.inbox.back ().subject == "Later" && host.inbox.back ().codes.size () == 1 && host.inbox.back ().codes [0].first == "Bank" );
        CHECK ( host.inbox.back ().hasAttachment && host.inbox.back ().attachProgram && host.inbox.back ().attachTitle == "Decrypter" );
        // the used-up "once" expectation survived too
        RiStorySetFlag ( "t.got_log", 0 );
        CHECK ( RiCorrespOnPlayerMail ( m ) && !RiStoryFlag ( "t.got_log" ) );
    }

    // --- data problems are reported, not fatal
    CHECK ( RiCorrespAddFromJson ( J ( "{ \"contacts\": [ { \"name\": \"no id\" }, { \"id\": \"x\" }, 5 ], \"dialogues\": [ { \"id\": \"empty\" } ], \"mails\": 3 }" ), "bad.json" ) == 0 );
    CHECK ( RiCorrespAddFromJson ( J ( "{ \"contacts\": [ { \"id\": \"t.bad\", \"address\": \"bad@x.net\", \"calls\": [ \"no.such.dialogue\" ] } ],"
                                       "  \"dialogues\": [ { \"id\": \"t.loop\", \"lines\": [ { \"say\": \"x\", \"next\": \"nowhere\", \"actions\": [ { \"no_such_action\": 1 } ] } ] } ] }" ), "bad2.json" ) == 2 );
    CHECK ( RiCorrespValidate () == 3 );
    CHECK ( RiCorrespAddFromJson ( J ( "{ \"contacts\": [ { \"id\": \"t.bad\", \"remove\": true } ], \"dialogues\": [ { \"id\": \"t.loop\", \"remove\": true } ] }" ), "fix.json" ) == 0 );
    CHECK ( RiCorrespValidate () == 0 && RiContactCount () == 2 );

    RiCorrespClearDefs ();
    CHECK ( RiContactCount () == 0 );

    if ( failures == 0 ) printf ( "ri_corresp_tests: all passed\n" );
    return failures == 0 ? 0 : 1;
}
