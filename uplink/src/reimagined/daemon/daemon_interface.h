/*

  ReImagined: Script Daemon chat panel (C3-AI)

  A local screen in the right-hand panel, opened from the "Daemon" toolbar
  button (shown while Script_Daemon is installed) or by running Script_Daemon
  from the software menu. A scrolling transcript, and one prompt line:
  type an order with the mouse over the prompt and press Return.

  */

#ifndef _included_reimagined_daemon_interface_h
#define _included_reimagined_daemon_interface_h

#include "interface/localinterface/localinterfacescreen.h"

class DaemonInterface : public LocalInterfaceScreen
{
public:
    DaemonInterface ();
    ~DaemonInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

#endif
