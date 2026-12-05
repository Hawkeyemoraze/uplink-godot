// ReImagined (HUBS): contract hubs. The Uplink BBS is split in two:
//
//   Legal hub        the Uplink Internal Services "Mission list": ordinary,
//                    white hat and clean-pay jobs.
//   Black market     the "Underground Exchange", a hidden server. Fraud,
//                    sabotage, ransoms, exploit sales and other dirty-pay jobs.
//
// Both hubs show the same CompanyUplink::missions list, filtered by a per
// contract tag, so saves, NPC agents, the contact screen and the B6 twists
// need no changes. Tags are saved in the extension block "HUBS.state".
//
// New profiles only: a profile created before this feature keeps the single
// BBS (RiHubsEnabled () is false and every view shows every contract).
//
// Putting a contract on a hub
//   - Data: add "hub": "legal" | "black_market" to a row in data/missions/*.json.
//   - Code: RiMissionHubSetKindDefault ( "my_kind", RI_HUB_BLACK ) from your
//     registration, or call RiMissionSetHub ( mission, hub ) on the contract
//     you post. Untagged contracts are legal.
//
// Putting a service on the black market (zero-day exchange, tumbler, ...)
//   Create your screen on the computer returned by RiBlackMarket () with an id
//   from RI_HUB_FIRST_FREE_SCREEN up and add a menu line with
//   RiBlackMarketAddService (). Register a RiBlackMarketExtension to do it
//   again for profiles loaded from a save; it must be safe to call repeatedly.

#ifndef _included_reimagined_hubs_h
#define _included_reimagined_hubs_h

class Mission;
class Computer;
class CompanyUplink;

#define RI_HUB_ALL      (-1)    // view: every contract (hubs off)
#define RI_HUB_LEGAL    0
#define RI_HUB_BLACK    1

// Screens of the black market computer.
#define RI_HUB_SCREEN_MENU          0
#define RI_HUB_SCREEN_BBS           1
#define RI_HUB_SCREEN_CONTACT       2
#define RI_HUB_SCREEN_EXCHANGE      10      // reserved for the zero-day Exchange (C8)
#define RI_HUB_FIRST_FREE_SCREEN    11

// The black market tip arrives once the player reaches this Uplink rating.
#define RI_HUB_UNLOCK_RATING        3

#define RI_BLACKMARKET_NAME         "Underground Exchange"
#define RI_BLACKMARKET_IP           "139.616.0.112"

bool RiHubsEnabled ();

// ---- tags ----------------------------------------------------------------------

void RiMissionHubSetKindDefault ( const char *kindkey, int hub );
int  RiMissionHubForKind ( const char *kindkey );               // RI_HUB_LEGAL if unknown
int  RiHubFromName ( const char *name, int fallback );          // "legal" / "black_market" (also "black")
void RiMissionSetHub ( Mission *mission, int hub );
int  RiMissionHub ( Mission *mission );                         // RI_HUB_LEGAL if untagged

// ---- views (used by the BBS screen) --------------------------------------------

int      RiHubCurrent ();                                       // hub of the open BBS screen, RI_HUB_ALL if hubs are off
int      RiHubCount ( CompanyUplink *cu, int hub );
Mission *RiHubMission ( CompanyUplink *cu, int hub, int viewindex );     // NULL if out of range
int      RiHubRealIndex ( CompanyUplink *cu, int hub, int viewindex );   // index in cu->missions, -1 if none
const char *RiHubTitle ( int hub );

// ---- the black market server ------------------------------------------------------

Computer *RiBlackMarket ();                                     // NULL when hubs are off
bool      RiBlackMarketUnlocked ();
void      RiBlackMarketUnlock ();                               // mails the address now (also for cheats and tests)

// Adds a line to the black market menu unless one for that screen exists.
void RiBlackMarketAddService ( const char *caption, const char *tooltip, int screen );

typedef void (*RiBlackMarketExtension) ( Computer *blackmarket );
void RiBlackMarketRegisterExtension ( RiBlackMarketExtension fn );

// ---- called by the game -----------------------------------------------------------

void RiHubsOnNewWorld ();                                       // WorldGenerator::Generate, new profiles only

#endif
