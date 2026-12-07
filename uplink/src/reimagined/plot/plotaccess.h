// ReImagined (phase 6): the plot interpreter and the bot read and write PlotGenerator's protected
// state through this friend (declared in world/generator/plotgenerator.h). Nothing else should.

#ifndef _included_ri_plotaccess_h
#define _included_ri_plotaccess_h

#include "world/generator/plotgenerator.h"

struct RiPlotAccess
{
    static int   &Act        ( PlotGenerator &p ) { return p.act; }
    static int   &Scene      ( PlotGenerator &p ) { return p.scene; }
    static RiString &Act1Scene3Agent ( PlotGenerator &p ) { return p.act1scene3agent; }
    static RiString &Act1Scene4Agent ( PlotGenerator &p ) { return p.act1scene4agent; }
    static RiString &Act2Scene1Agent ( PlotGenerator &p ) { return p.act2scene1agent; }
    static RiString &SaveItForTheJuryGuy ( PlotGenerator &p ) { return p.saveitforthejury_guytobeframed; }
    static RiString &SaveItForTheJuryBank ( PlotGenerator &p ) { return p.saveitforthejury_targetbankip; }
    static RiString &TracerLastKnownIp ( PlotGenerator &p ) { return p.tracer_lastknownip; }
    static bool  &PlayerVisitsPlotSites ( PlotGenerator &p ) { return p.playervisitsplotsites; }
    static bool  &PlayerCancelsMail ( PlotGenerator &p ) { return p.playercancelsmail; }
    static int   &PlayerLoyalty ( PlotGenerator &p ) { return p.playerloyalty; }
    static bool  &CompletedTracer ( PlotGenerator &p ) { return p.completed_tracer; }
    static bool  &CompletedTakeMeToYourLeader ( PlotGenerator &p ) { return p.completed_takemetoyourleader; }
    static bool  &CompletedArcInfiltration ( PlotGenerator &p ) { return p.completed_arcinfiltration; }
    static bool  &CompletedDarwin ( PlotGenerator &p ) { return p.completed_darwin; }
    static bool  &CompletedSaveItForTheJury ( PlotGenerator &p ) { return p.completed_saveitforthejury; }
    static bool  &CompletedShinyHammer ( PlotGenerator &p ) { return p.completed_shinyhammer; }
    static int   &NumUsesRevelation ( PlotGenerator &p ) { return p.numuses_revelation; }
    static float &VersionRevelation ( PlotGenerator &p ) { return p.version_revelation; }
    static float &VersionFaith ( PlotGenerator &p ) { return p.version_faith; }


    // Special-mission generators and helpers the interpreter may call by name.
    static Mission *GenerateMission ( PlotGenerator &p, int id );
    static bool IncompatibleSaveGameAssert ( bool condition, const char *file, int line );
    static bool RemoveSpecialMission ( PlotGenerator &p, int id ) { return p.RemoveSpecialMission ( id ); }

    // Acts 5 and 6 (plotops_act56.cpp).
    static void PlayerFailsSpecialMission ( PlotGenerator &p, int id ) { p.PlayerFailsSpecialMission ( id ); }
    static void PlayerCompletesSpecialMission ( PlotGenerator &p, int id ) { p.PlayerCompletesSpecialMission ( id ); }
    static void RunAct5Scene6 ( PlotGenerator &p ) { p.Run_Act5Scene6 (); }

    // Replies to the player's mail to ARC / Arunmor (plotops_replies.cpp).
    static bool IsMissionComplete ( PlotGenerator &p, int id );
};

#endif
