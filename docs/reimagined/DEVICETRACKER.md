# Device Tracker (C3, first tool)

Software `Device_Tracker` (`uplink/src/reimagined/taskmanager/devicetracker.cpp`, rules in
`devicerules.cpp`), same one-line window as IP Lookup. Type a person's name and press go.

It only works while the player is **connected to Meridian Telecom Call Records**
(`telecom.json`, the system the player must break into first); otherwise it says
"No carrier link". It reads that person's `Last cell` and `Last seen` fields.

| Version | Shows |
|---|---|
| V1 | the city of the last cell |
| V2 | city and the time last seen |

Dead or jailed people show "Device offline". Strings: `reimagined.c3.track_*`.
One-shot tool for the Task Manager (one copy at a time).

Not done yet (later C3 work): social engineering, MITM. Mission hooks (find a person's
city) belong in `missiongenerator.cpp`, which this work does not touch.
