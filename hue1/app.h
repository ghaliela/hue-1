/* HUE-1: the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "HUE-1"
#define APP_TAGLINE "learn music by colour"
#define APP_SPLASH_RGB RGB(255, 225, 74)
#define APP_BLOCK 256u
#define APP_TOUCH                        /* velocity from the keys: soft and loud are lessons */

enum { OBJ_SAVE, OBJ_PANEL, OBJ_BLE, OBJ_SONGS0, OBJ_SONGS1, OBJ_NOBJ };   /* OBJ_BLE: the radio's address, the computers and headphones it knows */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u, 0xD8000u}   /* (the last two: only written once a song is sent) */
int hue_bt_on(void);
#define APP_BLE_AT_BOOT hue_bt_on()      /* Bluetooth at power-on: only if the player left it on */

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
#define APP_SYSEX                        /* songs from the web page: usong.h */
int app_sysex(const uint8_t *p, uint32_t n);
void app_say(const char *a, const char *b);

#define APP_WEB                          /* web.c: the page's own calls */
#define APP_HOST_EXPECT                  /* the host simulator's checks */
int app_expect(const char *what, int *got);
#define APP_HOST_CMD                     /* "bot", "goto", "finish": app.c */
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
