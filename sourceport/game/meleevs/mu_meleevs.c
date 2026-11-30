/* MeleeVS, native build: the host side of the Tag Battle module.
 *
 * MeleeVS (a 2v2 tag mode, github.com/Joyastick/melee-pc-TagFighter) keeps its game logic in
 * meleevs/melee/mod/tag_assist.c, shared with its own PC port. That module asks its host for the
 * few things only a port knows; this file answers them for Melee Unlocked. Its edits to the game's
 * source are in sourceport/patches/meleevs-native.patch under #if MU_MELEEVS. */
#include <melee/gm/types.h>
#include <melee/mod/tag_assist.h>

char* getenv(const char* name);
int mu_online_active(void);          /* shim/mu_online.c: a network match is running */
int mu_online_pending(void);         /* ... or being set up */
int mu_slippi_in_online_mode(void);  /* shim/mu_slippi_menu.c: in the online menus */
int mu_replay_abi_active(void);      /* shim/mu_replay_abi.c: a replay is playing */

/* shortcut: no Melee Unlocked setting for the extra Tag Bind yet, so every port tags with D-Pad Down
 * only. Wire this to a port-settings.ini value (F1 > Mods), pinned per port for online sessions,
 * once Tag Battle has a real menu entry here. */
int TagAssist_HostTagBind(u8 controller_slot)
{
    (void) controller_slot;
    return kTagBindOff;
}

/* Tag Battle changes the simulation and MU's online setup does not carry it yet, so it stays off in
 * a network session (both sides then play plain Melee, whatever build each runs) and in a replay. */
static int offline(void)
{
    return !mu_online_active() && !mu_online_pending() && !mu_slippi_in_online_mode() &&
           !mu_replay_abi_active();
}

/* shortcut: MELEE_MELEEVS_TAG=1 makes VS Mode's character select Tag Battle's, in place of the PC
 * port's MELEE VS menu entry; port that menu (mn/mnmain.c) to replace this switch. */
static int wanted(void)
{
    const char* v = getenv("MELEE_MELEEVS_TAG");
    return v != NULL && v[0] == '1' && offline();
}

/* onEnterCss (gm/gmvsmode.c): the first VS CSS turns Tag Battle on, which opens the preset 2v2
 * with MeleeVS's rules; a CSS back from a match keeps the players' own choices. */
void mu_meleevs_enter_css(void)
{
    if (!wanted()) {
        TagAssist_LeaveTagBattle();
    } else if (!TagAssist_IsTagBattleOn()) {
        TagAssist_EnterForcedOn();
        TagAssist_ApplyDefaultRules();
    }
}

/* onExitCss: backing out to the menus ends Tag Battle, so no other mode's CSS or match sees it. */
void mu_meleevs_exit_css(int back_to_menu)
{
    if (back_to_menu) {
        TagAssist_LeaveTagBattle();
    }
}

/* onEnterVs, after the match's start data is final: the last offline check, then the teams exactly
 * as the match starts them (an empty port goes to Green, which tag_assist.c never pairs). */
void mu_meleevs_enter_vs(StartMeleeData* start)
{
    int i;
    if (!offline() || !start->rules.is_teams) {
        TagAssist_LeaveTagBattle();
        return;
    }
    if (!TagAssist_IsTagBattleOn()) {
        return;
    }
    for (i = 0; i < 4; i++) {
        TagAssist_CssSyncPortTeam(i, start->players[i].slot_type == Gm_PKind_NA ? 2 : start->players[i].team);
    }
}
