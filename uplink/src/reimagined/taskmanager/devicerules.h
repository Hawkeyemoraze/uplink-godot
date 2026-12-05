// ReImagined (C3): rules for the Device Tracker tool. Pure functions, unit tested.
//
//   Device Tracker V1   shows the cell (city) a person's phone last used
//   Device Tracker V2   also shows the time it was last seen
//
// It only works while the player is connected to the Meridian Telecom Call Records
// system (telecom.json), which holds the "Last cell" / "Last seen" of every person.
// People in jail or dead have no live device: it shows as offline.

#ifndef _included_devicerules_h
#define _included_devicerules_h

#define RI_DEVICE_SERVER    "Meridian Telecom Call Records"

#define RI_TRACK_OK         0
#define RI_TRACK_OFFLINE    1       // dead or in jail
#define RI_TRACK_NODATA     2       // no cell data in the record

// Fills text (always terminated) and returns RI_TRACK_*. personstatus is PERSON_STATUS_*
// (0 none, 1 jail, 2 dead); cell / lastseen come from the call record and may be NULL.
// text is "<cell>" for V1 and "<cell>, <time>" for V2 (time = lastseen before the first comma).
int RiDeviceTrackText ( int personstatus, float version, const char *cell, const char *lastseen,
                        char *text, int textsize );

#endif
