# Route Tap (C3, MITM interception)

Software `Route_Tap` (`uplink/src/reimagined/taskmanager/routetap.cpp`; rules and state in
`reimagined/c3/taprules.cpp`, engine side in `reimagined/c3/tapgame.cpp`). Same one-line
window as IP Lookup: while connected, type the IP of a **bounce server of your current
route** (not your gateway, not the final target) and press go.

* Leaves a suspicious log ("Packet mirror enabled") on the tapped server.
* Every game day each tap may capture traffic (40/50/60 % by tier). The capture arrives
  as an email from "Route Tap":

| Version | Taps at once | Captures |
|---|---|---|
| V1 | 1 | intercepted emails |
| V2 | 2 | + logins of other systems (address goes to your links) |
| V3 | 3 | + file transfers and rival agent traffic (addresses go to your links) |

* Every day a tap may be **discovered** and removed (12/9/6 % by tier, +1 % per 5 days
  of age). If the install log is still on the server, the owner traces it to you and
  you get a fine (tier x 1000, a normal Pay Fine mission). If you deleted the log,
  you only get a "tap lost" mail.
* Taps persist in the save (extension chunk `C3.taps`); the daily sweep is a scheduler
  event (`OID_RI_TAPSWEEP`, C3 slot) that reschedules itself while taps exist.

Strings: `reimagined.c3.rtap_*`, `reimagined.c3.tap_*`. Mission hooks (capture a rival's
traffic, find a login) belong in `missiongenerator.cpp`, which this work does not touch.
