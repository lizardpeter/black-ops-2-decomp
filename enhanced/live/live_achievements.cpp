// enhanced/live/live_achievements.cpp: achievements without Xbox (P0111; Store MP 14034ED20, ZM 14034F4D0).
//
// The original looks the achievement up by name and hands it to XblAchievementsUpdateAchievementAsync (140830FA0) with
// the Xbox services context the sign-in made. Every other Xbox call of the game refuses a null context; this one
// doesn't look at it, and the library's settings don't exist without one either, so it faulted. The enhanced build never
// has an Xbox user or that context (B0179): there is no one to award an achievement to. The challenges the achievements
// stand for are in the player's stats, which don't depend on this.
#ifdef T6_STORE
extern void store_Live_GiveAchievement(const char *name);

void store_Live_GiveAchievement(const char *)
{
}
#endif
