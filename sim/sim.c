void snd_music(unsigned char a){} void snd_sfx(unsigned char a){} void snd_init(void){} void snd_frame(void){}
#include <stdio.h>
#include <stdlib.h>
#define main game_main
#include "../src/main.c"
#undef main
/* human-ish bot: reacts every few frames, aims at goal with error */
static int bot_aim, bot_delay = 4;
static unsigned int bot_keys;
static unsigned int bot(void) {
  static int t; int tx, tz;
  if (++t % bot_delay) return bot_keys;
  if (puck_z < TL/2 && puck_z > pl_z - 40) {
    /* get behind the puck relative to a goal target, then drive through */
    int gx = bot_aim, gz = TL;
    int dx = puck_x - gx, dz = puck_z - gz, l = alen(dx, dz);
    int bx = puck_x + dx * 200 / l, bz = puck_z + dz * 200 / l;
    if (alen(pl_x - bx, pl_z - bz) < 80 || pl_z < puck_z - 150) { tx = puck_x - dx * 60 / l; tz = puck_z - dz*60/l; }
    else { tx = bx; tz = bz; }
  } else { tx = puck_x / 2; tz = 300; bot_aim = (rand() % 440) - 220; }
  bot_keys = 0;
  if (tx < pl_x - 15) bot_keys |= PORT_A_KEY_LEFT; else if (tx > pl_x + 15) bot_keys |= PORT_A_KEY_RIGHT;
  if (tz < pl_z - 15) bot_keys |= PORT_A_KEY_DOWN; else if (tz > pl_z + 15) bot_keys |= PORT_A_KEY_UP;
  if (alen(puck_x - pl_x, puck_z - pl_z) < 400) bot_keys |= PORT_A_KEY_2;
  return bot_keys;
}
int main(int argc, char **argv) {
  int o, frames = 60 * 60 * 20;   /* 20 minutes per opponent */
  bot_delay = argc > 1 ? atoi(argv[1]) : 4;
  for (o = 0; o < 3; o++) {
    int gp = 0, go = 0, f;
    srand(1); opp_idx = o; reset_positions(1); play_sub = PS_LIVE;
    for (f = 0; f < frames; f++) {
      frame_cnt++; rnd();
      keys = bot();
      update_player(); update_ai();
      if (play_sub == PS_LIVE) update_puck();
      if (play_sub == PS_GOAL || play_sub == PS_MATCHEND) {
        if (last_scorer) gp++; else go++;
        score_p = score_o = 0; reset_positions(!last_scorer); play_sub = PS_LIVE;
      }
    }
    printf("%-7s player %3d  opp %3d\n", opp_name[o], gp, go);
  }
}
