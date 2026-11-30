/* MeleeVS, native build: shared state and the host answers.
 *
 * MeleeVS (a 2v2 tag mode, github.com/Joyastick/melee-pc-TagFighter) keeps its game logic in
 * meleevs/melee/mod/tag_assist.c, shared with its own PC port. That module asks its host for the
 * few things only a port knows; this file answers them for Melee Unlocked. Its edits to the game's
 * source are in sourceport/patches/meleevs-native.patch under #if MU_MELEEVS. */
#include <melee/gm/types.h>
#include <melee/mod/tag_assist.h>
#include "mu_meleevs_priv.h"

char* getenv(const char* name);
int mu_online_active(void);          /* shim/mu_online.c: a network match is running */
int mu_online_pending(void);         /* ... or being set up */
int mu_slippi_in_online_mode(void);  /* shim/mu_slippi_menu.c: in the online menus */
int mu_replay_abi_active(void);      /* shim/mu_replay_abi.c: a replay is playing */

int mu_meleevs_tag_bind_abi(int port); /* mu_online_abi.c */

/* The player's Tag Bind for this port (settings, Game tab). The host answers kTagBindOff in any
 * network match, so both machines simulate the same tag mask. */
int TagAssist_HostTagBind(u8 controller_slot)
{
    return mu_meleevs_tag_bind_abi(controller_slot);
}

/* First character of MELEE_MELEEVS_TAG (0 if unset), read once: the online hooks run in every match and must
 * cost a plain one nothing. shortcut: the Tag Battle menu entry and the Friends room replace this switch. */
int mu_meleevs_tag_env(void)
{
    static int first = -1;
    if (first < 0) {
        const char* v = getenv("MELEE_MELEEVS_TAG");
        first = v != NULL ? (unsigned char) v[0] : 0;
    }
    return first;
}


int mu_meleevs_offline(void)
{
    return !mu_online_active() && !mu_online_pending() && !mu_slippi_in_online_mode() &&
           !mu_replay_abi_active();
}
