/*

  ReImagined (C1): Gateway Monitor (local screen, right-hand panel).

  Opened from the "Defence" toolbar button, which appears once the player owns
  any hardening hardware or has been threatened, and from the red alert that
  flashes under the top toolbar while someone is tracing or inside the gateway.

    Threat line     quiet / rumours / interest / active hostility
    Status line     what the current threat is doing (warning signs, intrusion
                    progress, flood time left), and who it is, as far as known
    Disconnect      throws an intruder out (needs a Gateway Firewall)
    Status page     damage list with Repair, then the event log, newest first
    Harden page     the hardening hardware (data/hardware/c1defense.json) with Buy
    Rivals page     the rivals met so far; Report hands a rival's case notes to
                    the authorities

  */

#ifndef _included_gatewaymonitor_interface_h
#define _included_gatewaymonitor_interface_h

#include "interface/localinterface/localinterfacescreen.h"

class GatewayMonitorInterface : public LocalInterfaceScreen
{
public:
    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

#endif
