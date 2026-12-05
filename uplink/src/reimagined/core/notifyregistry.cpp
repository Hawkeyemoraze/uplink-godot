// ReImagined: notification-type registry. See notifyregistry.h.

#include <stddef.h>

#include <vector>

#include "reimagined/core/notifyregistry.h"
#include "reimagined/core/ids.h"

static std::vector<RiNotifyType> &Types ()
{
    static std::vector<RiNotifyType> list;
    return list;
}

static bool g_ensure = true;

bool RiRegisterNotification ( int type, const char *name, RiNotifyRunFn run, int recurMinutes )
{

    if ( !run || !name || !name [0] ) {
        RiRegistryReportProblem ( "notifications", "type %d needs a name and a run function", type );
        return false;
    }
    if ( RiSlotForId ( RI_ID_NOTIFYTYPE, type ) < 0 ) {
        RiRegistryReportProblem ( "notifications", "type %d ('%s') is outside every reserved range", type, name );
        return false;
    }
    if ( RiFindNotification ( type ) ) {
        RiRegistryReportProblem ( "notifications", "type %d ('%s') registered twice, second registration ignored", type, name );
        return false;
    }
    if ( recurMinutes < 0 ) recurMinutes = 0;

    RiNotifyType info = { type, name, run, recurMinutes };
    Types ().push_back ( info );
    g_ensure = true;
    return true;

}

const RiNotifyType *RiFindNotification ( int type )
{
    std::vector<RiNotifyType> &list = Types ();
    for ( size_t i = 0; i < list.size (); ++i )
        if ( list [i].type == type ) return &list [i];
    return NULL;
}

int RiNotificationCount ()
{
    return (int) Types ().size ();
}

const RiNotifyType *RiGetNotification ( int index )
{
    if ( index < 0 || index >= RiNotificationCount () ) return NULL;
    return &Types () [index];
}

void RiNotifyRequestEnsure ()
{
    g_ensure = true;
}

bool RiNotifyTakeEnsureRequest ()
{
    bool was = g_ensure;
    g_ensure = false;
    return was;
}
