/* PUCK ORBIT - tiny PSG driver: 2-channel music + SFX on channels 2/3. Original tunes. */
#include "sound.h"
#include "gfx.h"

__sfr __at 0x7F psg_port;

#define R 0      /* rest */
#define H 1      /* hold previous note */
/* notes are MIDI numbers (36..96) */

/* Title theme: E minor, 32 steps */
static const unsigned char title_mel[] = {
  76,79,83,79, 81,79,76,74, 76,H,71,H, 74,76,H,R,
  72,76,79,76, 74,78,81,78, 83,81,79,78, 76,H,H,R,
  76,79,83,86, 84,H,83,81, 79,H,81,83, 76,H,71,R,
  72,H,74,H,   76,79,78,74, 76,H,H,H,   R,R,R,R };
static const unsigned char title_bas[] = {
  52,R,52,R, 52,R,55,R, 47,R,47,R, 50,R,50,R,
  48,R,48,R, 50,R,50,R, 47,R,47,R, 52,R,52,R,
  52,R,52,R, 48,R,48,R, 55,R,50,R, 47,R,47,R,
  45,R,45,R, 47,R,47,R, 52,R,52,R, 52,R,47,R };
/* In-game: low pulsing bass only */
static const unsigned char play_mel[] = { R,R,R,R, R,R,R,R, R,R,R,R, R,R,R,R };
static const unsigned char play_bas[] = {
  40,R,40,52, R,40,R,R, 43,R,43,55, R,45,R,R };
static const unsigned char win_mel[] = { 76,79,83,88, H,H,H,H, 86,88,H,H, H,H,R,R };
static const unsigned char win_bas[] = { 52,R,55,R, 59,R,R,R, 50,52,R,R, R,R,R,R };
static const unsigned char lose_mel[] = { 71,H,69,H, 67,H,64,H, 63,H,H,H, H,H,R,R };
static const unsigned char lose_bas[] = { 47,R,R,R, 45,R,R,R, 40,R,R,R, R,R,R,R };

typedef struct { const unsigned char *mel, *bas; unsigned char len, step, loop, mvol, bvol; } song_t;
static const song_t songs[] = {
  { title_mel, title_bas, 64, 9, 1, 2, 4 },
  { play_mel,  play_bas,  16, 9, 1, 15, 7 },
  { win_mel,   win_bas,   16, 8, 0, 2, 4 },
  { lose_mel,  lose_bas,  16, 10, 0, 2, 4 },
};

static const song_t *cur;
static unsigned char pos, tick, playing;
static unsigned char env[2], base_att[2];

/* sfx state */
static unsigned int sfx_per; static signed char sfx_dp; static unsigned char sfx_att, sfx_dec, sfx_t;
static unsigned char noise_att, noise_t;

static void tone(unsigned char ch, unsigned int n) {
  psg_port = 0x80 | (ch << 5) | (n & 0x0F);
  psg_port = (n >> 4) & 0x3F;
}
static void vol(unsigned char ch, unsigned char att) {
  psg_port = 0x90 | (ch << 5) | (att > 15 ? 15 : att);
}

void snd_init(void) {
  unsigned char c;
  for (c = 0; c < 4; c++) vol(c, 15);
  playing = 0; sfx_t = 0; noise_t = 0;
}

void snd_music(unsigned char id) {
  cur = &songs[id]; pos = 0; tick = 0; playing = 1;
  base_att[0] = cur->mvol; base_att[1] = cur->bvol;
  env[0] = env[1] = 15; vol(0, 15); vol(1, 15);
}
void snd_stop(void) { playing = 0; vol(0, 15); vol(1, 15); }
unsigned char snd_busy(void) { return playing; }

static void note_on(unsigned char ch, unsigned char n) {
  if (n == R) { env[ch] = 15; }
  else if (n != H) { tone(ch, note_tab[n - 36]); env[ch] = base_att[ch]; }
}

void snd_sfx(unsigned char kind) {
  switch (kind) {
    case SFX_HIT:  sfx_per = 110; sfx_dp = 9;  sfx_att = 0; sfx_dec = 2; sfx_t = 7; break;
    case SFX_WALL: sfx_per = 260; sfx_dp = 14; sfx_att = 3; sfx_dec = 3; sfx_t = 5; break;
    case SFX_BLIP: sfx_per = 180; sfx_dp = -10; sfx_att = 2; sfx_dec = 3; sfx_t = 5; break;
    case SFX_GOAL: sfx_per = 90;  sfx_dp = 12; sfx_att = 0; sfx_dec = 0; sfx_t = 40;
                   noise_att = 0; noise_t = 30; psg_port = 0xE0 | 0x05; break;
  }
}

void snd_frame(void) {
  unsigned char ch;
  if (playing) {
    if (tick == 0) {
      note_on(0, cur->mel[pos]);
      note_on(1, cur->bas[pos]);
      if (++pos >= cur->len) { if (cur->loop) pos = 0; else playing = 0; }
    }
    if (++tick >= cur->step) tick = 0;
    for (ch = 0; ch < 2; ch++) {
      vol(ch, env[ch]);
      if ((tick & 1) && env[ch] < 15) env[ch]++;
    }
    if (!playing) { vol(0, 15); vol(1, 15); }
  }
  if (sfx_t) {
    tone(2, sfx_per); vol(2, sfx_att);
    sfx_per += sfx_dp; sfx_att += sfx_dec; sfx_t--;
    if (!sfx_t || sfx_att >= 15) { sfx_t = 0; vol(2, 15); }
  }
  if (noise_t) {
    vol(3, noise_att); noise_t--;
    if ((noise_t & 1) == 0 && noise_att < 15) noise_att++;
    if (!noise_t) vol(3, 15);
  }
}
