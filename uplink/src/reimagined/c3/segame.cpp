// ReImagined (C3): Social Engineering, engine side. See serules.h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/date.h"
#include "world/player.h"
#include "world/message.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/core/saveext.h"
#include "reimagined/localization/localization.h"
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/heat/heat.h"
#include "reimagined/c3/serules.h"
#include "reimagined/c3/segame.h"

#include "mmgr.h"

static const int ACCOUNT_TYPES = COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME;

static int Today ()
{
    Date *d = &(game->GetWorld ()->date);
    return RiSeDay ( d->GetDay (), d->GetMonth (), d->GetYear () );
}

static void Mail ( const char *from, const char *subject, const char *body )
{
    Message *msg = new Message ();
    msg->SetTo ( (char *) "PLAYER" );
    msg->SetFrom ( (char *) from );
    msg->SetSubject ( (char *) subject );
    msg->SetBody ( (char *) body );
    msg->Send ();
}

static const char *PretextSubject ( int pretext )
{
    switch ( pretext ) {
        case 0:  return UT ( "reimagined.c3.se_subject0", "Re: Helpdesk ticket" );
        case 1:  return UT ( "reimagined.c3.se_subject1", "Re: Staff survey" );
        case 2:  return UT ( "reimagined.c3.se_subject2", "Re: Urgent request from management" );
        default: return UT ( "reimagined.c3.se_subject3", "Re: Delivery confirmation" );
    }
}

// Calls fn on every internal services machine / mainframe of the company.
template <class F> static void ForEachAccountComputer ( const char *company, F fn )
{
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && ( c->TYPE & ACCOUNT_TYPES ) && strcmp ( c->companyname, company ) == 0 ) fn ( c );
    }
    delete comps;
}

struct Pick { int minsec; Computer *comp; Record *rec; int sec; };

static int SecOf ( Record *r )
{
    char *s = r->GetField ( (char *) RECORDBANK_SECURITY );
    return s ? atoi ( s ) : 0;
}

struct PickFn
{
    Pick *p;
    void operator () ( Computer *c ) const
    {
        for ( int i = 0; i < c->recordbank.records.Size (); ++i ) {
            Record *r = c->recordbank.GetRecord ( i );
            if ( !r || !r->GetField ( (char *) RECORDBANK_NAME ) || !r->GetField ( (char *) RECORDBANK_PASSWORD ) ) continue;
            int sec = SecOf ( r );
            if ( sec <= 0 ) continue;
            // best candidate: smallest sec that still satisfies minsec; else the largest sec below it
            bool ok = sec >= p->minsec, curok = p->rec && p->sec >= p->minsec;
            bool better = !p->rec || ( ok && !curok ) || ( ok && curok && sec < p->sec ) || ( !ok && !curok && sec > p->sec );
            if ( better ) { p->comp = c; p->rec = r; p->sec = sec; }
        }
    }
};

struct ChangeCodesFn { void operator () ( Computer *c ) const { c->ChangeSecurityCodes (); } };

int RiSeAttempt ( const char *companyname, int channel, int pretext, float version )
{
    World *world = game->GetWorld ();
    if ( !companyname || !*companyname || strcmp ( companyname, "Player" ) == 0 || strcmp ( companyname, "Uplink" ) == 0 ) return RI_SE_RESULT_UNKNOWN;
    Company *company = world->GetCompany ( (char *) companyname );
    if ( !company ) return RI_SE_RESULT_UNKNOWN;

    int today = Today ();
    float decay = RiDiff ( "c3_suspicion_decay" );     // ReImagined: C6 knob
    int suspicion = RiSeSuspicion ( company->name, today, decay );
    if ( suspicion >= RI_SE_LOCKOUT_AT ) return RI_SE_RESULT_ALERT;

    RiSeProfile profile;
    RiSeCompanyProfile ( company->name, &profile );
    int chance = RiSeChance ( version, channel, pretext, profile, suspicion );

    if ( NumberGenerator::RandomNumber ( 100 ) < chance ) {

        Pick pick = { RiSeMinSecurity ( version ), NULL, NULL, 0 };
        PickFn fn; fn.p = &pick;
        ForEachAccountComputer ( company->name, fn );
        if ( !pick.rec ) return RI_SE_RESULT_NOACCOUNT;

        char body [512];
        UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.se_win_body",
                   "Thanks for getting in touch. Here is what you asked for.\n\nSystem: {1}\nAddress: {2}\nUser: {3}\nPassword: {4}\n\nThe address was added to your links." ),
                   pick.comp->name, pick.comp->ip, pick.rec->GetField ( (char *) RECORDBANK_NAME ), pick.rec->GetField ( (char *) RECORDBANK_PASSWORD ) );
        world->GetPlayer ()->GiveLink ( pick.comp->ip );
        char from [128];
        UtFormat ( from, sizeof ( from ), UT ( "reimagined.c3.se_from", "{1} staff" ), company->name );
        Mail ( from, PretextSubject ( pretext ), body );
        return RI_SE_RESULT_WIN;
    }

    // Failure: the company grows suspicious
    int now = RiSeAddSuspicion ( company->name, today, decay );
    RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, company->name ).c_str (), 3, "social engineering failed" );
    switch ( RiSeActionForSuspicion ( now ) ) {
        case RI_SE_ACTION_PASSWORDCHANGE:
        {
            ForEachAccountComputer ( company->name, ChangeCodesFn () );
            char body [384], from [128];
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.se_change_body",
                       "Security notice: staff reported suspicious requests for access details. All access codes on {1}'s systems have been changed." ), company->name );
            UtFormat ( from, sizeof ( from ), UT ( "reimagined.c3.se_secfrom", "{1} security" ), company->name );
            Mail ( from, UT ( "reimagined.c3.se_change_subject", "Security alert: access codes changed" ), body );
            break;
        }
        case RI_SE_ACTION_ALERT:
        {
            char body [384], from [128];
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.se_alert_body",
                       "{1} is on high alert after repeated attempts to trick its staff. It will not respond to further requests for some days." ), company->name );
            UtFormat ( from, sizeof ( from ), UT ( "reimagined.c3.se_secfrom", "{1} security" ), company->name );
            Mail ( from, UT ( "reimagined.c3.se_alert_subject", "Security alert: social engineering suspected" ), body );
            break;
        }
        default: break;
    }
    return RI_SE_RESULT_FAIL;
}

// ---- save ---------------------------------------------------------------------

static void Se_Save ( FILE *f )         { RiSeSave ( f ); }
static bool Se_Load ( FILE *f, int )    { return RiSeLoad ( f ); }
static void Se_Reset ()                 { RiSeClear (); }
static bool Se_ShouldSave ()            { return RiSeHasState (); }

static RiSaveExtRegistrar g_seReg ( "C3.se", 1, Se_Save, Se_Load, Se_Reset, Se_ShouldSave );
