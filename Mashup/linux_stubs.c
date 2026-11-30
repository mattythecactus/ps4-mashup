#ifdef BNM_LINUX

#include "linux_stubs.h"

#include <SDL2/SDL.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static SDL_GameController *g_gc;
static SDL_Window *g_win;
static int g_kb_active, g_kb_share_prev, g_kb_f11_prev;

int sceUserServiceGetInitialUser(int *uid) {
	if (uid) *uid = 1;
	return 0;
}

int scePadGetHandle(int uid, int port, int slot) {
	(void)uid;
	(void)port;
	(void)slot;
	return 1;
}

int scePadOpen(int uid, int port, int slot, void *ext) {
	(void)uid;
	(void)port;
	(void)slot;
	(void)ext;
	return 1;
}

static uint32_t sdl_to_orbis_buttons(SDL_GameController *gc) {
	uint32_t b = 0;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= ORBIS_PAD_BUTTON_UP;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= ORBIS_PAD_BUTTON_DOWN;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= ORBIS_PAD_BUTTON_LEFT;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= ORBIS_PAD_BUTTON_RIGHT;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_A)) b |= ORBIS_PAD_BUTTON_CROSS;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_B)) b |= ORBIS_PAD_BUTTON_CIRCLE;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_X)) b |= ORBIS_PAD_BUTTON_SQUARE;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_Y)) b |= ORBIS_PAD_BUTTON_TRIANGLE;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) b |= ORBIS_PAD_BUTTON_L1;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) b |= ORBIS_PAD_BUTTON_R1;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSTICK)) b |= ORBIS_PAD_BUTTON_L3;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSTICK)) b |= ORBIS_PAD_BUTTON_R3;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_START)) b |= ORBIS_PAD_BUTTON_OPTIONS;
	if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_BACK)) b |= ORBIS_PAD_BUTTON_TOUCH_PAD;
	return b;
}

void bnm_linux_poll_pad(OrbisPadData *pd) {
	if (!pd) return;
	memset(pd, 0, sizeof *pd);
	pd->connected = 1;
	pd->leftStick.x = pd->leftStick.y = 128;
	pd->rightStick.x = pd->rightStick.y = 128;

	if (!g_gc) {
		for (int i = 0; i < SDL_NumJoysticks(); i++) {
			if (!SDL_IsGameController(i)) continue;
			g_gc = SDL_GameControllerOpen(i);
			if (g_gc) break;
		}
	}
	if (!g_gc) return;

	pd->buttons = sdl_to_orbis_buttons(g_gc);

	Sint16 lx = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_LEFTX);
	Sint16 ly = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_LEFTY);
	Sint16 rx = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_RIGHTX);
	Sint16 ry = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_RIGHTY);
	pd->leftStick.x = (uint8_t)((lx + 32768) >> 8);
	pd->leftStick.y = (uint8_t)((ly + 32768) >> 8);
	pd->rightStick.x = (uint8_t)((rx + 32768) >> 8);
	pd->rightStick.y = (uint8_t)((ry + 32768) >> 8);

	Sint16 l2 = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
	Sint16 r2 = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
	pd->analogButtons.l2 = (uint8_t)(l2 >> 8);
	pd->analogButtons.r2 = (uint8_t)(r2 >> 8);
	if (l2 > 16000) pd->buttons |= ORBIS_PAD_BUTTON_L2;
	if (r2 > 16000) pd->buttons |= ORBIS_PAD_BUTTON_R2;

	/* --- keyboard fallback (separate WASD-style scheme, legend drawn in UI) --- */
	const Uint8 *k = SDL_GetKeyboardState(NULL);
	uint32_t kb = 0;
	int kb_stick = 0;

	if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER]) kb |= ORBIS_PAD_BUTTON_CROSS;
	if (k[SDL_SCANCODE_ESCAPE]) kb |= ORBIS_PAD_BUTTON_CIRCLE;
	if (k[SDL_SCANCODE_T]) kb |= ORBIS_PAD_BUTTON_TRIANGLE;
	if (k[SDL_SCANCODE_X]) kb |= ORBIS_PAD_BUTTON_SQUARE;
	if (k[SDL_SCANCODE_TAB]) kb |= ORBIS_PAD_BUTTON_OPTIONS;
	if (k[SDL_SCANCODE_UP]) kb |= ORBIS_PAD_BUTTON_UP;
	if (k[SDL_SCANCODE_DOWN]) kb |= ORBIS_PAD_BUTTON_DOWN;
	if (k[SDL_SCANCODE_LEFT]) kb |= ORBIS_PAD_BUTTON_LEFT;
	if (k[SDL_SCANCODE_RIGHT]) kb |= ORBIS_PAD_BUTTON_RIGHT;
	if (k[SDL_SCANCODE_Q]) kb |= ORBIS_PAD_BUTTON_L1;
	if (k[SDL_SCANCODE_E]) kb |= ORBIS_PAD_BUTTON_R1;
	if (k[SDL_SCANCODE_Z]) kb |= ORBIS_PAD_BUTTON_L2;
	if (k[SDL_SCANCODE_C]) kb |= ORBIS_PAD_BUTTON_R2;

	/* WASD emulates the right stick (browser navigation) */
	if (k[SDL_SCANCODE_W]) { pd->rightStick.y = 0;   kb_stick = 1; }
	if (k[SDL_SCANCODE_S]) { pd->rightStick.y = 255; kb_stick = 1; }
	if (k[SDL_SCANCODE_A]) { pd->rightStick.x = 0;   kb_stick = 1; }
	if (k[SDL_SCANCODE_D]) { pd->rightStick.x = 255; kb_stick = 1; }

	/* [ and ] emulate the left stick (fine crossfader) */
	if (k[SDL_SCANCODE_LEFTBRACKET])  { pd->leftStick.x = 0;   kb_stick = 1; }
	if (k[SDL_SCANCODE_RIGHTBRACKET]) { pd->leftStick.x = 255; kb_stick = 1; }

	if (kb || kb_stick) {
		pd->buttons |= kb;
		g_kb_active = 1;
	} else if (pd->buttons) {
		g_kb_active = 0;
	}

	/* R = Share (record). Share is an SDL joystick event in main(), so synthesise one. */
	if (k[SDL_SCANCODE_R] && !g_kb_share_prev) {
		SDL_Event ev; memset(&ev, 0, sizeof ev);
		ev.type = SDL_JOYBUTTONDOWN;
		ev.jbutton.which = 0;
		ev.jbutton.button = 8;
		ev.jbutton.state = SDL_PRESSED;
		SDL_PushEvent(&ev);
		g_kb_active = 1;
	}
	g_kb_share_prev = k[SDL_SCANCODE_R] ? 1 : 0;

	/* F11 fullscreen toggle */
	int f11 = k[SDL_SCANCODE_F11] ? 1 : 0;
	if (f11 && !g_kb_f11_prev && g_win)
		SDL_SetWindowFullscreen(g_win, (SDL_GetWindowFlags(g_win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
	g_kb_f11_prev = f11;
}

int bnm_linux_keyboard_active(void) { return g_kb_active; }
void bnm_linux_set_window(void *win) { g_win = (SDL_Window *)win; }

/* runtime track/data root for desktop builds:
   env BNM_DATA_ROOT > detected PS4DATA mount > local_data/ fallback */
const char *bnm_linux_data_root(void){
    static char root[260];
    const char *env = getenv("BNM_DATA_ROOT");
    if (env && *env){ snprintf(root,sizeof root,"%s",env); return root; }
    static const char *cands[]={
        "/run/media/user/PS4DATA/BANGERSnMASHED",
        "/media/user/PS4DATA/BANGERSnMASHED",
        NULL
    };
    for(int i=0;cands[i];i++){
        struct stat st;
        if(stat(cands[i],&st)==0 && S_ISDIR(st.st_mode)){
            snprintf(root,sizeof root,"%s",cands[i]); return root;
        }
    }
    snprintf(root,sizeof root,"local_data/BANGERSnMASHED");
    return root;
}

int scePadReadState(int handle, OrbisPadData *data) {
	(void)handle;
	if (!data) return -1;
	bnm_linux_poll_pad(data);
	return 0;
}

int scePadSetLightBar(int handle, const OrbisPadColor *color) {
	(void)handle;
	(void)color;
	return 0;
}

int scePadSetVibration(int handle, const OrbisPadVibeParam *param) {
	(void)handle;
	(void)param;
	return 0;
}

void sceSystemServiceLoadExec(const char *path, const char *const *argv) {
	(void)path;
	(void)argv;
	exit(0);
}

int stb_vorbis_decode_filename(const char *filename, int *channels, int *sample_rate, short **output) {
	(void)filename;
	(void)channels;
	(void)sample_rate;
	if (output) *output = NULL;
	return 0;
}

#endif