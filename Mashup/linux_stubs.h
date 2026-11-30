/* Host (Linux) stubs for Orbis pad + system calls — not linked on PS4 builds. */
#pragma once

#include <stdint.h>

#define ORBIS_PAD_BUTTON_L3 0x0002
#define ORBIS_PAD_BUTTON_R3 0x0004
#define ORBIS_PAD_BUTTON_OPTIONS 0x0008
#define ORBIS_PAD_BUTTON_UP 0x0010
#define ORBIS_PAD_BUTTON_RIGHT 0x0020
#define ORBIS_PAD_BUTTON_DOWN 0x0040
#define ORBIS_PAD_BUTTON_LEFT 0x0080
#define ORBIS_PAD_BUTTON_L2 0x0100
#define ORBIS_PAD_BUTTON_R2 0x0200
#define ORBIS_PAD_BUTTON_L1 0x0400
#define ORBIS_PAD_BUTTON_R1 0x0800
#define ORBIS_PAD_BUTTON_TRIANGLE 0x1000
#define ORBIS_PAD_BUTTON_CIRCLE 0x2000
#define ORBIS_PAD_BUTTON_CROSS 0x4000
#define ORBIS_PAD_BUTTON_SQUARE 0x8000
#define ORBIS_PAD_BUTTON_TOUCH_PAD 0x100000
#define ORBIS_PAD_MAX_TOUCH_NUM 2

typedef struct { uint8_t x, y; } stick;
typedef struct { uint8_t l2, r2; } analog;

typedef struct {
	uint16_t x, y;
	uint8_t finger;
	uint8_t pad[3];
} OrbisPadTouch;

typedef struct {
	uint8_t fingers;
	uint8_t pad1[3];
	uint32_t pad2;
	OrbisPadTouch touch[ORBIS_PAD_MAX_TOUCH_NUM];
} OrbisPadTouchData;

typedef struct OrbisPadData {
	uint32_t buttons;
	stick leftStick;
	stick rightStick;
	analog analogButtons;
	uint16_t padding;
	float quat[4];
	float vel[3];
	float acell[3];
	OrbisPadTouchData touch;
	uint8_t connected;
	uint64_t timestamp;
	uint8_t ext[16];
	uint8_t count;
	uint8_t unknown[15];
} OrbisPadData;

typedef struct OrbisPadColor {
	uint8_t r, g, b, a;
} OrbisPadColor;

typedef struct OrbisPadVibeParam {
	uint8_t lgMotor, smMotor;
} OrbisPadVibeParam;

int sceUserServiceGetInitialUser(int *uid);
int scePadGetHandle(int uid, int port, int slot);
int scePadOpen(int uid, int port, int slot, void *ext);
int scePadReadState(int handle, OrbisPadData *data);
int scePadSetLightBar(int handle, const OrbisPadColor *color);
int scePadSetVibration(int handle, const OrbisPadVibeParam *param);
void sceSystemServiceLoadExec(const char *path, const char *const *argv);

void bnm_linux_poll_pad(OrbisPadData *pd);
/* keyboard fallback + window handle (desktop build only) */
void bnm_linux_set_window(void *win);
int bnm_linux_keyboard_active(void);
const char *bnm_linux_data_root(void);