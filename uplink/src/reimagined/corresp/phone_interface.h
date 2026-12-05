// ReImagined (F-MAIL): contact list and phone call screen. A local screen in the
// right-hand panel (toolbar button "Phone", shown once the agent knows a contact):
// the known contacts with Mail and Call, and during a call what the contact says
// and the answers the player can give.

#ifndef _included_ri_phone_interface_h
#define _included_ri_phone_interface_h

#include "interface/localinterface/localinterfacescreen.h"

class RiPhoneInterface : public LocalInterfaceScreen
{
public:
    RiPhoneInterface ();
    ~RiPhoneInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

#endif
