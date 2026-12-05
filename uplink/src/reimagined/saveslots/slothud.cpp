// ReImagined: A3 in-game "Save" toolbar button (opens the save slot panel).

#include "stdafx.h"

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"

#include "reimagined/core/hudbuttons.h"
#include "reimagined/localization/localization.h"
#include "reimagined/saveslots/profile.h"
#include "reimagined/saveslots/slotpanel.h"

static void SaveButtonClick ( Button * )
{
    if ( RiSlotPanelIsOpen () ) { RiSlotPanelClose (); return; }
    RiSlotPanelOpen ( true, game->GetWorld ()->GetPlayer ()->handle, NULL );
}

// Hardcore agents have no slots, so they get no button.
static bool SaveButtonVisible () { return !RiProfileIsHardcore (); }

static const RiHudButton kSaveButton = {
    "ri_a3_save_hud", "Save", "Save the game to a named slot",
    NULL, NULL, NULL,
    0, SaveButtonClick, SaveButtonVisible, 10
};
RI_REGISTER_HUD_BUTTON ( kSaveButton );
