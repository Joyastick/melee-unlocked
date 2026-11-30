/* MeleeVS online solo vs solo Tag: the lock-in exchange, shared by the host and the game.
 *
 * Each human brings one CPU assist, so a match needs both players' assist fighter, costume and
 * Tag Bind on both machines before frame 0. The game hands its own pick to the host at lock-in
 * (MU_MELEEVS_OP_SET); the host sends it to the peer as one netplay message (NP_MSG_MU_MELEEVS) and
 * answers the game's READ with both sides once the peer's has arrived. Private game/host ABI, never
 * a YouGame bridge key. A build without MeleeVS logs the message as unknown and plays on; matches
 * are kept apart by the MeleeVS pool tag, not by a capability bit (the fourth capability byte is full). */
#ifndef MU_MELEEVS_WIRE_H
#define MU_MELEEVS_WIRE_H

#define MU_MELEEVS_COMMAND 0xE0 /* free: 0xD0-D8 Slippi, D9-DF private, E1-E2 Slippi, E3-E7 Slippi/YouGame, E8-EF taken */
#define MU_MELEEVS_VERSION 1

/* {op, ckind, color}: this player's assist. 1 byte back: 1 sent, 0 not now (not connected). */
#define MU_MELEEVS_OP_SET 1
/* {op}: both sides, MU_MELEEVS_READ_REPLY bytes back:
 *   {version, ready, ckind0, color0, bind0, ckind1, color1, bind1}
 * Side 0 and 1 are netplay ports 0 and 1 (a solo vs solo match). ready is 1 once both are known;
 * until then everything else is 0. The binds are those the players set for their own port; the host
 * keeps them to answer MuHostApi.meleevs_tag_bind so both machines simulate the same tag mask. */
#define MU_MELEEVS_OP_READ 2
#define MU_MELEEVS_READ_REPLY 8
/* {op}: forget this player's pick, the peer's and the agreed binds (the match is over). */
#define MU_MELEEVS_OP_CLEAR 3

/* Netplay message body after the message id: 'M' 'V' 'T', version, sender port, ckind, color, bind. */
#define MU_MELEEVS_MSG_SIZE 8

#endif
