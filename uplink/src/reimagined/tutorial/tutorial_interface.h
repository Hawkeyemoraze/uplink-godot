// ReImagined (C6-b): the tutorial's chapter list, a local screen in the right-hand panel.

#ifndef _included_reimagined_tutorial_interface_h
#define _included_reimagined_tutorial_interface_h

#include "interface/localinterface/localinterfacescreen.h"

class TutorialInterface : public LocalInterfaceScreen
{
public:
    TutorialInterface ();
    ~TutorialInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();

    static void Refresh ();             // chapter ticks changed
};

#endif
