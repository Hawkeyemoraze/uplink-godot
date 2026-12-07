
#include <string.h>
#include <strstream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/company/company.h"
#include "world/company/news.h"
#include "world/company/companyuplink.h"
#include "world/computer/computer.h"

#include "world/generator/numbergenerator.h"
#include "world/generator/newsgenerator.h"

#include "reimagined/market/market_game.h"						// ReImagined: reactive world hooks
#include "reimagined/news/newstext.h"							// ReImagined (phase 2, news texts): story text from data/newstexts/

#include "mmgr.h"
#include "reimagined/localization/localization.h"		// ReImagined (D1-bulk part 2): generated text through UT()



void NewsGenerator::Initialise ()
{

}

void NewsGenerator::ComputerHacked ( Computer *comp, AccessLog *al )
{

	UplinkAssert (comp);
	UplinkAssert (al);

		/* ==========================================================
			Structure:

			Headline
			Part1 : Basic intro (eg ss databased hacked again)
			Part2 : Recent number of hacks
			[part3 : Date of attack]  ( automatic )
			part4 : Future or existing effects of hack
			part5 : Promised action
			part6 : Misc

		   ========================================================== */

	std::ostrstream headline;
	std::ostrstream part1, part2, part3, part4, part5, part6;
	const char *ri_kind = NULL;				// ReImagined (phase 2, news texts): which story, and the variants the C++ picks
	int ri_r1 = -1, ri_r2 = -1, ri_r3 = -1;		// ReImagined (phase 2, news texts)
	int ri_from [5] = { 0, 0, 0, 0, 0 };		// ReImagined (phase 2, news texts): which draw picks headline, intro, history, effects, action

	// ================================================================================================================
	// Social security database
	// ================================================================================================================

	if ( strcmp ( comp->name, "International Social Security Database" ) == 0 ) {

		ri_kind = "hacked_socialsecurity";		// ReImagined (phase 2, news texts)
		ri_from [0] = 0;		ri_from [1] = 2;		ri_from [2] = 1;		ri_from [3] = 0;		ri_from [4] = 2;		// ReImagined (phase 2, news texts)

		switch ( comp->NumRecentHacks () ) {
			case 0:
			case 1:				headline << UT ( "world.news.government_social_security_records_compromised", "Government social security records compromised" );
								part1    << UT ( "world.news.the_government_run_social_security_database", "The Government run social security database has been hacked by an unknown cyber criminal." );
								part2    << UT ( "world.news.government_officials_insist_this_is_the", "Government officials insist this is the first and only incident of its kind." );
								part4	 << UT ( "world.news.in_theory_unlawful_changes_to_this", "In theory, unlawful changes to this database could result in dead people being reported as alive, "
											"or alive people being reported as dead.  Other personal information could be stolen." );
								part5	 << UT ( "world.news.a_government_federal_agent_today_stated", "A government federal agent today stated that this would not be allowed to happen again." );
								break;

			case 2:				headline << UT ( "world.news.social_security_hacked_twice_in_less", "Social security hacked twice in less than a month" );
								part1	 << UT ( "world.news.the_government_run_social_security_database_2", "The Government run social security database has once again been hacked by an unknown cyber criminal.  " );
								part2	 << UT ( "world.news.this_is_the_second_time_in", "This is the second time in less than a month that this system has been attacked.  "
											"It is not known if these two incidents are connected." );
								part4	 << UT ( "world.news.a_hacker_gaining_access_to_this", "A hacker gaining access to this system could do untold damage by modifying crucial personal data." );
								part5	 << UT ( "world.news.the_government_today_launched_an_investigation", "The government today launched an investigation into these recent security problems." );
								break;

			case 3:				headline << UT ( "world.news.government_held_files_compromised_for_the", "Government held Files compromised for the third time" );
								part1	 << UT ( "world.news.for_the_third_time_in_less", "For the third time in less than a month, the government owned Social Security Database has been hacked." );
								part4	 << UT ( "world.news.the_system_holds_key_personal_data", "The system holds key personal data on millions of people and has been the cause of some embarrasment recently "
											"for the government." );
								part5	 << UT ( "world.news.the_potential_for_damage_on_this", "The potential for damage on this system is huge, prompting calls by opposition parties for a full "
											"review of all security protocols." );
								break;

			default:

				ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		headline << UT ( "world.news.government_social_security_files_accessed_again", "Government Social Security files accessed again" );
									part4    << UT ( "world.news.the_system_holds_personal_data_on", "The system holds personal data on the general population, but could be maliciously used to create "
												"new identities or tamper with existing ones." );
									break;
					case 2 :		headline << UT ( "world.news.social_security_computer_once_again_hacked", "Social Security computer once again hacked" );
									part4	 << UT ( "world.news.it_is_feared_that_the_many", "It is feared that the many recent hacks of this system may lead to a lack of trust in its data, which "
												"is used all over industry for many purposes." );
									break;
					case 3 :		headline << UT ( "world.news.government_maintained_social_security_documents_come", "Government maintained Social Security documents come under attack again" );
									part4	 << UT ( "world.news.in_theory_a_skilled_hacker_could", "In theory, a skilled hacker could manufacture a new identity, or tamper with an existing record "
												"to cause damage to a person's records.  " );
									break;
				}

				ri_r2 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part2	 << UT ( "world.news.this_system_has_been_hacked_multiple", "This system has been hacked multiple times in the last month, prompting heavy critisism from some opposition parties." );	break;
					case 2 :		part2	 << UT ( "world.news.this_is_not_the_first_time", "This is not the first time this has happened; this system has been tampered with more than once recently." );				break;
					case 3 :		part2	 << UT ( "world.news.the_government_is_once_again_on", "The Government is once again on the defensive as this system seems to be almost wide open to abuse." );						break;
				}

				ri_r3 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r3 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part1	 << UT ( "world.news.government_social_security_documents_have_been", "Government social security documents have been accessed once again." );
									part5	 << UT ( "world.news.government_spokesmen_today_insisted_they_had", "Government spokesmen today insisted they had the situation under control, despite recent history." );
									break;
					case 2 :		part1    << UT ( "world.news.government_maintained_social_security_documents_have", "Government maintained Social Security documents have come under attack yet again." );
									part5	 << UT ( "world.news.the_government_is_said_to_be", "The government is said to be considering many options on how to stop these attacks." );
									break;
					case 3 :		part1    << UT ( "world.news.the_goverment_owned_social_security_computer", "The Goverment owned Social Security computer has once again been hacked by an unknown Cyber criminal." );
									part5	 << UT ( "world.news.federal_agents_have_been_called_in", "Federal agents have been called in to help catch the criminals responsible for this action." );
									break;
				}

				break;

		}

	}

	// ================================================================================================================
	// Academic database
	// ================================================================================================================

	else if ( strcmp ( comp->name, "International Academic Database" ) == 0 ) {

		ri_kind = "hacked_academic";		// ReImagined (phase 2, news texts)
		ri_from [0] = 0;		ri_from [1] = 2;		ri_from [2] = 1;		ri_from [3] = 2;		ri_from [4] = 0;		// ReImagined (phase 2, news texts)

		switch ( comp->NumRecentHacks () ) {
			case 0:
			case 1:				headline << UT ( "world.news.government_run_academic_database_hacked", "Government run academic database hacked" );
								part1 << UT ( "world.news.the_international_academic_database_has_been", "The International Academic Database has been compromised by  malicious hacker." );
								part2 << UT ( "world.news.until_today_this_system_was_thought", "Until today this system was thought to be secure against this type of attack." );
								part4 << UT ( "world.news.the_motives_of_the_hacker_are", "The motives of the hacker are not clear but it is thought he was attempting to forge "
										 "qualifications for an unknown recipient." );
								part5 << UT ( "world.news.government_agents_made_it_clear_they", "Government agents made it clear they would not tolerate this action and have already taken steps "
										 "to secure the database against future action." );
								break;

			case 2:				headline << UT ( "world.news.academic_records_hacked_again", "Academic records hacked again" );
								part1 << UT ( "world.news.the_international_academic_database_has_been_2", "The International Academic Database has been hacked for the second time in less than a month." );
								part4 << UT ( "world.news.it_is_not_known_if_the", "It is not known if the two attacks are connected." );
								part5 << UT ( "world.news.the_government_today_began_an_investigation", "The government today began an investigation into these attacks." );
								break;

			case 3:				headline << UT ( "world.news.government_academic_database_hacked_again", "Government academic database hacked again" );
								part1 << UT ( "world.news.the_government_is_on_the_defensive", "The Government is on the defensive again today as its International Academic Database is hacked again." );
								part2 << UT ( "world.news.this_attack_comes_less_than_a", "This attack comes less than a week after a recent hack and is the third this month." );
								part4 << UT ( "world.news.it_is_believed_that_an_individual", "It is believed that an individual or small group is attempting to create new academic details and qualifications, "
										 "perhaps offering this as a service." );
								part5 << UT ( "world.news.federal_agents_have_been_brought_in", "Federal agents have been brought in to investigate." );
								break;

			default:

				ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		headline << UT ( "world.news.government_embarresed_over_repeated_security_failures", "Government embarresed over repeated security failures" );
									part5	 << UT ( "world.news.the_government_has_again_promised_to", "The Government has again promised to put a stop to these hacks quickly." );
									break;
					case 2 :		headline << UT ( "world.news.international_academic_database_hacked_again", "International Academic Database hacked again" );
									part5	 << UT ( "world.news.the_government_seems_to_be_at", "The Government seems to be at a loss as to what to do about these recent attacks." );
									break;
					case 3 :		headline << UT ( "world.news.federal_agents_investigate_academic_database_hacks", "Federal Agents investigate Academic Database hacks" );
									part5	 << UT ( "world.news.federal_agents_from_the_computer_crimes", "Federal Agents from the computer crimes division where today tasked with catching the criminals involved "
												"and determining what damage has been done." );
									break;
				}

				ri_r2 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part2	 << UT ( "world.news.security_on_this_computer_has_been", "Security on this computer has been bypassed repeadly in the last month." );			break;
					case 2 :		part2	 << UT ( "world.news.this_attack_is_the_latest_in", "This attack is the latest in a string of hacks performed in the last month." );		break;
					case 3 :		part2	 << UT ( "world.news.federal_agents_seem_unable_to_stop", "Federal agents seem unable to stop a torrent of recent hacks on this system." );		break;
				}

				ri_r3 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r3 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part1	 << UT ( "world.news.the_government_academic_database_has_been", "The Government Academic Database has been hacked again by an unknown intruder." );
									part4	 << UT ( "world.news.the_system_is_used_to_store", "The system is used to store the Academic history of millions of people." );
									break;
					case 2 :		part1	 << UT ( "world.news.hackers_have_again_penetrated_the_international", "Hackers have again penetrated the International Acadmic Database." );
									part4	 << UT ( "world.news.in_theory_a_skilled_hacker_could_2", "In theory a skilled hacker could create new qualifications for any person he wished." );
									break;
					case 3 :		part1	 << UT ( "world.news.the_international_academic_database_has_been_3", "The International Academic Database has been attacked by hackers again." );
									part4	 << UT ( "world.news.the_exact_motives_of_the_hackers", "The exact motives of the hackers are not clear, but it is believed they may be running "
												"some kind of buisiness offering new qualifications for people for a price." );
				}

				break;

		}

	}

	// ================================================================================================================
	// Global Criminal Database
	// ================================================================================================================

    else if ( strcmp ( comp->name, "Global Criminal Database" ) == 0 ) {

		ri_kind = "hacked_criminal";		// ReImagined (phase 2, news texts)
		ri_from [0] = 0;		ri_from [1] = 2;		ri_from [2] = 1;		ri_from [3] = 2;		ri_from [4] = 0;		// ReImagined (phase 2, news texts)

        switch ( comp->NumRecentHacks () ) {

            case 0:
            case 1:             headline << UT ( "world.news.global_criminal_records_attacked_by_hackers", "Global Criminal Records attacked by hackers" );
                                part1 << UT ( "world.news.the_government_managed_global_criminal_database", "The Government managed Global Criminal Database has been penetrated by an unknown computer hacker." );
                                part2 << UT ( "world.news.security_on_the_system_is_so", "Security on the system is so tight that hacks of this kind were thought to be impossible." );
                                part4 << UT ( "world.news.it_appears_from_a_preliminary_investigation", "It appears from a preliminary investigation that an unknown criminal record was modified, prompting "
                                         "calls from human rights groups for higher security on personal records of this kind." );
                                part5 << UT ( "world.news.the_government_has_said_they_have", "The Government has said they have begun an investigation and have taken steps to stop this from happening again." );
                                break;

            case 2:             headline << UT ( "world.news.criminal_records_opened_to_the_public", "Criminal Records opened to the public domain" );
                                part1 << UT ( "world.news.despite_the_installation_of_a_brand", "Despite the installation of a brand new high security system, the Global Criminal Database has again been attacked "
                                         "and penetrated by a hacker or group of hackers." );
                                part2 << UT ( "world.news.government_agents_are_said_to_be", "Government agents are said to be amazed that their new system has failed so soon." );
                                part4 << UT ( "world.news.this_is_the_second_time_criminal", "This is the second time criminal records have been modified by hackers masquerading as officers." );
                                part5 << UT ( "world.news.the_newly_installed_system_will_no", "The newly installed system will no doubt be tested in light of this new breach." );
                                break;

            case 3:             headline << UT ( "world.news.hackers_take_advantage_of_global_criminal", "Hackers take advantage of Global Criminal Database" );
                                part1 << UT ( "world.news.the_government_owned_global_criminal_database", "The Government owned Global Criminal Database system has recently suffered a couple of high security hacks, "
                                         "and it would seem more and more hackers are taking advantage of the system." );
                                part2 << UT ( "world.news.for_the_third_time_in_less_2", "For the third time in less than a month a hacker gained adminstrative access to the system and modified "
                                         "criminal records within the system." );
                                part4 << UT ( "world.news.the_government_now_believes_a_group", "The Government now believes a group of individuals are offering modifications to personal records such as criminal records "
                                         "for a price, perhaps advertising through the underground anarchist group Uplink Corporation." );
                                part5 << UT ( "world.news.the_government_has_now_clamped_down", "The Government has now clamped down on accesses to the system, claiming it is safer than ever." );
                                break;

            default:

                ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
                    case 1 :        headline << UT ( "world.news.global_criminal_database_smashed_open_again", "Global Criminal Database smashed open again" );
                                    part5    << UT ( "world.news.the_government_appears_to_be_unable", "The Government appears to be unable to put a stop to these attacks." );
                                    break;
                    case 2 :        headline << UT ( "world.news.government_criminal_records_system_hacked_yet", "Government criminal records system hacked yet again" );
                                    part5    << UT ( "world.news.the_government_appear_to_be_at", "The Government appear to be at a loss as to what to do." );
                                    break;
                    case 3 :        headline << UT ( "world.news.criminal_records_modified_by_hackers_again", "Criminal Records modified by hackers again" );
                                    part5    << UT ( "world.news.the_government_is_now_considering_shutting", "The Government is now considering shutting down the Global Criminal Database until this can be resolved." );
                                    break;
                }

                ri_r2 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
                    case 1 :        part2    << UT ( "world.news.security_at_this_server_system_has", "Security at this server system has been compromised numerous times in the past month." );                               break;
                    case 2 :        part2    << UT ( "world.news.this_news_service_has_unfortunately_lost", "This news service has unfortunately lost count of the number of hacks at this site in recent times." );                 break;
                    case 3 :        part2    << UT ( "world.news.the_system_appears_to_have_more", "The system appears to have more security holes than popular 'Micro software' written in the late 20th century." );      break;
                }

                ri_r3 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r3 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
                    case 1 :        part1    << UT ( "world.news.the_government_run_global_criminal_database", "The Government run Global Criminal Database has again been hacked wide open." );
                                    part4    << UT ( "world.news.it_is_believed_an_underground_organisation", "It is believed an underground organisation is selling the service of modifying records." );
                                    break;
                    case 2 :        part1    << UT ( "world.news.the_global_criminal_database_has_been", "The Global Criminal Database has been successfully attacked once again." );
                                    part4    << UT ( "world.news.hackers_could_clear_existing_records_or", "Hackers could clear existing records or could have innocent people thrown in jail." );
                                    break;
                    case 3 :        part1    << UT ( "world.news.once_again_the_global_criminal_database", "Once again the Global Criminal Database has been hacked." );
                                    part4    << UT ( "world.news.a_number_of_cases_have_now", "A number of cases have now arisen of people in prison who claim they were framed in this way." );
                                    break;
                }

                break;

        }

    }

	// ================================================================================================================
	// Bank Server
	// ================================================================================================================

	else if ( comp->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER ) {

		ri_kind = "hacked_bank";		// ReImagined (phase 2, news texts)
		ri_from [0] = 0;		ri_from [1] = 1;		ri_from [2] = 0;		ri_from [3] = 2;		ri_from [4] = 2;		// ReImagined (phase 2, news texts)

		switch ( comp->NumRecentHacks () ) {
			case 0 :
			case 1 :			headline << comp->name << UT ( "world.news.hacked", " hacked" );
								part1    << UT ( "world.news.the_financial_computer_system", "The financial computer system " ) << comp->name << UT ( "world.news.has_been_penetrated_from_an_unknown", " has been penetrated from an unknown source." );
								part2	 << UT ( "world.news.this_is_the_first_incident_of", "This is the first incident of its kind for the owner, " ) << comp->companyname << ".";
								part4	 << UT ( "world.news.hackers_gaining_access_to_this_system", "Hackers gaining access to this system could perform any number of fund transfers." );
								part5	 << comp->companyname << UT ( "world.news.are_investigating_the_incident", " are investigating the incident." );
								break;

			case 2 :			headline << comp->name << UT ( "world.news.comes_under_attack_again", " comes under attack again" );
								part1    << UT ( "world.news.the", "The " ) << comp->name << UT ( "world.news.computer_system_has_been_hacked_for", " computer system has been hacked for the second time." );
								part4    << UT ( "world.news.it_is_believed_that_some_unauthorised", "It is believed that some unauthorised money transfers were performed by the hackers." );
								part5	 << UT ( "world.news.this_incident_has_lead_to_a", "This incident has lead to a fall in investor trust, and  the Bank is currently searching for "
											"clues as to the identity of the hackers responsible." );
								break;

			case 3 :			headline << comp->name << UT ( "world.news.hacked_for_the_third_time", " hacked for the third time" );
								part1	 << comp->companyname << UT ( "world.news.are_at_a_loss_today_as", " are at a loss today as their online trading system, " )
										 << comp->name << UT ( "world.news.was_hacked_for_the_third_time", " was hacked for the third time in less than a month." );
								part4	 << UT ( "world.news.funds_are_being_illegally_transfered_but", "Funds are being illegally transfered but " ) << comp->companyname << UT ( "world.news.are_unable_to_provide_any_further", " are unable to "
											"provide any further details at this time." );
								part5	 << UT ( "world.news.earlier_today_they_issued_a_statement", "Earlier today they issued a statement, saying that Federal Agents had been brought in "
											"to try to catch these hackers before they cause serious damage." );
								break;

			default :

				ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		headline << comp->name << UT ( "world.news.is_hacked_again", " is hacked again" );
									part2	 << UT ( "world.news.this_system_has_been_hacked_at", "This system has been hacked at least 4 times in the last month." );
									break;
					case 2 :		headline << comp->name << UT ( "world.news.security_fails_once_again", " security fails once again" );
									part2	 << UT ( "world.news.this_is_the_latest_in_a", "This is the latest in a long list of security failures for " ) << comp->companyname << ".";
									break;
					case 3 :		headline << comp->name << UT ( "world.news.is_penetrated_by_hackers_again", " is penetrated by hackers again" );
									part2	 << UT ( "world.news.investor_confidence_is_low_as_this", "Investor confidence is low as this system has been hacked many times recently." );
									break;
				}

				ri_r2 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part1	 << UT ( "world.news.the", "The " ) << comp->name << UT ( "world.news.has_been_attacked_and_penetrated_again", " has been attacked and penetrated again by unknown cyber-criminals." );		break;
					case 2 :		part1	 << UT ( "world.news.earlier_today_the", "Earlier today the " ) << comp->name << UT ( "world.news.system_was_attacked_again_by_computer", " system was attacked again by Computer hackers." );			break;
					case 3 :		part1	 << comp->companyname << UT ( "world.news.suffered_another_embarrasing_security_problem_today", " suffered another embarrasing security problem today as their " )
											 << comp->name << UT ( "world.news.system_was_hacked_from_an_unknown", " system was hacked from an unknown source." );
				}

				ri_r3 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r3 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
					case 1 :		part4	 << UT ( "world.news.it_is_believed_the_hackers_were", "It is believed the hackers were attempting to transfer funds without authorisation." );
									part5	 << comp->companyname << UT ( "world.news.have_hired_freelance_computer_specialists_in", " have hired freelance computer specialists in an attempt to catch the guilty parties." );
									break;
					case 2 :		part4	 << UT ( "world.news.records_indicate_the_hackers_performed_some", "Records indicate the hackers performed some kind of financial transfer, then attempted to remove "
											    "any traces of their actions." );
									part5	 << comp->companyname << UT ( "world.news.say_they_are_are_confident_they", " say they are are confident they will catch the hacker." );
									break;
					case 3 :		part4	 << UT ( "world.news.hackers_gaining_access_to_this_system_2", "Hackers gaining access to this system could perform any number of fund transfers between accounts." );
									part5	 << comp->companyname << UT ( "world.news.are_said_to_be_considering_further", " are said to be considering further action in light of the number of recent hacks." );
									break;
				}

				break;

		}

	}

	else {

		// Not worth writing a story about it

		return;

	}

	//
	// Concatenate each part together and post it
	//

	part3 << UT ( "world.news.this_occured_on", "This occured on " ) << al->date.GetLongString ();

	headline << '\x0';
	part1 << '\x0';
	part2 << '\x0';
	part3 << '\x0';
	part4 << '\x0';
	part5 << '\x0';
	part6 << '\x0';

	std::ostrstream details;
	details << part1.str () << "\n\n" << part2.str () << "\n\n" << part3.str () << "\n\n"
			<< part4.str () << "\n\n" << part5.str () << "\n\n" << part6.str () << '\x0';

	News *news = new News ();
	news->SetHeadline ( headline.str () );
	news->SetDetails ( details.str () );
	news->SetData ( NEWS_TYPE_HACKED, comp->ip );

	headline.rdbuf()->freeze( 0 );
	part1.rdbuf()->freeze( 0 );
	part2.rdbuf()->freeze( 0 );
	part3.rdbuf()->freeze( 0 );
	part4.rdbuf()->freeze( 0 );
	part5.rdbuf()->freeze( 0 );
	part6.rdbuf()->freeze( 0 );
	details.rdbuf()->freeze( 0 );
	//delete [] headline.str ();
	//delete [] part1.str ();
	//delete [] part2.str ();
	//delete [] part3.str ();
	//delete [] part4.str ();
	//delete [] part5.str ();
	//delete [] part6.str ();
	//delete [] details.str ();

	// ReImagined (phase 2, news texts): the values and choices the text above used, then the data text replaces it
	{
		int hacks = comp->NumRecentHacks ();
		int stage = ( hacks == 0 || hacks == 1 ) ? 0 : hacks == 2 ? 1 : hacks == 3 ? 2 : 3;
		int draws [3] = { ri_r1, ri_r2, ri_r3 };
		const char *names [5] = { "headline", "intro", "history", "effects", "action" };
		RiNewsText ritext ( ri_kind );
		ritext.Set ( "computer", comp->name.c_str () );
		ritext.Set ( "company", comp->companyname.c_str () );
		ritext.Set ( "date", al->date.GetLongString () );
		for ( int i = 0; i < 5; ++i ) ritext.Pick ( names [i], stage < 3 ? stage : 3 + draws [ri_from [i]] );
		ritext.Apply ( news );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert (cu);
	cu->CreateNews ( news );

}

void NewsGenerator::ComputerDestroyed ( Computer *comp, bool filesdeleted )
{

	UplinkAssert ( comp );

	RiMarketOnComputerDestroyed ( comp, filesdeleted );			// ReImagined: stock collapse, possible bankruptcy

		/* ==========================================================
			Structure

			headline
			Part1		:		Who was broken into, everything destroyed
			Part2		:		Details of destruction
			part2b		:		(If applicable) Files recovered
			Part3		:		Consequences
			Part4		:		Actions

		   ========================================================== */

	std::ostrstream headline;
	std::ostrstream part1, part2, part3, part4;
	int ri_r1, ri_r2, ri_r3, ri_r4, ri_r5;			// ReImagined (phase 2, news texts): the variants the C++ picks

	ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText

		case 1 :			headline << UT ( "world.news.hackers_take_down_major_computer_system", "Hackers take down major computer system" );						break;
		case 2 :			headline << UT ( "world.news.large_corporation_stung_by_malicious_hacker", "Large corporation stung by malicious hacker attack" );			break;
		case 3 :			headline << UT ( "world.news.aggressive_computer_attacker_leaves_system_crippled", "Aggressive computer attacker leaves system crippled" );			break;
	}

	ri_r2 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText

		case 1 :			part1 << comp->companyname << UT ( "world.news.have_taken_a_major_blow_to", " have taken a major blow to their operations today as a malicious "
							"computer hacker penetrated one of their key computer systems and caused terminal damage." );
							break;

		case 2 :			part1 << UT ( "world.news.a_lone_hacker_has_penetrated_one", "A lone hacker has penetrated one of the primary computer systems of " )
							<< comp->companyname << UT ( "world.news.and_deliberately_shut_down_the_system", " and deliberately shut down the system." );
							break;

		case 3 :			part1 << UT ( "world.news.federal_agents_are_now_searching_for", "Federal agents are now searching for the identity of a computer criminal "
							"who broke into the " ) << comp->name << UT ( "world.news.and_deliberately_destroyed_the_machine", " and deliberately destroyed the machine." );
							break;

	}

	ri_r3 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r3 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText

		case 1 :			part2 << UT ( "world.news.it_has_been_difficult_to_piece", "It has been difficult to piece together exactly what happened, but it appears "
							"that a system wide failure of the computer system was caused by the hackers actions.  "
							"Experts say the entire operating system will have to be replaced." );
							break;

		case 2 :			part2 << UT ( "world.news.industry_experts_have_re_created_the", "Industry experts have re-created the final moments of the system crash from "
							"access logs on another machine.  A few moments before the computer shut down, a lone "
							"hacker forced his way into the system after bypassing the security, entered into "
							"administrative mode and deleted several key system files, causing the machine to malfunction." );
							break;

		case 3 :			part2 << UT ( "world.news.a_single_hacker_is_responsible_for", "A single hacker is responsible for this high-tech crime.  Moments before the failure "
							"he hacked into the system and deliberatly brought about its destruction.  The exact method has "
							"not yet been determined." );
							break;

	}

	if ( filesdeleted ) {

		part2 << UT ( "world.news.the_company_stated_in_their_press", "\nThe company stated in their press release that all files had been totally destroyed." );

	}
	else {

		part2 << UT ( "world.news.extensive_damage_was_done_but_the", "\nExtensive damage was done but the company has been able to salvage most of the data." );

	}

	ri_r4 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r4 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText

		case 1 :			part3 << UT ( "world.news.the_city_witnessed_a_sharp_drop", "The city witnessed a sharp drop in the share price today as news of this disaster "
							"reached investors.  It seems that nobody is safe after such a high profile system is destroyed.  " )
							<< comp->companyname << UT ( "world.news.said_that_millions_of_credits_of", " said that millions of credits of damage had been done already." );
							break;

		case 2 :			part3 << UT ( "world.news.this_system_failure_will_cost_the", "This system failure will cost the company dearly.  It seems the data on the system is "
							"lost for good, and the costs of repairing this damage could spiral into millions of dollars.  "
							"Industry analysts say the company is looking at some rough times ahead." );
							break;

		case 3 :			part3 << UT ( "world.news.today_the_company_chairman_tried_to", "Today the company chairman tried to play down the significance of this event, no doubt "
							"trying to avoid a public relations disaster as well as a system failure.  There can be little "
							"doubt that this set back will cost the company dearly." );
							break;

	}

	ri_r5 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r5 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText

		case 1 :			part4 << UT ( "world.news.company_executives_today_released_a_press", "Company executives today released a press statement, indicating they were investigating "
							"the incident and would be seeking outside assistance from industry professionals." );
							break;

		case 2 :			part4 << UT ( "world.news.federal_agents_have_been_brought_in_2", "Federal agents have been brought in on the case and will no doubt be searching for "
							"the identity of this dangerous computer hacker." );
							break;

		case 3 :			part4 << comp->companyname << UT ( "world.news.have_tightened_security_on_their_remaining", " have tightened security on their remaining computer systems, "
							"and federal agents from the government cyber-crimes division were seen entering the corporate "
							"headquarters today." );
							break;

	}


	//
	// Concatenate each part together and post it
	//

	headline << '\x0';
	part1 << '\x0';
	part2 << '\x0';
	part3 << '\x0';
	part4 << '\x0';

	std::ostrstream details;
	details << part1.str () << "\n\n" << part2.str () << "\n\n" << part3.str () << "\n\n" << part4.str () << '\x0';

	News *news = new News ();
	news->SetHeadline ( headline.str () );
	news->SetDetails ( details.str () );

	if ( filesdeleted ) news->SetData ( NEWS_TYPE_COMPUTERDESTROYED, comp->ip );
	else				news->SetData ( NEWS_TYPE_COMPUTERSHUTDOWN, comp->ip );

	headline.rdbuf()->freeze( 0 );
	part1.rdbuf()->freeze( 0 );
	part2.rdbuf()->freeze( 0 );
	part3.rdbuf()->freeze( 0 );
	part4.rdbuf()->freeze( 0 );
	details.rdbuf()->freeze( 0 );
	//delete [] headline.str ();
	//delete [] part1.str ();
	//delete [] part2.str ();
	//delete [] part3.str ();
	//delete [] part4.str ();
	//delete [] details.str ();


	// ReImagined (phase 2, news texts): the values and choices the text above used, then the data text replaces it
	{
		RiNewsText ritext ( "destroyed" );
		ritext.Set ( "computer", comp->name.c_str () );
		ritext.Set ( "company", comp->companyname.c_str () );
		ritext.Pick ( "headline", ri_r1 );
		ritext.Pick ( "intro", ri_r2 );
		ritext.Pick ( "damage", ri_r3 );
		ritext.Pick ( "recovery", filesdeleted ? 0 : 1 );
		ritext.Pick ( "consequences", ri_r4 );
		ritext.Pick ( "action", ri_r5 );
		ritext.Apply ( news );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert (cu);
	cu->CreateNews ( news );

}

void NewsGenerator::AllFilesStolen ( Computer *comp, const char *filetype, int totalfilesize )		// ReImagined: const
{

	UplinkAssert (comp);

	// Filetype is SCIENTIFIC, CORPORATE, CUSTOMER or SOFTWARE

	/* =======================================================
		Structure:

		Headline
		Part1		:		Who was broken into, all files stolen
		Part2		:		Possible use of computer / type of data / Total size
		Part3		:		Consequences / Actions

		====================================================== */

	std::ostrstream headline;
	std::ostrstream part1, part2, part3;

    totalfilesize = 10 * int(totalfilesize/10);

	switch ( comp->NumRecentHacks () ) {

		case 0:
		case 1:				part1 << comp->companyname << UT ( "world.news.discovered_this_morning_that_a_massive", " discovered this morning that a massive quantity of computer data "
									"had been stolen from one of their Central Mainframes." );
							break;

		case 2:				part1 << UT ( "world.news.a_computer_hacker_entered_the_central", "A computer hacker entered the Central File Server of " ) << comp->companyname << UT ( "world.news.today_and_copied_a_huge_portion", " today and "
									"copied a huge portion of computer data to an unknown location.  This incident comes less than "
									"a month after a similar incident where their central mainframe was compromised." );
							break;

		case 3:				part1 << comp->companyname << UT ( "world.news.are_once_again_reviewing_their_security", " are once again reviewing their security procedures after revealing that "
									"their central mainframe has been compromised for the third time in a month, with massive amounts "
									"of confidential data being transfered away." );
							break;

		default:			part1 << comp->companyname << UT ( "world.news.have_suffered_yet_another_embarrassing_security", " have suffered yet another embarrassing security breach, today revealing "
									"that a massive quantity of private data was stolen from their central mainframe.  This system has "
									"been targetted repeatedly in recent times." );

	};

	if ( strcmp ( filetype, "SCIENTIFIC" ) == 0 ) {

		headline << UT ( "world.news.gigaquads_of_scientific_data_copied_by", "Gigaquads of scientific data copied by hacker" );

		part2 << UT ( "world.news.the_stolen_files_contained_data_from", "The stolen files contained data from a massive scientific research program, which " ) << comp->companyname
			  << UT ( "world.news.had_been_working_on_for_the", " had been working on for the past 3 years.\n" )
              << UT ( "world.news.around", "Around " ) << totalfilesize << UT ( "world.news.gigaquads_of_data_was_copied_before", " Gigaquads of data was copied before the intruder disconnected." );
		part3 << comp->companyname << UT ( "world.news.will_undoubtedly_try_to_discover_the", " will undoubtedly try to discover the corporation behind this theft." );

	}
	else if ( strcmp ( filetype, "CORPORATE" ) == 0 ) {

		headline << UT ( "world.news.no_data_is_secure_gigaquads_stolen", "No data is secure - GigaQuads stolen in 'impossible' hack" );

		part2 << UT ( "world.news.it_is_believed_around", "It is believed around " ) << totalfilesize << UT ( "world.news.gigaquads_of_confidential_corporate_data_was", " Gigaquads of confidential "
				 "corporate data was stolen by this hacker, and it was probably copied to a temporary fileserver somewhere "
				 "on the web." );

		part3 << comp->companyname << UT ( "world.news.have_said_that_they_are_considering", " have said that they are considering all options to catch this hacker, and "
				 "the corporation that paid him." );

	}
	else if ( strcmp ( filetype, "CUSTOMER" ) == 0 ) {

		headline << UT ( "world.news.personal_customer_data_copied_by_hacker", "Personal customer data copied by hacker" );

		part2 << UT ( "world.news.the_computer_system_stored_hundreds_of", "The computer system stored hundreds of GigaQuads of personal data on all of the corporation's customers.  "
				 "This data is now in the public domain.  Over " ) << totalfilesize << UT ( "world.news.gigaquads_of_data_was_stolen", " Gigaquads of data was stolen." );

		part3 << comp->companyname << UT ( "world.news.tried_to_reassure_the_public_today", " tried to reassure the public today, and issued a statement saying they had brought "
				 "in Federal Agents to try and find the corporation responsible." );

	}
	else if ( strcmp ( filetype, "SOFTWARE" ) == 0 ) {

		headline << UT ( "world.news.two_years_of_software_development_stolen", "Two years of software development - stolen" );

		part2 << comp->companyname << UT ( "world.news.had_been_working_on_several_advanced", " had been working on several advanced software products and this computer system "
				"was their primary file server.  Most of their proprietary source code has been copied - over " )
                << totalfilesize << UT ( "world.news.gigaquads_of_data_immediately_compromising_several", " Gigaquads of data, immediately "
				"compromising several of their planned security systems." );

		part3 << UT ( "world.news.federal_agents_have_been_called_in_2", "Federal Agents have been called in to help track down the Corporation and the hacker responsible." );

	}


	//
	// Concatenate each part together and post it
	//

	headline << '\x0';
	part1 << '\x0';
	part2 << '\x0';
	part3 << '\x0';

	std::ostrstream details;
	details << part1.str () << "\n\n" << part2.str () << "\n\n" << part3.str () << '\x0';

	News *news = new News ();
	news->SetHeadline ( headline.str () );
	news->SetDetails ( details.str () );
	news->SetData ( NEWS_TYPE_STOLEN, comp->ip );

	headline.rdbuf()->freeze( 0 );
	part1.rdbuf()->freeze( 0 );
	part2.rdbuf()->freeze( 0 );
	part3.rdbuf()->freeze( 0 );
	details.rdbuf()->freeze( 0 );
	//delete [] headline.str ();
	//delete [] part1.str ();
	//delete [] part2.str ();
	//delete [] part3.str ();
	//delete [] details.str ();

	// ReImagined (phase 2, news texts): the values and choices the text above used, then the data text replaces it
	{
		int hacks = comp->NumRecentHacks ();
		int stage = ( hacks == 0 || hacks == 1 ) ? 0 : hacks == 2 ? 1 : hacks == 3 ? 2 : 3;
		int type = strcmp ( filetype, "SCIENTIFIC" ) == 0 ? 0 : strcmp ( filetype, "CORPORATE" ) == 0 ? 1 :
		           strcmp ( filetype, "CUSTOMER" ) == 0 ? 2 : strcmp ( filetype, "SOFTWARE" ) == 0 ? 3 : -1;
		RiNewsText ritext ( "stolen" );
		ritext.Set ( "computer", comp->name.c_str () );
		ritext.Set ( "company", comp->companyname.c_str () );
		ritext.Set ( "filesize", totalfilesize );
		ritext.Pick ( "intro", stage );
		ritext.Pick ( "headline", type );
		ritext.Pick ( "data", type );
		ritext.Pick ( "consequences", type );
		ritext.Apply ( news );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert (cu);
	cu->CreateNews ( news );

}

void NewsGenerator::AllFilesDeleted ( Computer *comp, char *filetype )
{

	RiMarketOnAllFilesDeleted ( comp );							// ReImagined

	// Filetype is SCIENTIFIC, CORPORATE, CUSTOMER or SOFTWARE

	UplinkAssert (comp);

		/* ===========================================================
			Structure:

			Headline
			Part1		:		Who was broken into, all files where deleted
			Part2		:		Type of data / use of computer
			Part3		:		Consequences / actions

		   =========================================================== */

	std::ostrstream headline;
	std::ostrstream part1, part2, part3;


	switch ( comp->NumRecentHacks () ) {

		case 0:
		case 1:				part1 << comp->companyname << UT ( "world.news.found_themselves_in_the_public_eye", " found themselves in the public eye today as one of their "
								  "primary computer systems suffered a complete failure, resulting in a large amount "
								  "of lost data." );
							break;

		case 2:				part1 << comp->companyname << UT ( "world.news.again_found_themselves_in_trouble_as", " again found themselves in trouble as gigaquds of data where "
								  "wiped from their system.  In a statement today the company claimed it had evidence "
								  "that the files where deliberately deleted by a malicious hacker." );
							break;

		default:			part1 << comp->companyname << UT ( "world.news.are_today_boosting_their_security_systems", " are today boosting their security systems as their file servers "
								  "suffered yet another complete failure.  The company has come under attack on several "
								  "occasions in the last month by hackers who have yet to be identified." );
							break;

	};

	if ( strcmp ( filetype, "SCIENTIFIC" ) == 0 ) {

		headline << UT ( "world.news.computer_failure_blaimed_for_research_loss", "Computer failure blaimed for research loss" );

		part2 << UT ( "world.news.the_data_deleted_was_the_combined", "The data deleted was the combined results of a large scale scientific test, being conducted "
				 "by " ) << comp->companyname << UT ( "world.news.in_order_to_develop_new_technology", " in order to develop new technology." );

		part3 << UT ( "world.news.in_a_statement_today_the_company", "In a statement today the company said that serious damage had been done and that it "
				 "could cost the company millions of dollars to perform the research again." );

	}
	else if ( strcmp ( filetype, "CORPORATE" ) == 0 ) {

		headline << UT ( "world.news.major_corporation_suffers_complete_data_loss", "Major corporation suffers complete data loss" );

		part2 << UT ( "world.news.the_company_found_that_masses_of", "The company found that masses of corporate data has been destroyed." );

		part3 << UT ( "world.news.it_is_not_known_how_much", "It is not known how much this will cost the company but there is little doubt that serious damage "
				 "has been done.  This level of data loss could not occur without serious repurcusions." );

	}
	else if ( strcmp ( filetype, "CUSTOMER" ) == 0 ) {

		headline << comp->companyname << UT ( "world.news.loses_gigaquads_of_customer_data_due", " loses gigaquads of customer data due to 'malicious hackers'" );

		part2 << UT ( "world.news.the_computer_system_that_was_damaged", "The computer system that was damaged was used to hold customer records and sales data.  It is "
			     "believed that all backups of the data were also destroyed, leading the company to believe that "
				 "this was a deliberate act." );

		part3 << comp->companyname << UT ( "world.news.today_issued_a_statement_saying_that", " today issued a statement saying that they were investigating the incident." );

	}
	else if ( strcmp ( filetype, "SOFTWARE" ) == 0 ) {

		headline << UT ( "world.news.proprietary_software_source_code_deleted_by", "Proprietary software source code deleted by hacker" );

		part2 << UT ( "world.news.upon_investigating_the_damaged_computer_the", "Upon investigating the damaged computer, the company found that much of their software that was "
			     "still in development had been deleted, along with all source code and back ups.  It was claimed "
				 "that the revolutionary software would dominate the market once released." );

		part3 << comp->companyname << UT ( "world.news.have_undoubtably_suffered_a_large_loss", " have undoubtably suffered a large loss here, which could cost the company "
				 "millions." );

	}


	//
	// Concatenate each part together and post it
	//

	headline << '\x0';
	part1 << '\x0';
	part2 << '\x0';
	part3 << '\x0';

	std::ostrstream details;
	details << part1.str () << "\n\n" << part2.str () << "\n\n" << part3.str () << '\x0';

	News *news = new News ();
	news->SetHeadline ( headline.str () );
	news->SetDetails ( details.str () );
	news->SetData ( NEWS_TYPE_DELETED, comp->ip );

	headline.rdbuf()->freeze( 0 );
	part1.rdbuf()->freeze( 0 );
	part2.rdbuf()->freeze( 0 );
	part3.rdbuf()->freeze( 0 );
	details.rdbuf()->freeze( 0 );
	//delete [] headline.str ();
	//delete [] part1.str ();
	//delete [] part2.str ();
	//delete [] part3.str ();
	//delete [] details.str ();

	// ReImagined (phase 2, news texts): the values and choices the text above used, then the data text replaces it
	{
		int hacks = comp->NumRecentHacks ();
		int stage = ( hacks == 0 || hacks == 1 ) ? 0 : hacks == 2 ? 1 : 2;
		int type = strcmp ( filetype, "SCIENTIFIC" ) == 0 ? 0 : strcmp ( filetype, "CORPORATE" ) == 0 ? 1 :
		           strcmp ( filetype, "CUSTOMER" ) == 0 ? 2 : strcmp ( filetype, "SOFTWARE" ) == 0 ? 3 : -1;
		RiNewsText ritext ( "deleted" );
		ritext.Set ( "computer", comp->name.c_str () );
		ritext.Set ( "company", comp->companyname.c_str () );
		ritext.Pick ( "intro", stage );
		ritext.Pick ( "headline", type );
		ritext.Pick ( "data", type );
		ritext.Pick ( "consequences", type );
		ritext.Apply ( news );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert (cu);
	cu->CreateNews ( news );

}

void NewsGenerator::Arrested ( Person *person, Computer *comp, char *reason )
{

	UplinkAssert ( person );
	UplinkAssert ( reason );
	// comp can be NULL


		/* ==========================================================
			Structure:

			Headline
			Part1		:		Intro and basic overview
			part2		:		Background of person
			part3		:		World reaction / consequences

		   ========================================================== */

	std::ostrstream headline;
	std::ostrstream part1, part2, part3;
	int ri_r1 = -1, ri_r2 = -1;					// ReImagined (phase 2, news texts): the variants the C++ picks

	part1 << UT ( "world.news.earlier_today_a_man_was_arrested", "Earlier today a man was arrested by Federal Agents for " ) << reason;

	// ================================================================================================================
	// Civilian caught
	// ================================================================================================================

	if ( person->rating.uplinkrating == 0 ) {

		ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
			case 1 :			headline << UT ( "world.news.man_arrested_for_computer_crime", "Man arrested for Computer Crime" );							break;
			case 2 :			headline << UT ( "world.news.police_arrest_suspect_in_computer_fraud", "Police arrest suspect in Computer fraud crime" );			break;
			case 3 :			headline << UT ( "world.news.federal_agents_arrest_suspect_in_dawn", "Federal agents arrest suspect in dawn raid" );				break;
		}

		part2 << UT ( "world.news.the_man_arrested_who_has_been", "The man arrested, who has been named as " ) << person->name << UT ( "world.news.has_protested_his_innocence_from_the", ", has protested his innocence "
				 "from the start, claiming he has no knowledge of Computers at all and could not have "
				 "committed this crime." );

		ri_r2 = NumberGenerator::RandomNumber ( 2 );  switch ( ri_r2 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
			case 1 :			part3 << UT ( "world.news.the_man_will_face_court_in", "The man will face court in a few months time for these crimes and could serve "
										 " several years in jail for this crime." );
								break;
			case 2 :			part3 << UT ( "world.news.this_case_will_go_to_court", "This case will go to court and he may face some time in jail.  "
										 "Friends and family today began a campaign to prove his innocence, claiming "
										 "that he does not have the knowledge or equipment necessary to complete "
										 "the crimes he is accused of." );
								break;
		}

	}

	// ================================================================================================================
	// Amateur hacker caught
	// ================================================================================================================

	else if ( person->rating.uplinkrating < 3 ) {

		ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
			case 1 :			headline << UT ( "world.news.amateur_hacker_caught_and_arrested", "Amateur hacker caught and arrested" );						break;
			case 2 :			headline << UT ( "world.news.federal_agents_catch_hacker_red_handed", "Federal Agents catch hacker red handed" );					break;
			case 3 :			headline << UT ( "world.news.part_time_hacker_brought_to_justice", "Part-time hacker brought to justice" );						break;
		}

		part2 << UT ( "world.news.the_man_has_been_named_by", "The man has been named by Federal Agents as " ) << person->name << UT ( "world.news.and_is_on_record_with_a", ", and is on record with a "
				 "history of small time computer crime.  Police who arrested him found Computer equipment and "
				 "hardware for hacking in his house.  It is believed this man was a part-time employee of the "
				 "underground hacker group Uplink-Corporation, where he went by the hacker alias of " )
				 << ((Agent *) person)->handle << ".";

		part3 << UT ( "world.news.he_may_not_get_a_chance", "He may not get a chance to hack again however, as he could face up to ten years in prison." );

	}

	// ================================================================================================================
	// Experienced hacker caught
	// ================================================================================================================

	else if ( person->rating.uplinkrating < 11 ) {

		ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
			case 1 :			headline << UT ( "world.news.experienced_computer_hacker_finally_caught", "Experienced computer hacker finally caught" );				break;
			case 2 :			headline << UT ( "world.news.federal_agents_catch_up_with_underground", "Federal Agents catch up with underground Hacker" );			break;
			case 3 :			headline << UT ( "world.news.high_ranked_uplink_agent_arrested", "High-ranked Uplink Agent arrested" );						break;
		}

		part2 << UT ( "world.news.the_man_s_real_name_is", "The man's real name is " ) << person->name << UT ( "world.news.and_he_is_a_well_known", " and he is a well known player in the underground "
				 "hacker scene.  It is believed he is a full-time freelance hacker, working for several organised "
				 "groups including the well known Uplink-Corporation, where he went by the hacker alias of " )
				 << ((Agent *) person)->handle << ".";

		part3 << UT ( "world.news.police_suspect_this_man_of_multiple", "Police suspect this man of multiple computer crimes and as such it is believed he will serve "
			     "between ten and fifteen years inprisonment, and most likely a life ban on the use of computers." );


	}

	// ================================================================================================================
	// Hacker demi-god caught
	// ================================================================================================================

	else {

		ri_r1 = NumberGenerator::RandomNumber ( 3 );  switch ( ri_r1 + 1 ) {		// ReImagined (phase 2, news texts): the choice is also handed to RiNewsText
			case 1 :			headline << UT ( "world.news.hacker_ring_leader_arrested_in_dawn", "Hacker ring-leader arrested in dawn raid" );					break;
			case 2 :			headline << UT ( "world.news.police_arrest_hacker_demi_god", "Police arrest hacker 'Demi-God'" );							break;
			case 3 :			headline << UT ( "world.news.federal_agents_pleased_with_arrest_of", "Federal Agents pleased with arrest of hacker leader" );		break;
		}

		part2 << UT ( "world.news.the_man_in_question_is", "The man in question is " ) << person->name << UT ( "world.news.and_he_is_a_well_established", " and he is a well established member of the secretive "
				 "underground hacker movement Uplink-Corporation, where he worked behind the hacker alias of " )
				 << ((Agent *) person)->handle << UT ( "world.news.his_rating_is_incredibly_high_suggesting", ".  His rating is incredibly high, suggesting a long "
				 "history of computer crime.  Police have had a file on this many for several years but have finally "
				 "caught him red handed." );

		part3 << UT ( "world.news.due_to_the_nature_of_his", "Due to the nature of his history, it is believed the prosecution may push for a life sentence for "
				 "this man.  The courts are becoming increasingly hostile to hackers and they may decide to deal a "
				 "heavy punishment to this hacker as a warning to others." );

	}


	//
	// Concatenate each part together and post it
	//

	headline << '\x0';
	part1 << '\x0';
	part2 << '\x0';
	part3 << '\x0';

	std::ostrstream details;
	details << part1.str () << "\n\n" << part2.str () << "\n\n" << part3.str () << '\x0';

	News *news = new News ();
	news->SetHeadline ( headline.str () );
	news->SetDetails ( details.str () );
	news->SetData ( NEWS_TYPE_ARREST, person->name, comp ? comp->ip.c_str () : NULL );		// ReImagined: RiString

	headline.rdbuf()->freeze( 0 );
	part1.rdbuf()->freeze( 0 );
	part2.rdbuf()->freeze( 0 );
	part3.rdbuf()->freeze( 0 );
	details.rdbuf()->freeze( 0 );
	//delete [] headline.str ();
	//delete [] part1.str ();
	//delete [] part2.str ();
	//delete [] part3.str ();
	//delete [] details.str ();

	// ReImagined (phase 2, news texts): the values and choices the text above used, then the data text replaces it
	{
		int rating = person->rating.uplinkrating;
		int tier = rating == 0 ? 0 : rating < 3 ? 1 : rating < 11 ? 2 : 3;
		RiNewsText ritext ( "arrested" );
		ritext.Set ( "reason", reason );
		ritext.Set ( "person", person->name.c_str () );
		if ( tier > 0 ) ritext.Set ( "handle", ((Agent *) person)->handle.c_str () );
		ritext.Pick ( "headline", tier * 3 + ri_r1 );
		ritext.Pick ( "background", tier );
		ritext.Pick ( "outcome", tier == 0 ? ri_r2 : tier + 1 );
		ritext.Apply ( news );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert (cu);
	cu->CreateNews ( news );

}
