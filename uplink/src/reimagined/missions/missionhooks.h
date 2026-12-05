// ReImagined (D2-c/B6): hooks for other features into the contract market.
//
// For the stock market and reactive world (B4/B5), defensive play (C1),
// achievements (A10) and anything else that wants to shape or watch the
// contracts on the Uplink BBS. Nothing here needs an edit in the mission code.
//
// 1. Offer weights and payments
//
//    Every time the BBS gets a new contract, a few candidate employers are
//    drawn and each data row ("stealfile", chain "takedown", ...) gets a
//    weight for each candidate: the data weight for the player's rating times
//    every registered weight hook. The employer is then chosen by its total
//    weight and the contract by its weight for that employer. With no hooks
//    (or hooks that return 1) this is exactly the old random choice.
//
//        static double MarketWeight ( const RiMissionOffer &o, void * )
//        {
//            // a company in trouble posts more sabotage against its rivals
//            if ( CompanyIsFalling ( o.employer ) && o.TYPE == MISSION_DESTROYFILE ) return 2.0;
//            if ( CompanyIsBankrupt ( o.employer ) ) return 0.0;        // posts nothing
//            return 1.0;
//        }
//        static double MarketPay ( const RiMissionOffer &o, Mission *, void * )
//        {
//            return 0.8 + 0.4 * ShareIndex ( o.employer );              // rich companies pay more
//        }
//        static RiMissionHookRegistrar s_market ( "B5.market", MarketWeight, MarketPay, NULL );
//
//    Return values are multipliers: 1 = no change, 0 = never (weight hook),
//    negative values count as 0. For a chain the payment hook gets mission ==
//    NULL (its result scales every stage). Otherwise
//    the payment hook runs once the contract
//    exists; the final payment is rounded to whole hundreds and the contract
//    text is updated to match.
//
// 2. Events
//
//    Observers hear about contracts being posted, accepted, completed and
//    failed, and about multi-stage chains moving on:
//
//        static void OnMission ( const RiMissionEventInfo &e, void * )
//        {
//            if ( e.event == RI_MISSION_COMPLETED && e.TYPE == MISSION_DESTROYFILE ) ... news, share price ...
//        }
//        static RiMissionObserverRegistrar s_watch ( "B5.news", OnMission, NULL );
//
//    POSTED fires for contracts made through the registry (random BBS
//    contracts); ACCEPTED, COMPLETED and FAILED fire for every mission the
//    player has, vanilla and story missions included. 'mission' is valid only
//    during the call.

#ifndef _included_reimagined_missionhooks_h
#define _included_reimagined_missionhooks_h

#include "reimagined/missions/missionregistry.h"

struct RiMissionOffer
{
    const char *id;         // data row id: entry ("stealfile") or chain ("chain:takedown")
    const char *kind;       // kind of the (first) contract
    int         TYPE;       // MISSION_* TYPE of the (first) contract
    int         rating;     // the player's Uplink rating
    Company    *employer;   // candidate employer, never NULL
    unsigned    flags;      // RI_OFFER_* known before generation (MULTISTAGE, INVESTIGATION)
};

typedef double (*RiMissionWeightHook)  ( const RiMissionOffer &offer, void *context );
typedef double (*RiMissionPaymentHook) ( const RiMissionOffer &offer, Mission *mission, void *context );

// Either function may be NULL. 'name' is for messages and must be unique.
bool RiAddMissionOfferHook ( const char *name, RiMissionWeightHook weight, RiMissionPaymentHook payment, void *context );
int  RiMissionOfferHookCount ();

enum RiMissionEvent
{
    RI_MISSION_POSTED = 0,          // put on the BBS
    RI_MISSION_ACCEPTED,            // the player took it (seen within one update)
    RI_MISSION_COMPLETED,           // the player completed it
    RI_MISSION_FAILED,              // the player failed it (time ran out, ...)
    RI_MISSION_STAGE_ISSUED,        // a chain handed the player its next stage
    RI_MISSION_CHAIN_COMPLETED,     // the last stage of a chain was completed (bonus paid)
    RI_MISSION_CHAIN_FAILED         // a chain ended early
};

struct RiMissionEventInfo
{
    RiMissionEvent event;
    Mission    *mission;            // NULL for CHAIN_* events
    const char *id;                 // data row id, or "" for missions not made by the registry
    int         TYPE;               // MISSION_* (-1 for CHAIN_* events)
    unsigned    flags;              // RI_OFFER_*
    const char *employer;           // company name
    const char *targetip;           // first link of the mission / chain target, "" if none
    int         stage, stages;      // chain position (0-based), 0/1 for single contracts
    int         amount;             // CHAIN_COMPLETED: bonus paid; otherwise the mission payment
};

typedef void (*RiMissionObserver) ( const RiMissionEventInfo &info, void *context );

bool RiAddMissionObserver ( const char *name, RiMissionObserver fn, void *context );

struct RiMissionHookRegistrar
{
    RiMissionHookRegistrar ( const char *name, RiMissionWeightHook w, RiMissionPaymentHook p, void *ctx )
    { RiAddMissionOfferHook ( name, w, p, ctx ); }
};

struct RiMissionObserverRegistrar
{
    RiMissionObserverRegistrar ( const char *name, RiMissionObserver fn, void *ctx )
    { RiAddMissionObserver ( name, fn, ctx ); }
};

// ---- used by the mission code ------------------------------------------------

double RiMissionOfferWeight  ( const RiMissionOffer &offer );                    // product of the weight hooks
double RiMissionOfferPayment ( const RiMissionOffer &offer, Mission *mission );   // product of the payment hooks
void   RiMissionNotify       ( const RiMissionEventInfo &info );

#endif
