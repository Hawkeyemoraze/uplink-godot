
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "world/company/news.h"

#include "mmgr.h"


News::News ()
{

	details = NULL;
	NEWSTYPE = NEWS_TYPE_NONE;

    headline = " ";		// ReImagined: RiString, any length
    data1 = " ";		// ReImagined: RiString, any length
    data2 = " ";		// ReImagined: RiString, any length

}

News::~News ()
{

	if ( details ) delete [] details;
		
}

void News::SetDate ( Date *newdate )
{

	date.SetDate ( newdate );

}

void News::SetHeadline ( const char *newheadline )		// ReImagined: const
{

	headline = newheadline;		// ReImagined: RiString, any length

}

void News::SetDetails ( char *newdetails )
{

	if ( details )
		delete [] details;
	details = new char [strlen(newdetails)+1];
	UplinkSafeStrcpy ( details, newdetails );

}

char *News::GetDetails ()
{

	return details;

}

void News::SetData ( int newNEWSTYPE, const char *newdata1, const char *newdata2 )		// ReImagined: const
{

	NEWSTYPE = newNEWSTYPE;

	if ( newdata1 ) {
		data1 = newdata1;		// ReImagined: RiString, any length
	}
	else
		data1 = " ";		// ReImagined: RiString, any length

	if ( newdata2 ) {
		data2 = newdata2;		// ReImagined: RiString, any length
	}
	else
		data2 = " ";		// ReImagined: RiString, any length

}

bool News::Load  ( FILE *file )
{
	
	LoadID ( file );

	if ( !date.Load ( file ) ) return false;
	if ( !FileReadData ( &NEWSTYPE,	sizeof(NEWSTYPE), 1, file ) ) return false;

	if ( !LoadDynamicStringPtr ( headline, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( data1, file ) ) return false;		// ReImagined: RiString
	if ( !LoadDynamicStringPtr ( data2, file ) ) return false;		// ReImagined: RiString

	if ( !LoadDynamicStringPtr ( &details, file ) ) return false;

	LoadID_END ( file );

	return true;

}

void News::Save  ( FILE *file )
{
	
	SaveID ( file );

	date.Save ( file );
	fwrite ( &NEWSTYPE, sizeof(NEWSTYPE), 1, file );

	SaveDynamicString ( headline, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( data1, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( data2, file );		// ReImagined: RiString, no length limit

	SaveDynamicString ( details, file );

	SaveID_END ( file );

}

void News::Print ()
{

	printf ( "News: %s\n", headline.c_str () );		// ReImagined: RiString
	date.Print ();
	printf ( "%s\n", details );
	
	printf ( "NEWSTYPE:%d\n", NEWSTYPE );
	printf ( "data1 = %s\n", data1.c_str () );		// ReImagined: RiString
	printf ( "data2 = %s\n", data2.c_str () );		// ReImagined: RiString
		
}
	
char *News::GetID ()
{

	return "NEWS";

}

int News::GetOBJECTID ()
{

	return OID_NEWS;

}
