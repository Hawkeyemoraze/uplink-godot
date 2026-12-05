/*

  ReImagined: contracts follow the market (task B5). Design: docs/reimagined/MARKET.md §4

  The one place mission code asks the market questions. The job board
  mirrors the market: who is hiring, what they want and what they pay
  depend on each company's valuation, recent news and lifestyle.

  Vanilla hook (MissionGenerator::GenerateMission):

      int type = ...; Company *employer = WorldGenerator::GetRandomCompany ();
      RiContractShapeOffer ( &type, &employer );
      Mission *m = GenerateMission ( type, employer );
      RiContractOfferPosted ( m );

  A data-driven mission registry (D2-c) can use the finer-grained calls
  below for its own mission types.

  */

#ifndef _included_reimagined_contracts_h
#define _included_reimagined_contracts_h

class Company;
class Mission;


// Replaces a randomly rolled (type, employer) pair with one drawn from the
// market: the employer by hiring weight, the type by what that employer
// needs now, limited to types the player's rating already unlocks. Leaves
// both untouched when the market is not running.
void RiContractShapeOffer ( int *missionType, Company **employer );

// Call for every mission posted to the board (NULL is ignored). Scales the
// payment by the employer's situation and fills in the "why so much money?"
// answer with the market reason.
void RiContractOfferPosted ( Mission *mission );

// Finer-grained questions.
//   weight      relative chance this company posts the next job (0 = never)
//   need        how much it wants this MISSION_* type now (1 = normal)
//   multiplier  payment scale, 0.6 .. 1.8
double RiContractHiringWeight ( const char *company );
double RiContractNeed         ( const char *company, int missionType );
double RiContractPayMultiplier ( const char *company, int missionType );

// Market events that put specific jobs on the board.
void RiContractsOnTakeoverBattle ( const char *target, const char *bidder );
void RiContractsOnRivalSuccess   ( const char *winner );         // strong results: rivals want its research
void RiContractsOnScandal        ( const char *company );        // it wants records changed


#endif
