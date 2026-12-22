#ifndef GFX_H
#define GFX_H
#define SLOT_BASE 63
#define FONT_BASE 106
#define LOGO_W 21
#define BG_TILES_SIZE 2016
#define LOGO_TILES_SIZE 1376
#define SPR_TILES_SIZE 3424
extern const unsigned char bg_pal[16], spr_pal[16], opp_pal[6];
extern const unsigned char bg_tiles[], font_tiles[], logo_tiles[], spr_tiles[];
extern const unsigned int play_map[768], title_map[768], logo_map[];
extern const unsigned char * const por_tiles[3];
extern const unsigned int por_tiles_size[3];
extern const unsigned int * const por_map[3];
extern const unsigned char spr_puck_data[], spr_malp_data[], spr_malo_data[];
extern const unsigned int spr_puck_ofs[], spr_malp_ofs[], spr_malo_ofs[];
extern const unsigned char ylut[129], wlut[129], pcls[129], mcls[129];
extern const signed char dlut[129], band_d[9];
extern const unsigned int note_tab[61];
#endif
