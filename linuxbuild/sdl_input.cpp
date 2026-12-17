// ----------------------------------------------------------------------- //
//
// MODULE  : macos_input.mm
//
// PURPOSE : NSEvent keyboard/mouse capture — see macos_input.h for the two
//           consumers (VK queue for the UI, DIK state for gameplay bindings).
//
// ----------------------------------------------------------------------- //

#include <SDL.h>
#include "macos_input.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

// --------------------------------------------------------------------------
// Key translation.
//
// macOS reports hardware-independent virtual key codes (Carbon kVK_*). Map
// each to the Windows VK_* the UI expects and the PC DIK scancode the
// autoexec.cfg bindings use ("##17" is DIK_W = forward, etc).
// --------------------------------------------------------------------------

#define MACKEY_MAX SDL_NUM_SCANCODES

typedef struct
{
	unsigned int m_nMac;    // kVK_*
	unsigned char m_nVK;     // Windows VK_*
	unsigned char m_nDIK;    // PC scancode (set 1)
} LTMacKeyMap;

static const LTMacKeyMap kKeyMap[] =
{
	// Letters — VK_A..VK_Z are just 'A'..'Z'.
	{SDL_SCANCODE_A,'A',0x1E}, {SDL_SCANCODE_B,'B',0x30}, {SDL_SCANCODE_C,'C',0x2E}, {SDL_SCANCODE_D,'D',0x20},
	{SDL_SCANCODE_E,'E',0x12}, {SDL_SCANCODE_F,'F',0x21}, {SDL_SCANCODE_G,'G',0x22}, {SDL_SCANCODE_H,'H',0x23},
	{SDL_SCANCODE_I,'I',0x17}, {SDL_SCANCODE_J,'J',0x24}, {SDL_SCANCODE_K,'K',0x25}, {SDL_SCANCODE_L,'L',0x26},
	{SDL_SCANCODE_M,'M',0x32}, {SDL_SCANCODE_N,'N',0x31}, {SDL_SCANCODE_O,'O',0x18}, {SDL_SCANCODE_P,'P',0x19},
	{SDL_SCANCODE_Q,'Q',0x10}, {SDL_SCANCODE_R,'R',0x13}, {SDL_SCANCODE_S,'S',0x1F}, {SDL_SCANCODE_T,'T',0x14},
	{SDL_SCANCODE_U,'U',0x16}, {SDL_SCANCODE_V,'V',0x2F}, {SDL_SCANCODE_W,'W',0x11}, {SDL_SCANCODE_X,'X',0x2D},
	{SDL_SCANCODE_Y,'Y',0x15}, {SDL_SCANCODE_Z,'Z',0x2C},

	// Number row.
	{SDL_SCANCODE_0,'0',0x0B}, {SDL_SCANCODE_1,'1',0x02}, {SDL_SCANCODE_2,'2',0x03}, {SDL_SCANCODE_3,'3',0x04},
	{SDL_SCANCODE_4,'4',0x05}, {SDL_SCANCODE_5,'5',0x06}, {SDL_SCANCODE_6,'6',0x07}, {SDL_SCANCODE_7,'7',0x08},
	{SDL_SCANCODE_8,'8',0x09}, {SDL_SCANCODE_9,'9',0x0A},

	// Editing / whitespace.
	{SDL_SCANCODE_RETURN,0x0D,0x1C},   // Return
	{SDL_SCANCODE_TAB,0x09,0x0F},   // Tab
	{SDL_SCANCODE_SPACE,0x20,0x39},   // Space
	{SDL_SCANCODE_BACKSPACE,0x08,0x0E},   // Backspace (macOS "Delete")
	{SDL_SCANCODE_ESCAPE,0x1B,0x01},   // Escape
	{SDL_SCANCODE_DELETE,0x2E,0xD3},   // Forward delete
	{SDL_SCANCODE_HOME,0x24,0xC7},   // Home
	{SDL_SCANCODE_END,0x23,0xCF},   // End
	{SDL_SCANCODE_PAGEUP,0x21,0xC9},   // Page Up
	{SDL_SCANCODE_PAGEDOWN,0x22,0xD1},   // Page Down

	// Arrows.
	{SDL_SCANCODE_LEFT,0x25,0xCB}, {SDL_SCANCODE_UP,0x26,0xC8}, {SDL_SCANCODE_RIGHT,0x27,0xCD}, {SDL_SCANCODE_DOWN,0x28,0xD0},

	// Punctuation.
	{SDL_SCANCODE_MINUS,0xBD,0x0C},   // -
	{SDL_SCANCODE_EQUALS,0xBB,0x0D},   // =
	{SDL_SCANCODE_LEFTBRACKET,0xDB,0x1A},   // [
	{SDL_SCANCODE_RIGHTBRACKET,0xDD,0x1B},   // ]
	{SDL_SCANCODE_BACKSLASH,0xDC,0x2B},   // backslash
	{SDL_SCANCODE_SEMICOLON,0xBA,0x27},   // ;
	{SDL_SCANCODE_APOSTROPHE,0xDE,0x28},   // '
	{SDL_SCANCODE_GRAVE,0xC0,0x29},   // `
	{SDL_SCANCODE_COMMA,0xBC,0x33},   // ,
	{SDL_SCANCODE_PERIOD,0xBE,0x34},   // .
	{SDL_SCANCODE_SLASH,0xBF,0x35},   // /

	// Modifiers (see flagsChanged handling).
	{SDL_SCANCODE_LSHIFT,0x10,0x2A},   // Left Shift
	{SDL_SCANCODE_RSHIFT,0x10,0x36},   // Right Shift
	{SDL_SCANCODE_LCTRL,0x11,0x1D},   // Left Control
	{SDL_SCANCODE_RCTRL,0x11,0x9D},   // Right Control
	{SDL_SCANCODE_LALT,0x12,0x38},   // Left Option -> Alt
	{SDL_SCANCODE_RALT,0x12,0xB8},   // Right Option -> Alt

	// Function keys.
	{SDL_SCANCODE_F1,0x70,0x3B}, {SDL_SCANCODE_F2,0x71,0x3C}, {SDL_SCANCODE_F3,0x72,0x3D}, {SDL_SCANCODE_F4,0x73,0x3E},
	{SDL_SCANCODE_F5,0x74,0x3F}, {SDL_SCANCODE_F6,0x75,0x40}, {SDL_SCANCODE_F7,0x76,0x41}, {SDL_SCANCODE_F8,0x77,0x42},
	{SDL_SCANCODE_F9,0x78,0x43}, {SDL_SCANCODE_F10,0x79,0x44}, {SDL_SCANCODE_F11,0x7A,0x57}, {SDL_SCANCODE_F12,0x7B,0x58},

	// Keypad.
	{SDL_SCANCODE_KP_0,0x60,0x52}, {SDL_SCANCODE_KP_1,0x61,0x4F}, {SDL_SCANCODE_KP_2,0x62,0x50}, {SDL_SCANCODE_KP_3,0x63,0x51},
	{SDL_SCANCODE_KP_4,0x64,0x4B}, {SDL_SCANCODE_KP_5,0x65,0x4C}, {SDL_SCANCODE_KP_6,0x66,0x4D}, {SDL_SCANCODE_KP_7,0x67,0x47},
	{SDL_SCANCODE_KP_8,0x68,0x48}, {SDL_SCANCODE_KP_9,0x69,0x49},
	{SDL_SCANCODE_KP_ENTER,0x0D,0x9C},   // Keypad Enter
	{SDL_SCANCODE_KP_MINUS,0x6D,0x4A},   // Keypad -
	{SDL_SCANCODE_KP_PLUS,0x6B,0x4E},   // Keypad +
	{SDL_SCANCODE_KP_MULTIPLY,0x6A,0x37},   // Keypad *
	{SDL_SCANCODE_KP_DIVIDE,0x6F,0xB5},   // Keypad /
	{SDL_SCANCODE_KP_PERIOD,0x6E,0x53},   // Keypad .
};

// Built once from kKeyMap for O(1) lookup by macOS keycode.
static unsigned char g_aMacToVK[MACKEY_MAX];
static unsigned char g_aMacToDIK[MACKEY_MAX];
static bool g_bTablesBuilt = false;

static void input_BuildTables(void)
{
	if (g_bTablesBuilt)
		return;
	memset(g_aMacToVK, 0, sizeof(g_aMacToVK));
	memset(g_aMacToDIK, 0, sizeof(g_aMacToDIK));
	for (size_t i = 0; i < sizeof(kKeyMap) / sizeof(kKeyMap[0]); ++i)
	{
		unsigned int nMac = kKeyMap[i].m_nMac;
		if (nMac < MACKEY_MAX)
		{
			g_aMacToVK[nMac]  = kKeyMap[i].m_nVK;
			g_aMacToDIK[nMac] = kKeyMap[i].m_nDIK;
		}
	}
	g_bTablesBuilt = true;
}

// --------------------------------------------------------------------------
// State
// --------------------------------------------------------------------------

#define MAX_QUEUED_KEYS 64
#define DIK_STATE_SIZE  256

typedef struct { unsigned int m_nVK; unsigned int m_nRepeat; } LTMacKeyEvent;

static LTMacKeyEvent g_aKeyDowns[MAX_QUEUED_KEYS];
static unsigned int  g_nKeyDowns = 0;
static unsigned int  g_aKeyUps[MAX_QUEUED_KEYS];
static unsigned int  g_nKeyUps = 0;

static bool  g_aDIKDown[DIK_STATE_SIZE];
static float g_fMouseDX = 0.0f, g_fMouseDY = 0.0f;
static bool  g_aMouseDown[3];

// Previous modifier flags, to synthesise key up/down from flagsChanged.


static void input_PushKeyDown(unsigned int nVK, unsigned int nRepeat)
{
	if (!nVK || g_nKeyDowns >= MAX_QUEUED_KEYS)
		return;
	g_aKeyDowns[g_nKeyDowns].m_nVK = nVK;
	g_aKeyDowns[g_nKeyDowns].m_nRepeat = nRepeat;
	++g_nKeyDowns;
}

static void input_PushKeyUp(unsigned int nVK)
{
	if (!nVK || g_nKeyUps >= MAX_QUEUED_KEYS)
		return;
	g_aKeyUps[g_nKeyUps] = nVK;
	++g_nKeyUps;
}

// --------------------------------------------------------------------------
// Event handling
// --------------------------------------------------------------------------

bool LTMacInput_HandleEvent(void* ptr)
{
    input_BuildTables();
    if (!ptr) return false;
    const SDL_Event& ev = *static_cast<const SDL_Event*>(ptr);
    switch (ev.type) {
        case SDL_KEYDOWN: case SDL_KEYUP: {
            unsigned int key = ev.key.keysym.scancode;
            if (key >= MACKEY_MAX) return true;
            bool down = ev.type == SDL_KEYDOWN;
            unsigned int dik = g_aMacToDIK[key];
            if (dik) g_aDIKDown[dik] = down;
            if (down) input_PushKeyDown(g_aMacToVK[key], ev.key.repeat ? 1 : 0);
            else input_PushKeyUp(g_aMacToVK[key]);
            return true;
        }
        case SDL_MOUSEMOTION:
            g_fMouseDX += ev.motion.xrel; g_fMouseDY += ev.motion.yrel; return true;
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            int b = ev.button.button == SDL_BUTTON_LEFT ? 0 : ev.button.button == SDL_BUTTON_RIGHT ? 1 : ev.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
            if (b >= 0) g_aMouseDown[b] = ev.type == SDL_MOUSEBUTTONDOWN;
            return true;
        }
        default: return false;
    }
}

// --------------------------------------------------------------------------
// Accessors
// --------------------------------------------------------------------------

unsigned int LTMacInput_NumKeyDowns(void)                { return g_nKeyDowns; }
unsigned int LTMacInput_GetKeyDown(unsigned int i)       { return (i < g_nKeyDowns) ? g_aKeyDowns[i].m_nVK : 0; }
unsigned int LTMacInput_GetKeyDownRep(unsigned int i)    { return (i < g_nKeyDowns) ? g_aKeyDowns[i].m_nRepeat : 0; }
unsigned int LTMacInput_NumKeyUps(void)                  { return g_nKeyUps; }
unsigned int LTMacInput_GetKeyUp(unsigned int i)         { return (i < g_nKeyUps) ? g_aKeyUps[i] : 0; }
void         LTMacInput_ClearKeyDowns(void)              { g_nKeyDowns = 0; }
void         LTMacInput_ClearKeyUps(void)                { g_nKeyUps = 0; }

bool LTMacInput_IsDIKDown(unsigned int nDIK)
{
	return (nDIK < DIK_STATE_SIZE) ? g_aDIKDown[nDIK] : false;
}

void LTMacInput_ConsumeMouseDelta(float *pDX, float *pDY)
{
	if (pDX) *pDX = g_fMouseDX;
	if (pDY) *pDY = g_fMouseDY;
	g_fMouseDX = g_fMouseDY = 0.0f;
}

void LTMacInput_ClearMouseDelta(void)
{
	g_fMouseDX = g_fMouseDY = 0.0f;
}

bool LTMacInput_IsMouseButtonDown(unsigned int nButton)
{
	return (nButton < 3) ? g_aMouseDown[nButton] : false;
}

// --------------------------------------------------------------------------
// Headless test injection.
//
// LT_TEST_KEYS="38 38 13"  — a space-separated list of Windows VK codes fed
// into the queue as real keystrokes, one per LT_TEST_KEYS_INTERVAL frames
// (default 30) starting at LT_TEST_KEYS_START (default 1500 — after the splash
// has faded and the menu is up). Lets the menu be driven from a timed,
// windowless run: verifying "input works" otherwise needs a human at the
// keyboard. Each entry emits a down and an up.
// --------------------------------------------------------------------------
void LTMacInput_TickInjection(void)
{
	static bool s_bParsed = false;
	static unsigned int s_aKeys[32];
	static unsigned int s_nKeys = 0;
	// Time-based: the pump's call rate isn't 1:1 with presented frames, and the
	// splash takes a fixed ~20s of wall clock regardless of frame rate.
	static double s_fStart = 25.0, s_fInterval = 1.0;
	static double s_fT0 = 0.0;
	static unsigned int s_nNext = 0;

	if (!s_bParsed)
	{
		s_bParsed = true;
		const char *pEnv = getenv("LT_TEST_KEYS");
		if (pEnv)
		{
			const char *p = pEnv;
			while (*p && s_nKeys < 32)
			{
				while (*p == ' ') ++p;
				if (!*p) break;
				s_aKeys[s_nKeys++] = (unsigned int)strtoul(p, (char**)&p, 10);
			}
			if (const char *pS = getenv("LT_TEST_KEYS_START"))    s_fStart = atof(pS);
			if (const char *pI = getenv("LT_TEST_KEYS_INTERVAL")) s_fInterval = atof(pI);
			if (s_fInterval <= 0.0) s_fInterval = 1.0;
			fprintf(stderr, "[in] %u test keys, start %.1fs, every %.1fs\n",
			        s_nKeys, s_fStart, s_fInterval);
		}
	}

	if (s_nNext >= s_nKeys)
		return;

	struct timeval tv;
	gettimeofday(&tv, NULL);
	double fNow = (double)tv.tv_sec + tv.tv_usec * 1e-6;
	if (s_fT0 == 0.0) { s_fT0 = fNow; return; }

	double fElapsed = fNow - s_fT0;
	if (fElapsed < s_fStart + s_fInterval * (double)s_nNext)
		return;

	unsigned int nVK = s_aKeys[s_nNext++];
	input_PushKeyDown(nVK, 0);
	input_PushKeyUp(nVK);
	fprintf(stderr, "[in] injected VK %u (t=%.1fs)\n", nVK, fElapsed);
}

// LT_TEST_HOLD_DIK="17" — hold a DIK scancode down from LT_TEST_HOLD_START
// seconds (default 5). Exercises the gameplay path (InputMgr::ReadInput ->
// bindings -> actions) without a human holding the key.
void LTMacInput_TickHold(void)
{
	static int s_nDIK = -1;
	static double s_fStart = 5.0, s_fT0 = 0.0;
	if (s_nDIK < 0)
	{
		const char *pEnv = getenv("LT_TEST_HOLD_DIK");
		s_nDIK = pEnv ? atoi(pEnv) : 0;
		if (const char *pS = getenv("LT_TEST_HOLD_START")) s_fStart = atof(pS);
		if (s_nDIK)
			fprintf(stderr, "[in] holding DIK %d from %.1fs\n", s_nDIK, s_fStart);
	}
	if (!s_nDIK)
		return;

	struct timeval tv;
	gettimeofday(&tv, NULL);
	double fNow = (double)tv.tv_sec + tv.tv_usec * 1e-6;
	if (s_fT0 == 0.0) { s_fT0 = fNow; return; }
	if ((fNow - s_fT0) >= s_fStart && s_nDIK < DIK_STATE_SIZE)
		g_aDIKDown[s_nDIK] = true;
}

void LTMacInput_ClearAll(void)
{
	memset(g_aDIKDown, 0, sizeof(g_aDIKDown));
	memset(g_aMouseDown, 0, sizeof(g_aMouseDown));
	g_nKeyDowns = g_nKeyUps = 0;
	g_fMouseDX = g_fMouseDY = 0.0f;
}

// ======================================================================= //
// KEY ENUMERATION AND NAMING (for the Controls menu / rebinding)
//
// kKeyMap above is the authority on WHICH keys exist -- these walk it, so a
// key added there becomes bindable with no other edit. The display names live
// in their own table keyed by DIK rather than as a fourth column, so the
// 100-entry map above did not have to be rewritten to add them.
// ⚠️ A DIK with no entry here is still bindable; it just shows as "Key <n>".
// ======================================================================= //

typedef struct { unsigned char m_nDIK; const char *m_pName; } LTMacDIKName;

static const LTMacDIKName kDIKNames[] =
{
	{0x1E,"A"},{0x30,"B"},{0x2E,"C"},{0x20,"D"},{0x12,"E"},{0x21,"F"},
	{0x22,"G"},{0x23,"H"},{0x17,"I"},{0x24,"J"},{0x25,"K"},{0x26,"L"},
	{0x32,"M"},{0x31,"N"},{0x18,"O"},{0x19,"P"},{0x10,"Q"},{0x13,"R"},
	{0x1F,"S"},{0x14,"T"},{0x16,"U"},{0x2F,"V"},{0x11,"W"},{0x2D,"X"},
	{0x15,"Y"},{0x2C,"Z"},
	{0x0B,"0"},{0x02,"1"},{0x03,"2"},{0x04,"3"},{0x05,"4"},
	{0x06,"5"},{0x07,"6"},{0x08,"7"},{0x09,"8"},{0x0A,"9"},
	{0x1C,"Enter"},{0x0F,"Tab"},{0x39,"Space"},{0x0E,"Backspace"},{0x01,"Escape"},
	{0xD3,"Delete"},{0xC7,"Home"},{0xCF,"End"},{0xC9,"Page Up"},{0xD1,"Page Down"},
	{0xCB,"Left Arrow"},{0xC8,"Up Arrow"},{0xCD,"Right Arrow"},{0xD0,"Down Arrow"},
	{0x0C,"-"},{0x0D,"="},{0x1A,"["},{0x1B,"]"},{0x2B,"\\"},
	{0x27,";"},{0x28,"'"},{0x29,"`"},{0x33,","},{0x34,"."},{0x35,"/"},
	{0x2A,"Left Shift"},{0x36,"Right Shift"},
	{0x1D,"Left Control"},{0x9D,"Right Control"},
	{0x38,"Left Alt"},{0xB8,"Right Alt"},
	{0x3B,"F1"},{0x3C,"F2"},{0x3D,"F3"},{0x3E,"F4"},{0x3F,"F5"},{0x40,"F6"},
	{0x41,"F7"},{0x42,"F8"},{0x43,"F9"},{0x44,"F10"},{0x57,"F11"},{0x58,"F12"},
	{0x52,"Keypad 0"},{0x4F,"Keypad 1"},{0x50,"Keypad 2"},{0x51,"Keypad 3"},
	{0x4B,"Keypad 4"},{0x4C,"Keypad 5"},{0x4D,"Keypad 6"},{0x47,"Keypad 7"},
	{0x48,"Keypad 8"},{0x49,"Keypad 9"},
	{0x9C,"Keypad Enter"},{0x4A,"Keypad -"},{0x4E,"Keypad +"},
	{0x37,"Keypad *"},{0xB5,"Keypad /"},{0x53,"Keypad ."},
};

unsigned int LTMacInput_NumKeys(void)
{
	return (unsigned int)(sizeof(kKeyMap) / sizeof(kKeyMap[0]));
}

unsigned int LTMacInput_KeyDIKAt(unsigned int i)
{
	return (i < LTMacInput_NumKeys()) ? kKeyMap[i].m_nDIK : 0;
}

const char *LTMacInput_DIKName(unsigned int nDIK)
{
	for (unsigned i = 0; i < sizeof(kDIKNames)/sizeof(kDIKNames[0]); ++i)
		if (kDIKNames[i].m_nDIK == nDIK)
			return kDIKNames[i].m_pName;

	// Unnamed but bindable. Static buffer: the caller copies into its own
	// struct immediately (DeviceObject::m_ObjectName), so one is enough.
	static char s_sFallback[24];
	snprintf(s_sFallback, sizeof(s_sFallback), "Key %u", nDIK);
	return s_sFallback;
}

unsigned int LTMacInput_FirstDIKDown(void)
{
	for (unsigned i = 1; i < DIK_STATE_SIZE; ++i)
		if (g_aDIKDown[i])
			return i;
	return 0;
}
