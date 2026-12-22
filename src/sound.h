#ifndef SOUND_H
#define SOUND_H
#define SFX_HIT 0
#define SFX_WALL 1
#define SFX_BLIP 2
#define SFX_GOAL 3
#define MUS_TITLE 0
#define MUS_PLAY 1
#define MUS_WIN 2
#define MUS_LOSE 3
void snd_init(void);
void snd_music(unsigned char id);
void snd_stop(void);
unsigned char snd_busy(void);
void snd_sfx(unsigned char kind);
void snd_frame(void);
#endif
