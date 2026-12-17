/* POSTAL for iOS: the touch controls' logic, as plain C (no UIKit), so the
   Linux harness (ios/tests/touch_core_test.c) drives this very code.

   IOSTouch.m hands it UIKit's touches (points, seconds), calls
   IOSTouchCore_Tick once a frame and draws what IOSTouchCore_Get() says.
   Main thread only. Time always comes in as an argument (seconds, one clock:
   UITouch.timestamp and CACurrentMediaTime share it); there is no clock in
   here.

   Ported from Serious Sam's ios/IOSTouch.m (its C core) to POSTAL's layout
   (jk-files wip-postal-ios PLAN.md, rig/mock.py), with the shared numbers of
   jk-files docs/HOUSE_STYLE.md section 3. */
#ifndef IOS_TOUCH_CORE_H
#define IOS_TOUCH_CORE_H
#include "IOSTouch.h"
#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------ the numbers */
/* House standard (HOUSE_STYLE 3.1, 3.2) */
#define IOSTOUCH_IDLE_ALPHA        0.65  /* untouched; a touched one at 1.0 */
#define IOSTOUCH_TOUCH_SLOP        6.0   /* a touch this near a button is on it; the nearest wins */
#define IOSTOUCH_STICK_ZONE        0.42  /* the stick starts in the left 42% of the screen */
#define IOSTOUCH_STICK_RADIUS      60.0
#define IOSTOUCH_QUICKSAVE_HOLD    0.3
#define IOSTOUCH_QUICKLOAD_HOLD    0.3
#define IOSTOUCH_MENU_HOLD         0.45
#define IOSTOUCH_TRAY_STEP         50.0
#define IOSTOUCH_TRAY_RADIUS       20.0
#define IOSTOUCH_TRAY_BACK         26.0  /* the tray's backing reaches this far round each button */
#define IOSTOUCH_FPS_PERIOD        0.5
#define IOSTOUCH_FPS_W             54.0
#define IOSTOUCH_FPS_H             18.0
#define IOSTOUCH_WHEEL_OPEN_SLIDE  10.0
#define IOSTOUCH_WHEEL_HOLD        IOSTOUCH_QUICKSAVE_HOLD
#define IOSTOUCH_WHEEL_DEAD        14.0
#define IOSTOUCH_WHEEL_LEASH       60.0
#define IOSTOUCH_WHEEL_HYST        4.0
#define IOSTOUCH_WHEEL_POP         10.0
#define IOSTOUCH_WHEEL_R1_MAX      168.0
#define IOSTOUCH_WHEEL_R0_FRAC     0.37
#define IOSTOUCH_WHEEL_CANCEL      (-2)  /* the "slice" of the gap at the bottom */
#define IOSTOUCH_WHEEL_SLICE_MAX   29.0  /* degrees a slice, at most (Sam FE: 11 x 29) */
#define IOSTOUCH_WHEEL_RING_DEG    322.0 /* the slices together, at most (Sam SE: 14 x 23); the rest is the gap */
/* POSTAL's (PLAN.md, rig/mock.py v4) */
#define IOSTOUCH_STICK_DEADZONE    0.15
#define IOSTOUCH_STICK_RUN         0.60  /* pushed past this much of the radius: RUN (no RUN button); below, walking speed grows with the push */
#define IOSTOUCH_FIRE_RADIUS       42.0
#define IOSTOUCH_DUCK_RADIUS       29.0
#define IOSTOUCH_EXECUTE_RADIUS    31.0
#define IOSTOUCH_CLUSTER_GAP       30.0  /* FIRE to DUCK (left) and to EXECUTE (up), edge to edge (house) */
#define IOSTOUCH_FIRE_IN_X         60.0  /* FIRE's centre this far in from the usable right edge */
#define IOSTOUCH_FIRE_IN_Y         62.0  /* ...and up from the usable bottom */
/* The aim stick: floating, where the right thumb lands (not on a button), as the move stick on the left */
#define IOSTOUCH_AIM_RADIUS        IOSTOUCH_STICK_RADIUS /* (the move stick's) */
#define IOSTOUCH_AIM_DEAD          10.0  /* closer than this to its centre it doesn't aim (the dude keeps facing); also FIRE's drags */
#define IOSTOUCH_AIM_FIRE_ON       0.80  /* pushed this far (of the radius): it fires too, while held there... */
#define IOSTOUCH_AIM_FIRE_OFF      0.70  /* ...until back under this (so it doesn't flicker on the edge) */
#define IOSTOUCH_PILL_W            50.0  /* SAVE, LOAD, MENU */
#define IOSTOUCH_WHEELPILL_W       38.0  /* NEXT WPN, PREV WPN (in the gap: as wide as fits, down to _MIN_W) */
#define IOSTOUCH_WHEELPILL_MIN_W   34.0
#define IOSTOUCH_WHEELPILL_GAP     6.0   /* between the two */
#define IOSTOUCH_PILL_GAP          5.0   /* between SAVE, LOAD, MENU (mock: 55 apart) */
#define IOSTOUCH_PILL_MIN_H        24.0
#define IOSTOUCH_PILL_MAX_H        36.0  /* (an iPad's strip is 68 pt: pills no taller than this) */
#define IOSTOUCH_STRIP_FRAC        (40.0 / 480.0) /* the strip when the game gives none */
#define IOSTOUCH_ROW_GAP           4.0   /* between icons in the top rows */
#define IOSTOUCH_NEXTLEVEL_W       164.0 /* NEXT LEVEL's gold pill (top centre, under the status line) */
#define IOSTOUCH_NEXTLEVEL_H       32.0
#define IOSTOUCH_NEXTLEVEL_GAP     4.0   /* below the top row (or the status line, if lower) */
/* AIM's panel (the house HUD panel's look: rows of 40 pt, the row's name in the left 78 pt, chips) */
#define IOSTOUCH_AIM_HOLD          0.45  /* AIM held: everything back to the defaults */
#define IOSTOUCH_PANEL_ROW_H       40.0
#define IOSTOUCH_PANEL_NAME_W      78.0
#define IOSTOUCH_PANEL_PAD_X       14.0  /* inside the panel's sides */
#define IOSTOUCH_PANEL_PAD_Y       5.0   /* above the first row and below the last */
#define IOSTOUCH_PANEL_GAP         8.0   /* the tray to the panel */
#define IOSTOUCH_CHIP_H            30.0  /* (radius 15) */
#define IOSTOUCH_CHIP_GAP          8.0
#define IOSTOUCH_CHIP_W0           20.0  /* a chip's width: this plus IOSTOUCH_CHIP_W_CHAR a letter */
#define IOSTOUCH_CHIP_W_CHAR       7.5
#define IOSTOUCH_CAMERA_SLIDE      10.0  /* camera slid this far: no photo */
#define IOSTOUCH_TAP_SLIDE         10.0  /* dead: a touch that never moved this far is a tap (restart) */
#define IOSTOUCH_MESSAGE_TIME      3.0
#define IOSTOUCH_VERSION_H         12.0
#define IOSTOUCH_TOPROW_RADIUS     22.0  /* full screen: the house top row's buttons */
#define IOSTOUCH_TOPROW_GAP        22.0  /* full screen: edge to edge between top-row neighbours (SAVE, LOAD, MENU's)... */
#define IOSTOUCH_TOPROW_GAP_MIN    4.0   /* ...less, the same for all, only where everything showing wouldn't fit */
#define IOSTOUCH_STATUS_ROW_H      34.0  /* full screen: the row under the top row the status text drops to (two lines) */
#define IOSTOUCH_STATUS_MIN_FONT   10.0  /* the status text shrinks to this, then drops to the row under the top row */

/* ------------------------------------------------------------ the buttons */
enum {
  BTN_FIRE, BTN_DUCK, BTN_EXECUTE,
  BTN_NEXTWPN, BTN_PREVWPN,
  BTN_SAVE, BTN_LOAD, BTN_MENU,
  BTN_CHEAT, BTN_CAMERA,
  BTN_NEXTLEVEL, /* the gold NEXT LEVEL pill, only while the next-level key would end the level */
  BTN_BACK,      /* IOSTOUCH_MENU only: the menus' BACK, where NEXT WPN sits in full-screen play */
  /* MENU's tray, left to right (LEVEL, at the left end, comes and goes with the cheat: the rest stay
     put; the keyboard under MENU) */
  BTN_TRAY_LEVEL, BTN_TRAY_CHEAT, BTN_TRAY_CAMERA, BTN_TRAY_AIM, BTN_TRAY_FPS, BTN_TRAY_KEYS,
  BTN_COUNT
};
#define BTN_TRAY_FIRST BTN_TRAY_LEVEL
#define BTN_TRAY_LAST  BTN_TRAY_KEYS

enum {
  KIND_HOLD = 0,  /* FIRE, DUCK, EXECUTE: held while touched; a drag on them aims */
  KIND_WHEEL,     /* NEXT/PREV WPN: tap = one step; slide 10 pt or hold 0.3 s = the wheel */
  KIND_HOLDSAVE,  /* SAVE, LOAD: tap = its screen; held 0.3 s = quick save / load */
  KIND_MENU,      /* tap = the menu; held 0.45 s = the tray */
  KIND_TAP,       /* asks for its request as it lifts on it */
  KIND_CAMERA,    /* the camera icon's gestures */
  KIND_TRAY,      /* the tray's buttons: act as they lift on them */
};


typedef struct {
  int bValid;
  double x0, y0, x1, y1;
} IOSTouchRect;

typedef struct {
  const char *label;
  int kind;
  unsigned int ulAction;  /* KIND_HOLD, KIND_WHEEL: IOSTOUCH_FIRE...; KIND_TAP, KIND_HOLDSAVE, KIND_MENU, KIND_TRAY: IOSTOUCH_REQ_* */
  int bPill;              /* a pill (hw x r half sizes) or a circle (radius r) */
  double r, hw;
  int bAimWhileHeld;      /* a drag on it also aims */
  double x, y;            /* centre, points (set by the layout) */
} IOSTouchButton;

/* The crosshair's size (AIM's panel, SIZE; remembered) */
enum {
  IOSTOUCH_CROSS_LARGE  = 0, /* the ring, ticks and dot as they were */
  IOSTOUCH_CROSS_MEDIUM = 1, /* the same at 70% */
  IOSTOUCH_CROSS_SMALL  = 2, /* ...at 50% */
  IOSTOUCH_CROSS_DOT    = 3, /* a small white dot with a thin dark outline (a little bigger when locked on) */
};
#define IOSTOUCH_CROSS_SIZE_DEFAULT IOSTOUCH_CROSS_DOT /* (the owner's call, ios-v0.1; mode's default is TARGET) */
/* AIM's panel's rows (the SIZE row is hidden while MODE is OFF; the rows close up) */
enum { AIMROW_MODE = 0, AIMROW_SIZE, AIMROW_COUNT };
#define AIMROW_NAME (-1) /* IOSTouchCore_AimTargetAt's "chip" for a row's name */

/* Wheel slice states */
enum { WSTATE_READY = 0, WSTATE_NOAMMO, WSTATE_NOTFOUND };

/* Everything the view draws (read it; only the core writes it, except the
   settings block, which the view sets from NSUserDefaults before the first
   layout and saves back when it changes) */
typedef struct {
  /* settings */
  int bShowFps, bShowCamera, bShowCheat;
  int iCrosshairMode;           /* IOSTOUCH_CROSS_TARGET/_FIXED/_OFF (AIM's panel, MODE) */
  int iCrosshairSize;           /* IOSTOUCH_CROSS_LARGE.._DOT (AIM's panel, SIZE) */

  int iMode;                    /* IOSTOUCH_HIDDEN / _GAMEPLAY / _MENU */
  IOSTouchHud hud;
  double W, H;                  /* the layout's screen, points */
  double left, right, top, bottom; /* the usable part (safe area, at least 8 pt in at the sides and bottom) */
  IOSTouchButton aButtons[BTN_COUNT];
  int aButtonHeld[BTN_COUNT];   /* fingers on each */
  IOSTouchRect rStrip;          /* the game's status strip (points) */
  double fPillH;
  IOSTouchRect rFps;            /* the FPS readout (left of SAVE in the strip where there is room, else in the second row) */
  int bFpsInStrip;
  double fRow2Y;                /* the second top row's middle (icons that don't fit in the strip, the FPS readout) */
  double fTrayY;                /* the tray's (first) row */
  double fTopRowY, fTopRowGap;  /* full screen: the top row's middle, and the gap between its items now */
  /* full screen: where the view draws the game's info (health left-aligned at fHealthX, the weapon
     centred on fWeaponX, both on fInfoY; "you died" centred on fDeadX, fDeadY) */
  double fHealthX, fWeaponX, fInfoY, fDeadX, fDeadY;
  IOSTouchRect arTrayBack[2]; int ctTrayRows;
  double fVersionX, fVersionY;
  double fMessageX, fMessageY;
  int iFpsShown;                /* -1: none measured yet */

  /* the stick, only while its thumb is down */
  int bStickActive;
  double fStickOX, fStickOY;    /* where the thumb landed */
  double fStickX, fStickY;      /* -1..1 of the radius, screen axes (y down) */

  /* aiming (the game reads IOSTouchInput) */
  int bAim; double fAimX, fAimY; /* screen terms: right +, up + */
  /* the aim stick, only while its thumb is down: its centre, the knob (-1..1 of the radius, screen axes, y
     down; clamped to the edge), whether it fires */
  int bAimStick, bAimFiring;
  double fAimStickOX, fAimStickOY, fAimStickX, fAimStickY;

  /* hold rings, 0..1 */
  float fSaveRing, fLoadRing, fMenuRing, afWheelRing[2];

  int bTrayOpen;
  int bAimPanelOpen;            /* AIM's panel, under the tray (closes with it) */
  IOSTouchRect rAimPanel;       /* where (points), while open */
  float fAimRing;               /* AIM held: its ring, 0..1 */
  double fStatusBottom;         /* full screen: the status line's bottom as the view placed it (NEXT LEVEL goes under it) */
  int bLevelListOpen;
  int ctLevels;

  /* camera */

  /* the weapon wheel */
  IOSTouchWeapons wpn;
  int bWheelOpen, bWheelTapMode, iWheelButton;
  double fWheelCX, fWheelCY, fWheelR0, fWheelR1;
  int iWheelHot;

  /* haptics the view still has to give (it zeroes them) */
  int ctWheelTicks, ctCameraTaps, ctLevelTicks, ctAimFireTicks; /* (ctAimFireTicks: the aim stick began to fire) */
  int ctPanelTicks, ctPanelResets, ctNextLevelTaps; /* a chip chosen (selection); a row or everything reset; NEXT LEVEL */

  /* a short message (IOSTouch_ShowMessage, or the core's own) */
  char szMessage[192];
  double tMessage, fMessageSeconds;
} IOSTouchCore;

const IOSTouchCore *IOSTouchCore_Get(void);
IOSTouchCore *IOSTouchCore_Settings(void); /* the same, writable: only for the settings block and the haptic counts */

/* ------------------------------------------------------------ the calls */
void IOSTouchCore_Reset(void);  /* back to a fresh launch (the harness; settings to their defaults) */
void IOSTouchCore_SetMode(int iMode, double now);
/* The HUD as the game says, every frame. Returns 1 if the layout must be made again (its rectangles moved). */
int  IOSTouchCore_SetHud(const IOSTouchHud *pHud);
void IOSTouchCore_Layout(double W, double H, double inLeft, double inTop, double inRight, double inBottom);
void IOSTouchCore_TouchBegan(const void *touch, double x, double y, double t);
void IOSTouchCore_TouchMoved(const void *touch, double x, double y, double t);
void IOSTouchCore_TouchEnded(const void *touch, double x, double y, double t, int bCancelled);
/* Once a frame: the holds and the FPS count.
   Returns the IOSTOUCH_REQ_* asked for since the last call (and forgets them). */
unsigned int IOSTouchCore_Tick(double now, unsigned int ulFramesDrawn);
void IOSTouchCore_ReadInput(IOSTouchInput *pInput);
void IOSTouchCore_SetWeapons(const IOSTouchWeapons *pWeapons);
int  IOSTouchCore_HoldsGame(void);
void IOSTouchCore_ShowMessage(const char *pszText, double fSeconds, double now);
int  IOSTouchCore_MessageShows(double now);

/* The level list (the tray's LEVEL, cheat on) */
void IOSTouchCore_SetLevels(const char *const *ppszNames, int ctLevels);
const char *IOSTouchCore_LevelName(int i);
void IOSTouchCore_PickLevel(int i);   /* the view's list: row i tapped (closes the list) */
void IOSTouchCore_CloseLevelList(void);
int  IOSTouchCore_TakeLevelPick(void);

/* Full screen: the band between the top row's groups (as far as the buttons that show now) and
   the row under the top row, where the status text and the goal go */
void IOSTouchCore_StatusRects(IOSTouchRect *prTop, IOSTouchRect *prRow2);

/* Whether the overlay takes a touch landing at (x,y) (the view's hit test): everywhere in play; in
   IOSTOUCH_MENU only on BACK (the rest go on to SDL as mouse clicks); never when hidden */
int  IOSTouchCore_TakesTouchAt(double x, double y);

/* Whether the overlay's crosshair shows now (in play, the game says so with a place on the screen,
   no wheel or level list over it, the crosshair mode not OFF); where (points) */
int  IOSTouchCore_CrosshairShows(double *pfX, double *pfY);
int  IOSTouchCore_CrosshairMode(void); /* IOSTOUCH_CROSS_TARGET/_FIXED/_OFF (the setting) */
int  IOSTouchCore_CrosshairSize(void); /* IOSTOUCH_CROSS_LARGE.._DOT (the setting) */

/* Full screen: the status line's bottom as the view placed it (NEXT LEVEL moves under it) */
void IOSTouchCore_SetStatusBottom(double y);

/* AIM's panel (open while bAimPanelOpen): its rows, their names and chips, where they are */
int  IOSTouchCore_AimRowShown(int row);           /* AIMROW_*: SIZE hides while MODE is OFF */
const char *IOSTouchCore_AimRowName(int row);
int  IOSTouchCore_AimChips(int row);
const char *IOSTouchCore_AimChipLabel(int row, int chip);
int  IOSTouchCore_AimChipChosen(int row, int chip);
IOSTouchRect IOSTouchCore_AimChipRect(int row, int chip);
IOSTouchRect IOSTouchCore_AimRowNameRect(int row);
/* What a point on the open panel is on: 1 and *pRow, *pChip (a chip, or AIMROW_NAME), else 0 */
int  IOSTouchCore_AimTargetAt(double x, double y, int *pRow, int *pChip);
/* The panel's acts (what its touches do; the harness and rig call them too) */
void IOSTouchCore_AimPick(int row, int chip, double now);
void IOSTouchCore_AimRowReset(int row, double now);
void IOSTouchCore_AimResetAll(double now);

/* Buttons */
int  IOSTouchCore_IsShown(int button);
int  IOSTouchCore_ButtonAt(double x, double y);
int  IOSTouchCore_IsLit(int button);  /* a finger on it, or a thumb held on MENU over it (AIM: also while its panel is open) */
int  IOSTouchCore_IsOn(int button);   /* a switch that is on (FPS, CAMERA, CHEAT; AIM unless off) */
const char *IOSTouchCore_Label(int button, char *buf, int size); /* what it says now (AIM's mode) */

/* The wheel (open) */
int    IOSTouchCore_WheelSlices(void);
double IOSTouchCore_WheelSliceWidth(void);   /* degrees */
double IOSTouchCore_WheelSliceDeg(int i);    /* its middle, degrees counter-clockwise from pointing right */
int    IOSTouchCore_WheelSliceState(int i);  /* WSTATE_* */
int    IOSTouchCore_WheelSliceCount(int i);  /* the ammo it shows, at most 999, or -1 */
const char *IOSTouchCore_WheelSliceName(int i); /* the game's name for it (drawn where it has no icon), or "" */
int    IOSTouchCore_WheelPointed(int *pbCancel); /* a slice, IOSTOUCH_WHEEL_CANCEL, or -1 */
int    IOSTouchCore_WheelNeedle(double *pfDeg);  /* 1 while a sliding thumb points (its direction) */
/* The middle's words: the title (a weapon's name or ""), its count (-1 none), the hint */
void   IOSTouchCore_WheelMiddle(const char **ppszTitle, int *piCount, const char **ppszHint);
/* An icon's tint for a state (RGBA, not premultiplied): grey and faded for no ammo / not found */
void   IOSTouchCore_TintIcon(const unsigned char *pubSrc, int ctTexels, int iState, unsigned char *pubDst);

#ifdef __cplusplus
}
#endif
#endif
