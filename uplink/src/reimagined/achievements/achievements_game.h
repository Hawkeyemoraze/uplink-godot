// ReImagined (A10): engine side of achievements and lifetime stats.
#ifndef _included_achievements_game_h
#define _included_achievements_game_h

// Loads data/achievements/*.json once (first call). Safe to call often.
void RiAchievementsLoad ();

// Updates the derived lifetime stats (time played, best ratings, ...) and unlocks
// achievements that are now earned, mailing the player for each. Throttled to once
// per few seconds, so it can be called from anywhere cheap (HUD update).
// force: skip the throttle.
void RiAchievementsCheck ( bool force );

// Place counters ("counters" in data/achievements/*.json): bumped when the player connects to an
// address or logs in there. Cheap; no-ops for addresses without a rule.
void RiAchievementsOnConnect ( const char *ip );
void RiAchievementsOnLogin ( const char *ip, const char *user );

#endif
