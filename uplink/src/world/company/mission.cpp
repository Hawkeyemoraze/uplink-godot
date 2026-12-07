
#include <string.h>

#include "gucci.h"

#include "game/game.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "world/world.h"
#include "world/company/mission.h"
#include "world/vlocation.h"
#include "world/generator/missiongenerator.h"

#include "mmgr.h"


Mission::Mission ()
{

	details = NULL;
	fulldetails = NULL;
	duedate = NULL;
    
	whysomuchmoney = NULL;
	howsecure = NULL;
	whoisthetarget = NULL;
	
	TYPE = MISSION_NONE;
	description = "";		// ReImagined: RiString, any length
	employer = "";		// ReImagined: RiString, any length
	contact = "";		// ReImagined: RiString, any length

	completionA = "";		// ReImagined: RiString, any length
	completionB = "";		// ReImagined: RiString, any length
	completionC = "";		// ReImagined: RiString, any length
	completionD = "";		// ReImagined: RiString, any length
	completionE = "";		// ReImagined: RiString, any length

	payment = 0;
	maxpayment = 0;
	paymentmethod = MISSIONPAYMENT_AFTERCOMPLETION;

    difficulty = 0;
    minuplinkrating = -1;
    acceptrating = 0;
	npcpriority = false;

}

Mission::~Mission ()
{

	if ( details )			delete [] details;
	if ( fulldetails )		delete [] fulldetails;
	if ( whysomuchmoney )	delete [] whysomuchmoney;
	if ( howsecure )		delete [] howsecure;
	if ( whoisthetarget )	delete [] whoisthetarget;

	if ( duedate ) delete duedate;

	DeleteLListData ( &links );
	DeleteBTreeData ( &codes );

}

void Mission::SetTYPE ( int newTYPE )
{

	TYPE = newTYPE;

}

void Mission::SetCompletion ( const char *newA, const char *newB, const char *newC, const char *newD, const char *newE )		// ReImagined: const
{

	// No need to set them if NULL is passed in - they will not be examined after all

	if ( newA ) {
		completionA = newA;		// ReImagined: RiString, any length
	}

	if ( newB ) {
		completionB = newB;		// ReImagined: RiString, any length
	}

	if ( newC ) {
		completionC = newC;		// ReImagined: RiString, any length
	}

	if ( newD ) {
		completionD = newD;		// ReImagined: RiString, any length
	}

	if ( newE ) {
		completionE = newE;		// ReImagined: RiString, any length
	}

}

void Mission::SetCreateDate ( Date *date )
{

	UplinkAssert ( date );
	createdate.SetDate ( date );

}

void Mission::SetNpcPriority ( bool newpriority )
{

	npcpriority = newpriority;

}

void Mission::SetDescription ( const char *newdescription )		// ReImagined: const
{

	description = newdescription;		// ReImagined: RiString, any length

}

void Mission::SetDetails ( char *newdetails )
{

	if ( details ) delete [] details;

	details = new char [strlen(newdetails)+1];
	UplinkSafeStrcpy ( details, newdetails );

}

void Mission::SetFullDetails ( char *newdetails )
{

	if ( fulldetails ) delete [] fulldetails;

	fulldetails = new char [strlen(newdetails)+1];
	UplinkSafeStrcpy ( fulldetails, newdetails );

}

void Mission::SetWhySoMuchMoney	( char *answer )
{

	if ( whysomuchmoney ) delete [] whysomuchmoney;
	whysomuchmoney = NULL;

	if ( answer ) {

		whysomuchmoney = new char [strlen(answer)+1];
		UplinkSafeStrcpy ( whysomuchmoney, answer );

	}

}

void Mission::SetHowSecure ( char *answer )
{

	if ( howsecure ) delete [] howsecure;
	howsecure = NULL;

	if ( answer ) {

		howsecure = new char [strlen(answer)+1];
		UplinkSafeStrcpy ( howsecure, answer );

	}

}

void Mission::SetWhoIsTheTarget ( char *answer )
{

	if ( whoisthetarget ) delete [] whoisthetarget;
	whoisthetarget = NULL;

	if ( answer ) {

		whoisthetarget = new char [strlen(answer)+1];
		UplinkSafeStrcpy ( whoisthetarget, answer );

	}

}

void Mission::SetEmployer ( const char *newemployer )		// ReImagined: const
{

	UplinkAssert ( game->GetWorld ()->GetCompany (newemployer) );

	employer = newemployer;		// ReImagined: RiString, any length

}

void Mission::SetContact ( const char *newcontact )		// ReImagined: const
{

	UplinkAssert ( game->GetWorld ()->GetPerson ( newcontact ) );

	contact = newcontact;		// ReImagined: RiString, any length

}

void Mission::SetPayment ( int newpayment, int newmaxpayment )
{

	payment = newpayment;

	if ( newmaxpayment != -1 )
		maxpayment = newmaxpayment;

	else
		maxpayment = payment;

}

void Mission::SetDifficulty ( int newdifficulty )
{

	difficulty = newdifficulty;

}

void Mission::SetMinRating ( int newrating )
{

	minuplinkrating = newrating;

}

void Mission::SetAcceptRating ( int newrating )
{

	acceptrating = newrating;

}

void Mission::GiveLink ( const char *ip )		// ReImagined: const
{

	UplinkTextFits ( ip, SIZE_VLOCATION_IP );		// ReImagined: warn instead of assert
	size_t theipsize = SIZE_VLOCATION_IP;
	char *theip = new char [theipsize];
	UplinkStrncpy ( theip, ip, theipsize );
	links.PutData ( theip );

}

void Mission::GiveCode ( const char *ip, const char *code )		// ReImagined: const
{

	UplinkTextFits ( ip, SIZE_VLOCATION_IP );		// ReImagined: warn instead of assert
	char theip [SIZE_VLOCATION_IP];
	UplinkStrncpy ( theip, ip, sizeof ( theip ) );

	char *thecode = new char [strlen(code)+1];
	UplinkSafeStrcpy ( thecode, code );

	codes.PutData ( theip, thecode );

}

void Mission::SetDueDate ( Date *newdate )
{

	if ( !duedate )
		duedate = new Date();

	duedate->SetDate( newdate );

}

Date *Mission::GetDueDate ()
{

	return duedate;

}

char *Mission::GetDetails ()
{

	UplinkAssert ( details );
	return details;

}

char *Mission::GetFullDetails ()
{

	UplinkAssert ( fulldetails );
	return fulldetails;

}

char *Mission::GetWhySoMuchMoney ()
{

	return whysomuchmoney;

}

char *Mission::GetHowSecure	()
{

	return howsecure;

}

char *Mission::GetWhoIsTheTarget ()
{

	return whoisthetarget;

}

bool Mission::Load  ( FILE *file )
{

	LoadID ( file );

	duedate = NULL;

	if ( !FileReadData ( &TYPE, sizeof(TYPE), 1, file ) ) return false;
	
	if ( !LoadDynamicStringPtr ( completionA, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( completionB, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( completionC, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( completionD, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( completionE, file ) ) return false;		// ReImagined: RiString

	if ( !createdate.Load ( file ) ) return false;

	if ( !LoadDynamicStringPtr ( employer, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( contact, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( description, file ) ) return false;		// ReImagined: RiString

	if ( !FileReadData ( &payment, sizeof(payment), 1, file ) ) return false;
	if ( !FileReadData ( &difficulty, sizeof(difficulty), 1, file ) ) return false;
	if ( !FileReadData ( &minuplinkrating, sizeof(minuplinkrating), 1, file ) ) return false;
	if ( !FileReadData ( &acceptrating, sizeof(acceptrating), 1, file ) ) return false;
	if ( !FileReadData ( &npcpriority, sizeof(npcpriority), 1, file) ) return false;
	
	if ( !LoadDynamicStringPtr ( &details, file ) ) return false;
	if ( !LoadDynamicStringPtr ( &fulldetails, file ) ) return false;
	if ( !LoadDynamicStringPtr ( &whysomuchmoney, file ) ) return false;
	if ( !LoadDynamicStringPtr ( &howsecure, file ) ) return false;
	if ( !LoadDynamicStringPtr ( &whoisthetarget, file ) ) return false;
	
	if ( !LoadLList ( &links, file ) ) return false;
	if ( !LoadBTree ( &codes, file ) ) return false;

	bool hasduedate;
	if ( !FileReadData ( &hasduedate, sizeof(hasduedate), 1, file ) ) return false;

	if ( hasduedate ) {
		duedate = new Date ();
		if ( !duedate->Load ( file ) ) return false;
	}

	if ( strcmp( game->GetLoadedSavefileVer(), "SAV57" ) >= 0 ) {

		if ( !FileReadData ( &maxpayment, sizeof(maxpayment), 1, file ) ) return false;
		if ( !FileReadData ( &paymentmethod, sizeof(paymentmethod), 1, file ) ) return false;

	}

	LoadID_END ( file );

	return true;

}

void Mission::Save  ( FILE *file )
{

	SaveID ( file );

	fwrite ( &TYPE, sizeof(TYPE), 1, file );
	
	SaveDynamicString ( completionA, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( completionB, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( completionC, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( completionD, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( completionE, file );		// ReImagined: RiString, no length limit

	createdate.Save ( file );

	SaveDynamicString ( employer, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( contact, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( description, file );		// ReImagined: RiString, no length limit

	fwrite ( &payment, sizeof(payment), 1, file );
	fwrite ( &difficulty, sizeof(difficulty), 1, file );
	fwrite ( &minuplinkrating, sizeof(minuplinkrating), 1, file );
	fwrite ( &acceptrating, sizeof(acceptrating), 1, file );
	fwrite ( &npcpriority, sizeof(npcpriority), 1, file );
	
	SaveDynamicString ( details, file );
	SaveDynamicString ( fulldetails, file );
	SaveDynamicString ( whysomuchmoney, file );
	SaveDynamicString ( howsecure, file );
	SaveDynamicString ( whoisthetarget, file );

	SaveLList ( &links, file );
	SaveBTree ( &codes, file );

	bool hasduedate = (duedate != NULL);
	fwrite ( &hasduedate, sizeof(hasduedate), 1, file );
	if ( hasduedate ) 	duedate->Save ( file );

	fwrite ( &maxpayment, sizeof(maxpayment), 1, file );
	fwrite ( &paymentmethod, sizeof(paymentmethod), 1, file );
	
	SaveID_END ( file );

}

void Mission::Print ()
{

	printf ( "Mission : TYPE=%d\n", TYPE );
	printf ( "Employer=%s, Payment=%d, Difficulty=%d, MinRating=%d, AcceptRating=%d, Description=%s\n",
			 employer.c_str (), payment, difficulty, minuplinkrating, acceptrating, description.c_str () );		// ReImagined: RiString
	printf ( "NPC priority = %d\n", npcpriority );
	createdate.Print ();
	printf ( "\tCompletionA = %s\n", completionA.c_str () );		// ReImagined: RiString
	printf ( "\tCompletionB = %s\n", completionB.c_str () );		// ReImagined: RiString
	printf ( "\tCompletionC = %s\n", completionC.c_str () );		// ReImagined: RiString
	printf ( "\tCompletionD = %s\n", completionD.c_str () );		// ReImagined: RiString
	printf ( "\tCompletionE = %s\n", completionE.c_str () );		// ReImagined: RiString
	printf ( "\tContact = %s\n", contact.c_str () );		// ReImagined: RiString
	printf ( "\tDetails=%s\n", details );
	printf ( "\tFullDetails=%s\n", fulldetails );
	printf ( "\tWhySoMuchMoney=%s\n", whysomuchmoney );
	printf ( "\tHowSecure=%s\n", howsecure );

	PrintLList ( &links );
	PrintBTree ( &codes );

	if ( duedate ) {
		printf ( "Due date :\n" );
		duedate->Print ();
	}
	else 
		printf ( "No due date\n" );

}
	
char *Mission::GetID ()
{

	return "MISSION";

}

int Mission::GetOBJECTID ()
{

	return OID_MISSION;

}

