/* MeleeVS, native build: the host side of the Tag Battle module.
 *
 * MeleeVS (a 2v2 tag mode, github.com/Joyastick/melee-pc-TagFighter) keeps its game logic in
 * meleevs/melee/mod/tag_assist.c, shared with its own PC port. That module asks its host for the
 * few things only a port knows; this file answers them for Melee Unlocked. Its edits to the game's
 * source are in sourceport/patches/meleevs-native.patch under #if MU_MELEEVS. */
#include <stdio.h>
#include <melee/gm/types.h>
#include <melee/mod/tag_assist.h>

char* getenv(const char* name);
int sscanf(const char* s, const char* fmt, ...);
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

/* Tag Battle changes the simulation and MU's online setup does not carry it yet, so it stays off in
 * a network session (both sides then play plain Melee, whatever build each runs) and in a replay. */
static int s_online; /* an online Tag match is set up (mu_meleevs_online_start) */
static int s_host_dirty; /* the host holds a pick or pinned binds of ours: tell it to forget them at match end */
static int s_menu_pick; /* the VS Mode menu's MeleeVS row chose this Melee VS (mu_meleevs_menu_pick) */

/* First character of MELEE_MELEEVS_TAG (0 if unset), read once: the online hooks run in every match and must
 * cost a plain one nothing. shortcut: the Tag Battle menu entry and the Friends room replace this switch. */
static int tag_env(void)
{
    static int first = -1;
    if (first < 0) {
        const char* v = getenv("MELEE_MELEEVS_TAG");
        first = v != NULL ? (unsigned char) v[0] : 0;
    }
    return first;
}

static int offline(void)
{
    return !mu_online_active() && !mu_online_pending() && !mu_slippi_in_online_mode() &&
           !mu_replay_abi_active();
}

/* shortcut: MELEE_MELEEVS_TAG=1 makes VS Mode's character select Tag Battle's, in place of the PC
 * port's MELEE VS menu entry; port that menu (mn/mnmain.c) to replace this switch. */
static int wanted(void)
{
    return (s_menu_pick || tag_env() == '1') && offline();
}

/* The VS Mode menu's MeleeVS row: this Melee VS is Tag Battle (mnmain.c). Backing out to the menus clears it. */
void mu_meleevs_menu_pick(void)
{
    s_menu_pick = 1;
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
        s_menu_pick = 0;
        TagAssist_LeaveTagBattle();
    }
}

/* onEnterVs, after the match's start data is final: the last offline check, then the teams exactly
 * as the match starts them (an empty port goes to Green, which tag_assist.c never pairs). */
void mu_meleevs_enter_vs(StartMeleeData* start)
{
    int i;
    if (s_online) {
        return;
    }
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

/* Online solo vs solo Tag: each human brings one CPU assist. Both machines hold the same two picks
 * (the host's lock-in exchange, mu_meleevs_wire.h), so the start data they derive
 * matches without sending the whole struct. */
#include <melee/mn/types.h>
#include "mu_meleevs.h"

static struct { int set, ckind, color; } s_assist[2];

void mu_meleevs_online_set_assist(int side, int ckind, int color)
{
    if (side < 0 || side > 1) {
        return;
    }
    s_assist[side].set = 1;
    s_assist[side].ckind = ckind;
    s_assist[side].color = color;
}

#include <mu_meleevs_wire.h>
int mu_slippi_command(u8 command, const u8* payload, unsigned int size, u8* response, unsigned int capacity,
                      unsigned int* got);


void mu_meleevs_online_clear(void)
{
    u8 op = MU_MELEEVS_OP_CLEAR;
    int dirty = s_host_dirty;
    s_assist[0].set = s_assist[1].set = 0;
    s_host_dirty = 0;
    if (dirty) {
        mu_slippi_command(MU_MELEEVS_COMMAND, &op, 1, NULL, 0, NULL); /* the host forgets both picks and the binds */
    }
    if (s_online) {
        s_online = 0;
        TagAssist_LeaveTagBattle();
    }
}

/* Character select lock-in (mu_slippi_set_selections): tell the host this player's assist, which sends it to the
 * peer. shortcut: the pick comes from MELEE_MELEEVS_ASSIST="<kind>:<color>" until the online select has an assist
 * picker; without it no pick is sent and the match is plain 1v1. */
void mu_meleevs_online_lock_in(void)
{
    const char* v;
    int kind, color;
    u8 msg[3], ok = 0; /* the reply is ignored: a pick the host could not send yet is sent again by the next call */
    unsigned int got = 0;
    if (tag_env() == 0) {
        return; /* not a MeleeVS run: nothing below is touched */
    }
    v = getenv("MELEE_MELEEVS_ASSIST");
    if (v == NULL || sscanf(v, "%d:%d", &kind, &color) != 2) {
        return;
    }
    msg[0] = MU_MELEEVS_OP_SET;
    msg[1] = (u8) kind;
    msg[2] = (u8) color;
    s_host_dirty = 1;
    mu_slippi_command(MU_MELEEVS_COMMAND, msg, sizeof msg, &ok, 1, &got); /* the host sends it once per pick */
}

/* Both players' picks, once the peer's has arrived (the host answers ready). Idempotent. */
static void host_assists(void)
{
    u8 op = MU_MELEEVS_OP_READ, r[MU_MELEEVS_READ_REPLY];
    unsigned int got = 0;
    if (s_assist[0].set) {
        return;
    }
    s_host_dirty = 1; /* a READ pins the binds in the host */
    if (mu_slippi_command(MU_MELEEVS_COMMAND, &op, 1, r, sizeof r, &got) != 0 ||
        got != MU_MELEEVS_READ_REPLY || r[0] != MU_MELEEVS_VERSION || r[1] != 1) {
        return;
    }
    mu_meleevs_online_set_assist(0, r[2], r[3]);
    mu_meleevs_online_set_assist(1, r[5], r[6]);
}

int mu_meleevs_online_assist(int slot, int* ckind, int* color)
{
    if (!s_online || slot < 2 || slot > 3) {
        return 0;
    }
    *ckind = s_assist[slot - 2].ckind;
    *color = s_assist[slot - 2].color;
    return 1;
}

int mu_meleevs_online_start(StartMeleeData* start)
{
    int side;
    if (tag_env() == 0) { /* shortcut: the online menu row replaces this switch */
        return 0;
    }
    host_assists();
    if (!s_assist[0].set || !s_assist[1].set || start->players[0].slot_type != Gm_PKind_Human ||
        start->players[1].slot_type != Gm_PKind_Human) {
        return 0;
    }
    start->rules.is_teams = 1;
    for (side = 0; side < 2; side++) {
        PlayerInitData* human = &start->players[side];
        PlayerInitData* cpu = &start->players[2 + side];
        *cpu = *human;
        cpu->slot_type = Gm_PKind_Cpu;
        cpu->slot = (u8) (2 + side);
        cpu->ckind = (s8) s_assist[side].ckind;
        cpu->color = (u8) s_assist[side].color;
        cpu->cpu_kind = 4;
        cpu->cpu_level = 9;
        cpu->nametag = 0;
        human->team = (u8) side;
        cpu->team = (u8) side;
    }
    if (!s_online) {
        s_online = 1;
        TagAssist_EnterForcedOn();
    }
    for (side = 0; side < 4; side++) {
        TagAssist_CssSyncPortTeam(side, (unsigned char) start->players[side].team);
    }
    return 1;
}

/* Squad's replay marker (op 8, any nonzero value): the host then neither saves nor spectates this
 * match, since a recording holds the 1v1 start data and not the assists or the tag swaps. The host
 * clears it when the recording starts; Squad announces every other match itself. */
#if MU_SQUAD
#include <mu_squad_wire.h>
int mu_slippi_command(u8 command, const u8* payload, unsigned int size, u8* response, unsigned int capacity,
                      unsigned int* got);
#endif
void mu_meleevs_online_announce_replay(void)
{
#if MU_SQUAD
    u8 marker[2];
    if (!s_online) {
        return; /* leave a Squad match's own marker alone */
    }
    marker[0] = MU_SQUAD_OP_REPLAY_MATCH;
    marker[1] = 1;
    mu_slippi_command(MU_SQUAD_COMMAND, marker, sizeof marker, NULL, 0, NULL);
#endif
}
