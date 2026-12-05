
#ifndef _included_dictionaryhacker_h
#define _included_dictionaryhacker_h


#include "vanbakel.h"

#include "interface/taskmanager/uplinktask.h"


#define DICTIONARYHACKER_WAITING		0
#define DICTIONARYHACKER_INPROGRESS		1
#define DICTIONARYHACKER_FAILED			2			// ReImagined (A11): password not in the dictionary


class DictionaryHacker : public UplinkTask  
{

protected:

	int status;
	int currentindex;
	char *username;
	char *password;

	float numticksrequired;
	int progress;

	time_t timersync;								// ReImagined (A11): how long the failure message stays

protected:

	static void DictionaryHackerDraw ( Button *button, bool highlighted, bool clicked );	
	static void DictionaryHackerClick ( Button *button );

	static void CloseClick ( Button *button );

public:

	DictionaryHacker();

	virtual ~DictionaryHacker();

	void SetTarget ( UplinkObject *uo, char *uos, int uoi );				

	void Initialise ();     // Called at creation time, neccisary
	void Tick ( int n );           // n ticks occur
	
	void CreateInterface ();       
	void RemoveInterface ();
	void ShowInterface ();

	bool IsInterfaceVisible ();     

};

#endif

