/*

  ReImagined: save slot / backup panel (task A3)

  One small overlay of Eclipse buttons (all named "ri_a3_*") used in two places:

    in game   (HUD "Save" button): type a name, press Save to store a named slot.
              Picking an existing slot and saving overwrites it after a confirmation.
    main menu (login screen "Saves" button): pick a slot or an automatic backup of
              the agent typed in the user name box, press Load; Delete moves a slot
              to trash/ after a confirmation. Hardcore agents have no slots.

  */

#ifndef _included_reimagined_slotpanel_h
#define _included_reimagined_slotpanel_h

// ingame: save mode for the running player. Otherwise menu mode for 'handle'.
// onLoad is called (menu mode) after a slot or backup was restored over the live
// save, with the handle: the caller starts the normal login for it.
void RiSlotPanelOpen ( bool ingame, const char *handle, void (*onLoad) ( const char *handle ) );
void RiSlotPanelClose ();
bool RiSlotPanelIsOpen ();

#endif
