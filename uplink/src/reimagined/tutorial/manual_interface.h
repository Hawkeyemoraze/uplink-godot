// ReImagined (C6-b): the in-game manual, a local screen in the right-hand panel (toolbar button
// "Manual"). Topics: manualdata.h.

#ifndef _included_reimagined_manual_interface_h
#define _included_reimagined_manual_interface_h

#include "interface/localinterface/localinterfacescreen.h"

#include "reimagined/tutorial/manualdata.h"

class ManualInterface : public LocalInterfaceScreen
{
public:
    ManualInterface ();
    ~ManualInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

const RiManualData &RiManualGet ();                 // data/manual, software and hardware rows; loaded on first use
// Opens the manual at a topic id ("sw.Password_Breaker"). A topic that does not exist opens the list.
// Returns whether the topic exists.
bool RiManualOpenTopic ( const char *id );
bool RiManualHasTopic ( const char *id );

#endif
