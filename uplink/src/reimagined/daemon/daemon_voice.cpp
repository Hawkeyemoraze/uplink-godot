// ReImagined: Script Daemon voice lines (C3-AI). See daemon_voice.h.
//
// Style: lower case, short, dry. It is a resident program with opinions, not a
// friend. It never tells the player anything the game has not already shown.

#include <stddef.h>

#include "reimagined/daemon/daemon_voice.h"

struct Pool { int event; DaemonVoiceLine line; };

#define K(id) "reimagined.c3ai.voice." id

static const Pool kLines [] = {

    { DVE_FIRST_RUN, { K("first.1"), "resident process online. i am your script daemon. i do what i am told, exactly, and nothing else. type help." } },

    { DVE_BOOT, { K("boot.1"), "gateway up. memory intact. i kept your scripts warm." } },
    { DVE_BOOT, { K("boot.2"), "back again. nothing moved while you were gone. probably." } },
    { DVE_BOOT, { K("boot.3"), "daemon resumed. awaiting orders." } },
    { DVE_BOOT, { K("boot.4"), "you are logged in. try not to get us seized today." } },

    { DVE_UPGRADE, { K("upgrade.1"), "new instruction set detected. i know more words now. type help." } },
    { DVE_UPGRADE, { K("upgrade.2"), "upgrade installed. i am the same, only more useful." } },

    { DVE_CONNECT, { K("connect.1"), "link established: {1}." } },
    { DVE_CONNECT, { K("connect.2"), "we are inside {1}. i will keep quiet." } },
    { DVE_CONNECT, { K("connect.3"), "{1}. every keystroke here is being written down somewhere." } },
    { DVE_CONNECT, { K("connect.4"), "handshake complete with {1}. your move." } },
    { DVE_CONNECT, { K("connect.5"), "{1} answers. remember the logs on the way out." } },

    { DVE_CONNECT_BANK, { K("bank.1"), "a bank. they trace quickly and they do not forgive." } },
    { DVE_CONNECT_BANK, { K("bank.2"), "{1}. money leaves a longer trail than data." } },
    { DVE_CONNECT_BANK, { K("bank.3"), "financial system. i would want a long route for this one. your call." } },

    { DVE_CONNECT_GOV, { K("gov.1"), "government system. people have vanished for less." } },
    { DVE_CONNECT_GOV, { K("gov.2"), "{1}. official records. official consequences." } },
    { DVE_CONNECT_GOV, { K("gov.3"), "this one belongs to the state. tread lightly." } },

    { DVE_CONNECT_UPLINK, { K("uplink.1"), "home ground. the corporation is always listening here." } },
    { DVE_CONNECT_UPLINK, { K("uplink.2"), "uplink systems. the only people who know what you are." } },

    { DVE_CONNECT_LAN, { K("lan.1"), "a local network. slower work. mind the sysadmin." } },
    { DVE_CONNECT_LAN, { K("lan.2"), "{1}: a lan behind this. somebody may be awake in there." } },

    { DVE_TRACE_UNWATCHED, { K("trace.1"), "something is following the connection back. you did not ask me to watch it." } },
    { DVE_TRACE_UNWATCHED, { K("trace.2"), "a trace has started. say 'monitor trace' if you want it called out." } },

    { DVE_MISSION_ACCEPTED, { K("mission.1"), "new contract on file. read it twice." } },
    { DVE_MISSION_ACCEPTED, { K("mission.2"), "work accepted. the employer will not care how, only when." } },
    { DVE_MISSION_ACCEPTED, { K("mission.3"), "contract logged. ask for a hint if you want one. i will not offer." } },

    { DVE_MISSION_DONE, { K("done.1"), "contract closed. one less thing in the queue." } },
    { DVE_MISSION_DONE, { K("done.2"), "job finished. clean, as far as i can tell." } },
    { DVE_MISSION_DONE, { K("done.3"), "that one is done. they will remember you, for better or worse." } },

    { DVE_PROMOTION, { K("promo.1"), "your rating changed: {1}. more doors. more attention." } },
    { DVE_PROMOTION, { K("promo.2"), "uplink now lists you as {1}. noted." } },

    { DVE_NEWS, { K("news.1"), "news wire: \"{1}\"" } },
    { DVE_NEWS, { K("news.2"), "from the wire: \"{1}\". draw your own conclusions." } },
    { DVE_NEWS, { K("news.3"), "headline: \"{1}\"" } },

    { DVE_EMAIL, { K("mail.1"), "mail in from {1}." } },
    { DVE_EMAIL, { K("mail.2"), "{1} has written to you." } },

    { DVE_MONEY_UP, { K("money.up.1"), "funds received. the balance looks healthier." } },
    { DVE_MONEY_UP, { K("money.up.2"), "credits in. spend them on hardware before somebody takes them back." } },

    { DVE_MONEY_DOWN, { K("money.down.1"), "a large sum just left your account. i assume that was you." } },
    { DVE_MONEY_DOWN, { K("money.down.2"), "balance down sharply. noted, not judged." } },

    { DVE_PLOT, { K("plot.1"), "something larger is moving out there. the traffic patterns have changed." } },
    { DVE_PLOT, { K("plot.2"), "i have seen chatter i do not like. keep reading your mail." } },
    { DVE_PLOT, { K("plot.3"), "the network feels different today. i cannot say why. i only run scripts." } },
    { DVE_PLOT, { K("plot.4"), "events are accelerating. choose your employers with care." } },

    { DVE_IDLE, { K("idle.1"), "idle. cycles are cheap. traces are not." } },
    { DVE_IDLE, { K("idle.2"), "still here. still obedient." } },
    { DVE_IDLE, { K("idle.3"), "i counted your memory banks again. nothing has changed." } },
    { DVE_IDLE, { K("idle.4"), "a reminder nobody asked for: delete the logs. always the logs." } },
    { DVE_IDLE, { K("idle.5"), "somewhere a sysadmin is asleep. i find that reassuring." } },
    { DVE_IDLE, { K("idle.6"), "i could do more if you told me to. i will not do it otherwise." } },
    { DVE_IDLE, { K("idle.7"), "the modem hums. i choose to take that as contentment." } },
    { DVE_IDLE, { K("idle.8"), "waiting. i am very good at waiting." } },

    { -1, { NULL, NULL } }
};

int DaemonVoiceCount ( int event )
{
    int n = 0;
    for ( int i = 0; kLines [i].event >= 0; ++i ) if ( kLines [i].event == event ) ++n;
    return n;
}

const DaemonVoiceLine *DaemonVoiceGet ( int event, int index )
{
    int n = 0;
    for ( int i = 0; kLines [i].event >= 0; ++i ) {
        if ( kLines [i].event != event ) continue;
        if ( n == index ) return &kLines [i].line;
        ++n;
    }
    return NULL;
}
