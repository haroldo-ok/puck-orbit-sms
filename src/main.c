/* ---------------------------------------------------------------------------
 * PUCK ORBIT - an original first-person air-hockey game for the Sega Master
 * System, with optional SegaScope-compatible 3-D glasses support.
 *
 * Table space: X in [-1024,1024] (left/right), Z in [0,2048] (near->far).
 * 3-D mode: alternate left/right eye every frame (shutter at 0xFFF8, bit0=1
 * opens LEFT), sprites shifted by their depth's parallax, background shifted
 * per 24-line band with the line interrupt. HUD stays at screen depth.
 * ------------------------------------------------------------------------- */
#include "SMSlib.h"
#include "gfx.h"
#include "sound.h"

volatile __at (0xFFF8) unsigned char glasses_reg;

#define TW   1024
#define TL   2048
#define PR   64
#define MR   120
#define HIT  (PR + MR)
#define PUSH 212
#define GOAL_HW 330
#define VMAX 60
#define WIN_SCORE 7

enum { ST_TITLE, ST_VS, ST_PLAY, ST_GAMEOVER, ST_ENDING };
enum { PS_SERVE, PS_LIVE, PS_GOAL, PS_MATCHEND };

/* ---- globals (non-static so the test harness can see them) ---- */
unsigned char game_state, play_sub, opp_idx, score_p, score_o;
unsigned char glasses_mode;      /* 0 off, 1 on, 2 on (swapped eyes) */
unsigned char eye_left, menu_sel, paused, last_scorer;
unsigned int  frame_cnt, sub_timer, stuck_timer;
int puck_x, puck_z, puck_vx, puck_vz;
int pl_x, pl_z, pl_vx, pl_vz;
int op_x, op_z, op_vx, op_vz;
int ai_aim;
unsigned char hit_cd_p, hit_cd_o, hits, ai_retreat;
unsigned int opp_half_timer;
unsigned char pinned;
unsigned int keys, pressed;

/* line-interrupt band scroll */
volatile unsigned char band_i;
unsigned char band_scroll[10];
unsigned char lineint_on;

/* deferred VRAM work, done in VBlank */
unsigned char hud_dirty, por_expr, por_dirty;
const char *msg_text; unsigned char msg_dirty, msg_shown;

static const char * const opp_name[3] = { "DOZER", "VEGA", "MAGNAX" };
static const char * const opp_q1[3] = { "BEEP. I ONLY CLEAN TABLES.", "PROBABILITY OF YOUR", "NOTHING ESCAPES MY" };
static const char * const opp_q2[3] = { "...AND WIPE THEM WITH YOU.", "VICTORY: 0.0003 PERCENT.", "MAGNETIC GRIP!" };
static const char * const opp_score_msg[3] = { " DOZER SCORES ", " VEGA SCORES ", " MAGNAX SCORES " };
static const char * const opp_win_msg[3] = { " DOZER WINS ", " VEGA WINS ", " MAGNAX WINS " };
/* AI: speed, lag (defence smoothing shift), predict */
static const unsigned char ai_speed[3] = { 6, 11, 16 };
static const unsigned char ai_lag[3]   = { 4, 2, 1 };
static const unsigned char ai_pred[3]  = { 0, 1, 1 };
static const unsigned char ai_track[3] = { 4, 6, 7 };   /* how far (x/8) it follows the puck sideways */
static const unsigned char ai_nap[3]   = { 6, 2, 0 };   /* chance per frame (/256) of dozing off */
unsigned char ai_doze;

/* ------------------------------------------------------------------ */
static unsigned int rng = 0x1234;
static unsigned char rnd(void) { rng ^= rng << 7; rng ^= rng >> 9; rng ^= rng << 8; return (unsigned char)rng; }
static int iabs(int v) { return v < 0 ? -v : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int alen(int x, int z) { x = iabs(x); z = iabs(z); return x > z ? x + (z >> 1) : z + (x >> 1); }

void print_at(unsigned char x, unsigned char y, const char *s) {
  SMS_setNextTileatXY(x, y);
  while (*s) { SMS_setTile(FONT_BASE + (unsigned char)(*s) - 32); s++; }
}
static void print_num(unsigned char x, unsigned char y, unsigned char n) {
  SMS_setNextTileatXY(x, y);
  if (n >= 10) SMS_setTile(FONT_BASE + '0' - 32 + n / 10);
  SMS_setTile(FONT_BASE + '0' - 32 + n % 10);
}
static unsigned char slen(const char *s) { unsigned char n = 0; while (*s++) n++; return n; }
static void print_c(unsigned char y, const char *s) { print_at((32 - slen(s)) >> 1, y, s); }

static void set_opp_palette(void) {
  SMS_setBGPaletteColor(14, opp_pal[opp_idx * 2]);
  SMS_setBGPaletteColor(15, opp_pal[opp_idx * 2 + 1]);
}

/* ---- 3-D glasses / line interrupt ------------------------------- */
void line_isr(void) {
  band_i++;
  INLINE_SMS_setBGScrollX(band_scroll[band_i]);
}
static void lineint(unsigned char on) {
  if (on) { band_i = 0; SMS_setLineCounter(23); SMS_enableLineInterrupt(); }
  else { SMS_disableLineInterrupt(); SMS_setBGScrollX(0); }
  lineint_on = on;
}
/* choose the eye for the frame being built; signed parallax sign */
static signed char eye_sign(void) { return glasses_mode ? (eye_left ? 1 : -1) : 0; }
static void prep_bands(void) {
  unsigned char b; signed char s = eye_sign();
  for (b = 0; b < 9; b++) band_scroll[b] = (unsigned char)(s * band_d[b]);
  band_scroll[9] = band_scroll[8];
}
/* called right after VBlank: shutter + top band scroll */
static void vblank_3d(void) {
  if (!glasses_mode) return;
  glasses_reg = (eye_left ^ (glasses_mode == 2)) ? 1 : 0;
  if (lineint_on) { band_i = 0; SMS_setBGScrollX(band_scroll[0]); }
}

/* ---- screens ----------------------------------------------------- */
static void screen_begin(void) {
  lineint(0);
  SMS_waitForVBlank();
  SMS_displayOff();
  SMS_initSprites(); SMS_finalizeSprites(); SMS_copySpritestoSAT();
  msg_shown = 0; msg_dirty = 0; hud_dirty = 0; por_dirty = 0;
}
static void screen_end(void) {
  SMS_displayOn();
}
static void load_portrait_tiles(void) {
  SMS_loadTiles(por_tiles[opp_idx], SLOT_BASE, por_tiles_size[opp_idx]);
  set_opp_palette();
}

static void draw_title(void) {
  screen_begin();
  SMS_loadTileMap(0, 0, title_map, 768 * 2);
  SMS_loadTiles(logo_tiles, SLOT_BASE, LOGO_TILES_SIZE);
  SMS_setBGPaletteColor(14, opp_pal[0]);
  SMS_loadTileMapArea((32 - LOGO_W) >> 1, 3, logo_map, LOGO_W, 3);
  print_c(7, "AIR HOCKEY IN ZERO-G");
  print_at(9, 12, "START MATCH");
  print_at(9, 14, "3-D GLASSES:");
  print_c(18, "D-PAD  MOVE MALLET");
  print_c(19, "BUTTON 2  DASH");
  print_c(20, "FIRST TO 7 WINS");
  print_c(22, "HOMEBREW 2026");
  screen_end();
  game_state = ST_TITLE; menu_sel = 0;
  snd_music(MUS_TITLE);
}
static void title_menu_vram(void) {
  static const char * const gm[3] = { "OFF ", "ON  ", "SWAP" };
  print_at(7, 12, menu_sel == 0 ? ">" : " ");
  print_at(7, 14, menu_sel == 1 ? ">" : " ");
  print_at(22, 14, gm[glasses_mode]);
}

static void draw_vs(void) {
  screen_begin();
  SMS_loadTileMap(0, 0, title_map, 768 * 2);
  load_portrait_tiles();
  SMS_loadTileMapArea(13, 6, por_map[opp_idx], 6, 5);
  print_c(3, opp_idx == 0 ? "MATCH 1 OF 3" : (opp_idx == 1 ? "MATCH 2 OF 3" : "FINAL MATCH"));
  print_c(13, opp_name[opp_idx]);
  print_c(16, opp_q1[opp_idx]);
  print_c(17, opp_q2[opp_idx]);
  print_c(21, "PRESS 1 TO PLAY");
  screen_end();
  game_state = ST_VS; sub_timer = 0;
}

static void reset_positions(unsigned char serve_to_player) {
  pl_x = 0; pl_z = 260; op_x = 0; op_z = TL - 260;
  pl_vx = pl_vz = op_vx = op_vz = 0;
  puck_vx = puck_vz = 0;
  puck_x = (rnd() & 1) ? 120 : -120;
  puck_z = serve_to_player ? 640 : TL - 640;
  stuck_timer = 0; hit_cd_p = hit_cd_o = 0; opp_half_timer = 0; ai_retreat = 0; ai_doze = 0;
}

static void show_msg(const char *s) { msg_text = s; msg_dirty = 1; }
static void hide_msg(void) { msg_text = 0; msg_dirty = 1; }

static void draw_play(void) {
  screen_begin();
  SMS_loadTileMap(0, 0, play_map, 768 * 2);
  load_portrait_tiles();
  SMS_loadTileMapArea(13, 2, por_map[opp_idx], 6, 4);
  score_p = score_o = 0; hud_dirty = 1; por_expr = 0;
  reset_positions(1);
  game_state = ST_PLAY; play_sub = PS_SERVE; sub_timer = 0;
  show_msg(" GET READY ");
  screen_end();
  if (glasses_mode) { prep_bands(); lineint(1); }
  snd_music(MUS_PLAY);
}

static void draw_gameover(void) {
  screen_begin();
  SMS_loadTileMap(0, 0, title_map, 768 * 2);
  load_portrait_tiles();
  SMS_loadTileMapArea(13, 5, por_map[opp_idx] + 30, 6, 5);
  print_c(12, "GAME OVER");
  print_c(16, "1  REMATCH");
  print_c(18, "2  TITLE SCREEN");
  screen_end();
  game_state = ST_GAMEOVER;
  snd_music(MUS_LOSE);
}
static void draw_ending(void) {
  unsigned char i;
  screen_begin();
  SMS_loadTileMap(0, 0, title_map, 768 * 2);
  SMS_loadTiles(logo_tiles, SLOT_BASE, LOGO_TILES_SIZE);
  SMS_setBGPaletteColor(14, opp_pal[0]);
  SMS_loadTileMapArea((32 - LOGO_W) >> 1, 3, logo_map, LOGO_W, 3);
  print_c(9,  "CONGRATULATIONS!");
  print_c(12, "DOZER, VEGA AND MAGNAX");
  print_c(13, "HAVE BEEN DEFEATED.");
  print_c(16, "YOU ARE THE");
  print_c(17, "ORBIT CHAMPION!");
  print_c(21, "PRESS 1");
  for (i = 0; i < 1; i++) ;
  screen_end();
  game_state = ST_ENDING; sub_timer = 0;
  snd_music(MUS_WIN);
}

/* ---- physics ------------------------------------------------------ */
static void clamp_puck(void) {
  puck_x = clampi(puck_x, -(TW - PR), TW - PR);
  if (iabs(puck_x) >= GOAL_HW) puck_z = clampi(puck_z, PR, TL - PR);
}
static unsigned char collide(int *pmx, int *pmz, int mvx, int mvz, int zlo, int zhi) {
  int mx = *pmx, mz = *pmz;
  int dx = puck_x - mx, dz = puck_z - mz, len, s;
  long d2;
  if (dx > HIT || dx < -HIT || dz > HIT || dz < -HIT) return 0;
  d2 = (long)dx * dx + (long)dz * dz;
  if (d2 >= (long)HIT * HIT) return 0;
  len = alen(dx, dz);
  if (len < 8) { dx = 0; dz = (mz < TL / 2) ? 8 : -8; len = 8; }
  puck_x = mx + (int)((long)dx * PUSH / len);
  puck_z = mz + (int)((long)dz * PUSH / len);
  s = (alen(puck_vx, puck_vz) * 3) / 4 + alen(mvx, mvz) * 2 + 10;
  s = clampi(s, 18, VMAX);
  puck_vx = clampi((int)((long)dx * s / len) + mvx / 2, -VMAX, VMAX);
  puck_vz = clampi((int)((long)dz * s / len) + mvz / 2, -VMAX, VMAX);
  /* pinned against a wall: the wall wins, so back the mallet off instead */
  dx = puck_x; dz = puck_z;
  clamp_puck();
  if (dx != puck_x || dz != puck_z) {
    pinned++;
    dx = puck_x - mx; dz = puck_z - mz;
    len = alen(dx, dz); if (len < 8) { dx = 0; dz = (mz < TL / 2) ? 8 : -8; len = 8; }
    *pmx = clampi(puck_x - (int)((long)dx * (HIT + 24) / len), -(TW - MR), TW - MR);
    *pmz = clampi(puck_z - (int)((long)dz * (HIT + 24) / len), zlo, zhi);
  }
  return 1;
}

static void move_toward(int *x, int *z, int tx, int tz, int sp, int *vx, int *vz) {
  int dx = clampi(tx - *x, -sp, sp), dz = clampi(tz - *z, -sp, sp);
  *x += dx; *z += dz; *vx = dx; *vz = dz;
}

static void update_ai(void) {
  int tx, tz, sp = ai_speed[opp_idx];
  /* lazier robots sometimes zone out while the puck is on your side */
  if (ai_doze) { ai_doze--; op_vx = op_vz = 0; return; }
  if (puck_z < TL / 2 && rnd() < ai_nap[opp_idx]) ai_doze = 25 + (rnd() & 31);
  if (ai_retreat) {
    /* back off to the goal mouth and leave the puck alone */
    ai_retreat--;
    tx = (puck_x > 0) ? -300 : 300; tz = TL - MR;
    if (iabs(puck_x) < 400) tx = (puck_x > 0) ? -700 : 700;
  } else if (puck_z > TL / 2 + 40 && (puck_vz < 10 || puck_z > TL - 500)) {
    if (puck_z > TL - 330) {
      /* puck against the far wall: no room behind it, so swipe it
         sideways from the centre side - never press it into the wall */
      int side = (puck_x > 0) ? -1 : 1;
      if (iabs(puck_x) < 200) side = (op_x < puck_x) ? -1 : 1;
      if (side * (puck_x - op_x) > 140 && iabs(op_z - puck_z) < 120) {
        tx = puck_x + side * 40; tz = puck_z - 100; sp += sp >> 1;   /* strike out and toward the player */
      } else {
        tx = puck_x + side * 260; tz = puck_z - 60;                    /* line up beside it */
      }
    } else if (op_z > puck_z + 90) {
      /* attack: behind the puck, strike through it */
      tx = puck_x - (ai_aim >> 2); tz = puck_z;
      sp += sp >> 1;
    } else {
      tx = puck_x + ((op_x < puck_x) ? -230 : 230); tz = puck_z + 200;
    }
  } else {
    /* defend: shadow the puck in front of the goal */
    int px = puck_x;
    if (ai_pred[opp_idx] && puck_vz > 4) {
      int t = (TL - 200 - puck_z) / puck_vz;
      t = clampi(t, 0, 40);
      px = puck_x + puck_vx * t;
      while (px > TW - PR || px < -(TW - PR)) {
        if (px > TW - PR) px = 2 * (TW - PR) - px; else px = -2 * (TW - PR) - px;
      }
    }
    tx = op_x + (((px >> 3) * ai_track[opp_idx] - op_x) >> ai_lag[opp_idx]) * 2;
    tz = TL - 220;
  }
  tx = clampi(tx, -(TW - MR), TW - MR);
  tz = clampi(tz, TL / 2 + MR, TL - MR);
  move_toward(&op_x, &op_z, tx, tz, sp, &op_vx, &op_vz);
}

static void update_player(void) {
  int sp = (keys & PORT_A_KEY_2) ? 30 : 20;
  int nx = pl_x, nz = pl_z;
  if (keys & PORT_A_KEY_LEFT)  nx -= sp;
  if (keys & PORT_A_KEY_RIGHT) nx += sp;
  if (keys & PORT_A_KEY_UP)    nz += sp;
  if (keys & PORT_A_KEY_DOWN)  nz -= sp;
  nx = clampi(nx, -(TW - MR), TW - MR);
  nz = clampi(nz, MR, TL / 2 - MR);
  pl_vx = nx - pl_x; pl_vz = nz - pl_z; pl_x = nx; pl_z = nz;
}

static void goal(unsigned char player_scored) {
  snd_sfx(SFX_GOAL);
  last_scorer = player_scored;
  if (player_scored) { score_p++; por_expr = 2; show_msg("  YOU SCORE!  "); }
  else { score_o++; por_expr = 1; show_msg(opp_score_msg[opp_idx]); }
  por_dirty = 1; hud_dirty = 1;
  play_sub = PS_GOAL; sub_timer = 0;
  if (score_p >= WIN_SCORE || score_o >= WIN_SCORE) {
    play_sub = PS_MATCHEND;
    show_msg(score_p >= WIN_SCORE ? "   YOU WIN!   " : opp_win_msg[opp_idx]);
    snd_music(score_p >= WIN_SCORE ? MUS_WIN : MUS_LOSE);
  }
}

static void update_puck(void) {
  puck_x += puck_vx; puck_z += puck_vz;
  if ((frame_cnt & 7) == 0) { puck_vx -= puck_vx >> 5; puck_vz -= puck_vz >> 5; }
  if (puck_x > TW - PR) { puck_x = 2 * (TW - PR) - puck_x; puck_vx = -puck_vx; snd_sfx(SFX_WALL); }
  else if (puck_x < -(TW - PR)) { puck_x = -2 * (TW - PR) - puck_x; puck_vx = -puck_vx; snd_sfx(SFX_WALL); }
  if (puck_z < PR) {
    if (iabs(puck_x) < GOAL_HW) { if (puck_z < -40) { goal(0); return; } }
    else { puck_z = 2 * PR - puck_z; puck_vz = -puck_vz; snd_sfx(SFX_WALL); }
  } else if (puck_z > TL - PR) {
    if (iabs(puck_x) < GOAL_HW) { if (puck_z > TL + 40) { goal(1); return; } }
    else { puck_z = 2 * (TL - PR) - puck_z; puck_vz = -puck_vz; snd_sfx(SFX_WALL); }
  }
  if (hit_cd_p) hit_cd_p--;
  if (hit_cd_o) hit_cd_o--;
  if (collide(&pl_x, &pl_z, pl_vx, pl_vz, MR, TL / 2 - MR)) { if (!hit_cd_p) snd_sfx(SFX_HIT); hit_cd_p = 6; hits++; }
  if (collide(&op_x, &op_z, op_vx, op_vz, TL / 2 + MR, TL - MR)) {
    if (!hit_cd_o) { snd_sfx(SFX_HIT); ai_aim = (int)(rnd() & 0x3F) * 16 - 512; }
    hit_cd_o = 6; hits++;
  }
  /* keep in bounds after pushes (outside the goal mouths) */
  clamp_puck();
  /* the opponent may not hog the puck: after ~4 s on its side it backs off
     and the puck gets a nudge toward the player */
  if (puck_z > TL / 2) {
    if (++opp_half_timer > 180) {
      ai_retreat = 75; opp_half_timer = 0;
      if (alen(puck_vx, puck_vz) < 20) { puck_vz = -16; puck_vx = puck_x > 0 ? -6 : 6; }
    }
  } else opp_half_timer = 0;
  /* a puck sleeping on the player's side gets a gentle nudge too */
  if (alen(puck_vx, puck_vz) < 3) {
    if (++stuck_timer > 300) { puck_vz = (puck_z > TL / 2) ? -10 : 10; puck_vx = (rnd() & 7) - 4; stuck_timer = 0; }
  } else stuck_timer = 0;
}

/* ---- sprites -------------------------------------------------------- */
static void draw_obj(const unsigned char *blob, const unsigned int *ofs, unsigned char cls, int x, int z, signed char s) {
  unsigned char zi, n, y; int sx;
  const unsigned char *p;
  int zz = z >> 4;
  zi = (unsigned char)clampi(zz, 0, 128);
  y = ylut[zi];
  sx = 128 + (((x >> 2) * (int)wlut[zi]) >> 8) + s * dlut[zi];
  p = blob + ofs[cls];
  n = *p++;
  while (n--) {
    int px = sx + (signed char)p[0];
    int py = (int)y + (signed char)p[1];
    if (px >= 0 && px < 256 && py >= 0 && py < 192)
      SMS_addSprite((unsigned char)px, (unsigned char)py, p[2]);
    p += 3;
  }
}
static unsigned char zcls(const unsigned char *lut, int z) { return lut[(unsigned char)clampi(z >> 4, 0, 128)]; }

static void build_play_sprites(void) {
  signed char s = eye_sign();
  /* nearest first so it is drawn on top */
  unsigned char o[3], i, j, t; int zs[3];
  zs[0] = pl_z; zs[1] = puck_z; zs[2] = op_z; o[0] = 0; o[1] = 1; o[2] = 2;
  for (i = 0; i < 2; i++) for (j = 0; j < 2 - i; j++)
    if (zs[o[j]] > zs[o[j + 1]]) { t = o[j]; o[j] = o[j + 1]; o[j + 1] = t; }
  SMS_initSprites();
  for (i = 0; i < 3; i++) {
    if (o[i] == 0) draw_obj(spr_malp_data, spr_malp_ofs, zcls(mcls, pl_z), pl_x, pl_z, s);
    else if (o[i] == 1) { if (play_sub != PS_GOAL && play_sub != PS_MATCHEND) draw_obj(spr_puck_data, spr_puck_ofs, zcls(pcls, puck_z), puck_x, puck_z, s); }
    else draw_obj(spr_malo_data, spr_malo_ofs, zcls(mcls, op_z), op_x, op_z, s);
  }
  SMS_finalizeSprites();
}

/* ---- VBlank-side updates for the play screen ----------------------- */
static void play_vram(void) {
  if (hud_dirty) {
    print_at(1, 0, "YOU");  print_num(2, 1, score_p);
    print_at(31 - slen(opp_name[opp_idx]), 0, opp_name[opp_idx]);
    print_num(score_o >= 10 ? 28 : 29, 1, score_o);
    hud_dirty = 0;
  }
  if (por_dirty) { SMS_loadTileMapArea(13, 2, por_map[opp_idx] + por_expr * 30, 6, 4); por_dirty = 0; }
  if (msg_dirty) {
    SMS_loadTileMap(0, 13, play_map + 13 * 32, 64);
    if (msg_text) print_c(13, msg_text);
    msg_dirty = 0;
  }
}

/* ---- main ----------------------------------------------------------- */
void main(void) {
  SMS_setSpriteMode(SPRITEMODE_NORMAL);
  SMS_VDPturnOnFeature(VDPFEATURE_HIDEFIRSTCOL);
  SMS_VDPturnOnFeature(VDPFEATURE_LOCKHSCROLL);
  SMS_displayOff();
  SMS_loadBGPalette(bg_pal);
  SMS_loadSpritePalette(spr_pal);
  SMS_setBackdropColor(0);
  SMS_loadTiles(bg_tiles, 0, BG_TILES_SIZE);
  SMS_loadTiles(font_tiles, FONT_BASE, 64 * 32);
  SMS_loadTiles(spr_tiles, 256, SPR_TILES_SIZE);
  SMS_setLineInterruptHandler(line_isr);
  snd_init();
  glasses_mode = 0;
  draw_title();

  for (;;) {
    keys = SMS_getKeysStatus();
    pressed = SMS_getKeysPressed();
    frame_cnt++; rnd();
    if (glasses_mode) eye_left ^= 1;

    switch (game_state) {
    case ST_TITLE:
      if (pressed & (PORT_A_KEY_UP | PORT_A_KEY_DOWN)) { menu_sel ^= 1; snd_sfx(SFX_BLIP); }
      if (menu_sel == 1 && (pressed & (PORT_A_KEY_LEFT | PORT_A_KEY_RIGHT | PORT_A_KEY_1))) {
        if (pressed & PORT_A_KEY_LEFT) glasses_mode = glasses_mode ? glasses_mode - 1 : 2;
        else glasses_mode = glasses_mode == 2 ? 0 : glasses_mode + 1;
        snd_sfx(SFX_BLIP);
      } else if (menu_sel == 0 && (pressed & (PORT_A_KEY_1 | PORT_A_KEY_2))) {
        opp_idx = 0; snd_sfx(SFX_HIT); draw_vs(); continue;
      }
      SMS_initSprites(); SMS_finalizeSprites();
      SMS_waitForVBlank(); vblank_3d();
      SMS_copySpritestoSAT();
      title_menu_vram();
      break;

    case ST_VS:
      sub_timer++;
      if (sub_timer > 20 && (pressed & (PORT_A_KEY_1 | PORT_A_KEY_2))) { snd_sfx(SFX_HIT); draw_play(); continue; }
      SMS_waitForVBlank(); vblank_3d();
      break;

    case ST_PLAY:
      if (SMS_queryPauseRequested()) {
        SMS_resetPauseRequest(); paused ^= 1;
        if (paused) show_msg("    PAUSED    "); else show_msg(0);
        if (!paused && play_sub == PS_LIVE) hide_msg();
      }
      if (!paused) {
        update_player();
        update_ai();
        sub_timer++;
        if (play_sub == PS_SERVE) {
          if (sub_timer == 70) hide_msg();
          if (sub_timer >= 70) { play_sub = PS_LIVE; }
        } else if (play_sub == PS_LIVE) {
          update_puck();
        } else if (play_sub == PS_GOAL) {
          if (sub_timer >= 100) {
            reset_positions(!last_scorer);
            por_expr = 0; por_dirty = 1;
            show_msg("    SERVE     ");
            play_sub = PS_SERVE; sub_timer = 30;
          }
        } else if (play_sub == PS_MATCHEND) {
          if (sub_timer >= 200) {
            if (score_p >= WIN_SCORE) {
              if (opp_idx < 2) { opp_idx++; draw_vs(); } else draw_ending();
            } else draw_gameover();
            continue;
          }
        }
      }
      if (glasses_mode) prep_bands();
      build_play_sprites();
      SMS_waitForVBlank(); vblank_3d();
      SMS_copySpritestoSAT();
      play_vram();
      if ((frame_cnt & 15) == 0) {   /* twinkle the stars */
        unsigned char b = (frame_cnt & 16) ? 1 : 0;
        SMS_setBGPaletteColor(2, b ? bg_pal[3] : bg_pal[2]);
        SMS_setBGPaletteColor(3, b ? bg_pal[2] : bg_pal[3]);
      }
      break;

    case ST_GAMEOVER:
      if (pressed & PORT_A_KEY_1) { draw_vs(); continue; }
      if (pressed & PORT_A_KEY_2) { draw_title(); continue; }
      SMS_waitForVBlank(); vblank_3d();
      break;

    case ST_ENDING:
      sub_timer++;
      if (sub_timer > 60 && (pressed & PORT_A_KEY_1)) { draw_title(); continue; }
      SMS_waitForVBlank(); vblank_3d();
      break;
    }
    snd_frame();
  }
}

SMS_EMBED_SEGA_ROM_HEADER(9999, 0);
SMS_EMBED_SDSC_HEADER_AUTO_DATE(1, 0, "Claude", "Puck Orbit",
  "Original first-person air hockey with 3-D glasses support. Built with devkitSMS.");
