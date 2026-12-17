/* Linux harness for the touch controls' core (ios/IOSTouchCore.c).
   cc -std=c99 -Wall -Werror ios/IOSTouchCore.c ios/tests/touch_core_test.c -lm && ./a.out */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../IOSTouchCore.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int _ctFail = 0, _ctPass = 0;
#define CHECK(c) do { if (c) _ctPass++; else { _ctFail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* touches are only compared: any distinct pointers do */
static char T[10];
#define F(i) ((const void *)&T[i])

static const IOSTouchCore *K;
static double _now = 100.0;
static unsigned int _ulFrames = 0;

/* POSTAL's HUD at 480 game pixels tall, gameW wide: the 40 px strip, the text over its left 640 px, a gap 170..290 */
static IOSTouchHud Hud(double gameW, int bGap)
{
  IOSTouchHud h;
  memset(&h, 0, sizeof(h));
  h.afTopBar[0] = 0; h.afTopBar[1] = 0; h.afTopBar[2] = 1; h.afTopBar[3] = (float)(40.0 / 480.0);
  h.afTopText[0] = (float)(4.0 / gameW); h.afTopText[1] = 0; h.afTopText[2] = (float)(640.0 / gameW); h.afTopText[3] = h.afTopBar[3];
  if (bGap) {
    h.afTopGap[0] = (float)(170.0 / gameW); h.afTopGap[2] = (float)(290.0 / gameW);
    h.afTopGap[1] = 0; h.afTopGap[3] = h.afTopBar[3];
  }
  return h;
}

static IOSTouchHud _hud;
static int _bFull = 0; /* lay out for full-screen play (no status strip) */

static void Screen(double W, double H, double inL, double inT, double inR, double inB, int bGap)
{
  IOSTouchCore_Reset();
  _hud = Hud(480.0 * W / H, bGap);
  if (_bFull) {
    memset(_hud.afTopBar, 0, sizeof(_hud.afTopBar));
    memset(_hud.afTopText, 0, sizeof(_hud.afTopText));
    memset(_hud.afTopGap, 0, sizeof(_hud.afTopGap));
    _hud.bFullScreen = 1;
    snprintf(_hud.szStatus, sizeof(_hud.szStatus), "Population 38 Hostiles 30 Killed 0 (0%% / 87%%)");
    _hud.iHealth = 100;
    _hud.iAmmo = -1;
  }
  IOSTouchCore_SetHud(&_hud);
  IOSTouchCore_Layout(W, H, inL, inT, inR, inB);
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  K = IOSTouchCore_Get();
}
static void Phone14(void) { Screen(844, 390, 47, 0, 47, 21, 1); }

static void SetHud(void)
{
  if (IOSTouchCore_SetHud(&_hud)) IOSTouchCore_Layout(K->W, K->H, 47, 0, 47, 21);
}

static unsigned int Frame(double dt)
{
  _now += dt;
  _ulFrames++;
  return IOSTouchCore_Tick(_now, _ulFrames);
}
/* Runs frames for t seconds (1/60 each); returns every request asked meanwhile */
static unsigned int Frames(double t)
{
  unsigned int ul = 0;
  for (double d = 0; d < t - 1e-9; d += 1.0 / 60.0) ul |= Frame(1.0 / 60.0);
  return ul;
}
static void Down(int i, double x, double y) { IOSTouchCore_TouchBegan(F(i), x, y, _now); }
static void Move(int i, double x, double y) { IOSTouchCore_TouchMoved(F(i), x, y, _now); }
static void Up(int i, double x, double y) { IOSTouchCore_TouchEnded(F(i), x, y, _now, 0); }
static void Cancel(int i, double x, double y) { IOSTouchCore_TouchEnded(F(i), x, y, _now, 1); }
static double BX(int b) { return K->aButtons[b].x; }
static double BY(int b) { return K->aButtons[b].y; }
static IOSTouchInput Read(void)
{
  IOSTouchInput in;
  IOSTouchCore_ReadInput(&in);
  return in;
}
static void Tap(int b)
{
  Down(0, BX(b), BY(b));
  Frame(0.05);
  Up(0, BX(b), BY(b));
}

/* ------------------------------------------------------------ layout */
static int ButtonInside(int b, double x0, double y0, double x1, double y1)
{
  const IOSTouchButton *p = &K->aButtons[b];
  return p->x - p->hw >= x0 - 1e-6 && p->x + p->hw <= x1 + 1e-6 && p->y - p->r >= y0 - 1e-6 && p->y + p->r <= y1 + 1e-6;
}

static double Gap(int a, int b)
{
  const IOSTouchButton *p = &K->aButtons[a], *q = &K->aButtons[b];
  /* the gap between two buttons as boxes (pills) or circles */
  if (!p->bPill && !q->bPill) return hypot(p->x - q->x, p->y - q->y) - p->r - q->r;
  const double dx = fabs(p->x - q->x) - p->hw - q->hw, dy = fabs(p->y - q->y) - p->r - q->r;
  return fmax(dx, dy);
}

static void CheckLayoutFits(const char *name, double W, double H, double inL, double inT, double inR, double inB)
{
  int bad = 0;
  /* the top strip's things are inside the safe area's sides (top inset is 0 in landscape) */
  _hud.bCheatOn = 1;
  _hud.bNextLevel = 1;
  _hud.bCanExecute = 1;
  IOSTouchCore_SetHud(&_hud);
  IOSTouchCore_SetLevels((const char *const[]){ "Hwy", "Mine" }, 2);
  IOSTouchCore_Settings()->bShowCheat = 1;
  IOSTouchCore_Settings()->bShowCamera = 1;
  IOSTouchCore_Settings()->bShowFps = 1;
  IOSTouchCore_Layout(W, H, inL, inT, inR, inB);
  /* open the tray */
  Down(0, BX(BTN_MENU), BY(BTN_MENU));
  Frames(0.6);
  Up(0, BX(BTN_MENU), BY(BTN_MENU));
  CHECK(K->bTrayOpen);
  for (int b = 0; b < BTN_COUNT; b++) {
    if (!IOSTouchCore_IsShown(b)) continue;
    if (!ButtonInside(b, inL, inT, W - inR, H - inB)) {
      printf("  %s: button %d (%s) at %.1f,%.1f outside the safe area\n", name, b, K->aButtons[b].label, BX(b), BY(b));
      bad = 1;
    }
  }
  /* no two shown buttons overlap (the tray's are on top of the rest and may
     lie over them; they are checked among themselves) */
  for (int a = 0; a < BTN_COUNT; a++) {
    for (int b = a + 1; b < BTN_COUNT; b++) {
      if (!IOSTouchCore_IsShown(a) || !IOSTouchCore_IsShown(b)) continue;
      const int ta = a >= BTN_TRAY_FIRST, tb = b >= BTN_TRAY_FIRST;
      if (ta != tb) continue;
      if (Gap(a, b) < 0.0) {
        printf("  %s: buttons %d and %d overlap\n", name, a, b);
        bad = 1;
      }
    }
  }
  /* every button is drawn as big as it is (a circle as wide as tall: the tray's were 0 wide, build 0.1.12) */
  for (int b = 0; b < BTN_COUNT; b++) {
    const IOSTouchButton *p = &K->aButtons[b];
    if (p->r <= 0 || p->hw < p->r - 1e-9 || (!p->bPill && fabs(p->hw - p->r) > 1e-9)) {
      printf("  %s: button %d drawn %.1f x %.1f\n", name, b, 2 * p->hw, 2 * p->r);
      bad = 1;
    }
  }
  /* full screen: the status text's band and row clear of every button (but the tray, on top) and on screen */
  if (_bFull) {
    IOSTouchRect rt, r2;
    IOSTouchCore_StatusRects(&rt, &r2);
    const IOSTouchRect *apr[2] = { &rt, &r2 };
    for (int k = 0; k < 2; k++) {
      const IOSTouchRect *r = apr[k];
      if (!r->bValid) continue;
      if (r->x0 < inL || r->x1 > W - inR || r->y0 < inT) { printf("  %s: status rect %d off the safe area\n", name, k); bad = 1; }
      for (int b = 0; b < BTN_TRAY_FIRST; b++) {
        if (!IOSTouchCore_IsShown(b)) continue;
        if (b == BTN_NEXTLEVEL && k == 1) continue; /* (where the status line uses that row, NEXT LEVEL moves under it: TestNextLevel) */
        const IOSTouchButton *p = &K->aButtons[b];
        if (p->x + p->hw > r->x0 && p->x - p->hw < r->x1 && p->y + p->r > r->y0 && p->y - p->r < r->y1) {
          printf("  %s: status rect %d over button %d\n", name, k, b);
          bad = 1;
        }
      }
    }
    if (K->fInfoY > H - inB || K->fHealthX < inL) { printf("  %s: info off the safe area\n", name); bad = 1; }
  }
  /* the FPS readout clear of the buttons outside the tray (which hides it) */
  for (int b = 0; b < BTN_TRAY_FIRST; b++) {
    if (!IOSTouchCore_IsShown(b)) continue;
    const IOSTouchButton *p = &K->aButtons[b];
    if (p->x + p->hw > K->rFps.x0 && p->x - p->hw < K->rFps.x1 && p->y + p->r > K->rFps.y0 && p->y - p->r < K->rFps.y1) {
      printf("  %s: FPS over button %d\n", name, b);
      bad = 1;
    }
  }
  /* the FPS readout and the version label too */
  if (K->rFps.x0 < inL || K->rFps.x1 > W - inR) { printf("  %s: FPS outside\n", name); bad = 1; }
  if (K->fVersionY + IOSTOUCH_VERSION_H * 0.5 > H - inB) { printf("  %s: version outside\n", name); bad = 1; }
  /* the wheel */
  if (K->fWheelCY - K->fWheelR1 - IOSTOUCH_WHEEL_POP < inT || K->fWheelCY + K->fWheelR1 + IOSTOUCH_WHEEL_POP > H - inB) {
    printf("  %s: wheel outside\n", name);
    bad = 1;
  }
  CHECK(!bad);
  if (!bad) printf("  layout %s: ok (FIRE %.0f,%.0f  NEXT %.0f  SAVE %.0f  camera %.0f,%.0f  tray rows %d)\n", name, BX(BTN_FIRE),
                   BY(BTN_FIRE), BX(BTN_NEXTWPN), BX(BTN_SAVE), BX(BTN_CAMERA), BY(BTN_CAMERA), K->ctTrayRows);
}

static void OpenTrayAt(void);

static void TestLayout(void)
{
  printf("layout\n");
  Screen(568, 320, 0, 0, 0, 0, 1);
  /* iPhone SE: the gap (170..290 of 852 game px) is 80 pt: two 36 pt pills fit in it */
  CHECK(fabs(K->aButtons[BTN_NEXTWPN].hw - 18) < 1e-9 && BY(BTN_NEXTWPN) == BY(BTN_SAVE));
  CHECK(BX(BTN_NEXTWPN) - 18 >= 170 * 568 / 852.0 && BX(BTN_PREVWPN) + 18 <= 290 * 568 / 852.0
        && fabs(Gap(BTN_NEXTWPN, BTN_PREVWPN) - 6) < 1e-9);
  CheckLayoutFits("iPhone SE 568x320", 568, 320, 0, 0, 0, 0);
  Screen(844, 390, 47, 0, 47, 21, 1);
  CheckLayoutFits("iPhone 14 844x390", 844, 390, 47, 0, 47, 21);
  Screen(1180, 820, 0, 24, 0, 20, 1);
  CheckLayoutFits("iPad 1180x820", 1180, 820, 0, 24, 0, 20);
  Screen(844, 390, 47, 0, 47, 21, 0);
  CheckLayoutFits("iPhone 14, no gap", 844, 390, 47, 0, 47, 21);
  /* a made-up narrow screen: the tray wraps to a second row */
  Screen(300, 300, 0, 0, 0, 0, 1);
  CheckLayoutFits("narrow 300x300", 300, 300, 0, 0, 0, 0);
  CHECK(K->ctTrayRows == 2);
  {
    /* (all six in two rows: LEVEL CHEAT CAMERA over AIM FPS keyboard, right-aligned) */
    int ctShown = 0;
    for (int b = BTN_TRAY_FIRST; b <= BTN_TRAY_LAST; b++) ctShown += IOSTouchCore_IsShown(b);
    CHECK(ctShown == 6 && IOSTouchCore_IsShown(BTN_TRAY_AIM));
    CHECK(BY(BTN_TRAY_LEVEL) == BY(BTN_TRAY_CAMERA) && BY(BTN_TRAY_AIM) == BY(BTN_TRAY_KEYS) && BY(BTN_TRAY_AIM) > BY(BTN_TRAY_CAMERA));
    CHECK(BY(BTN_TRAY_FPS) == BY(BTN_TRAY_AIM)
          && fabs(BX(BTN_TRAY_FPS) - BX(BTN_TRAY_AIM) - 50) < 1e-6
          && fabs(BX(BTN_TRAY_KEYS) - BX(BTN_TRAY_FPS) - 50) < 1e-6 && BX(BTN_TRAY_KEYS) == BX(BTN_TRAY_CAMERA));
  }

  /* full-screen play: the house top row */
  _bFull = 1;
  Screen(568, 320, 0, 0, 0, 0, 1);
  CheckLayoutFits("full screen iPhone SE", 568, 320, 0, 0, 0, 0);
  Screen(844, 390, 47, 0, 47, 21, 1);
  CheckLayoutFits("full screen iPhone 14", 844, 390, 47, 0, 47, 21);
  Screen(1180, 820, 0, 24, 0, 20, 1);
  CheckLayoutFits("full screen iPad", 1180, 820, 0, 24, 0, 20);
  Screen(568, 320, 0, 0, 0, 0, 1);
  {
    IOSTouchRect rt, r2;
    IOSTouchCore_StatusRects(&rt, &r2);
    /* (iPhone SE, the camera icon alone: centred on the screen, as wide as it stays clear of it) */
    CHECK(rt.bValid && fabs((rt.x0 + rt.x1) * 0.5 - 284) < 1e-9
          && (fabs(rt.x1 - (BX(BTN_CAMERA) - 22 - 8)) < 1e-9 || fabs(rt.x0 - (BX(BTN_PREVWPN) + 22 + 8)) < 1e-9));
    CHECK(fabs((r2.x0 + r2.x1) * 0.5 - 284) < 1e-9 && r2.x0 == 8 && r2.x1 == 560);
  }
  Screen(844, 390, 47, 0, 47, 21, 1);
  CHECK(!K->aButtons[BTN_SAVE].bPill && K->aButtons[BTN_SAVE].r == 22 && K->aButtons[BTN_NEXTWPN].r == 22);
  /* NEXT, PREV from the left corner; MENU, LOAD, SAVE, the camera from the right; 22 pt apart edge to edge */
  CHECK(BX(BTN_NEXTWPN) == 47 + 24 && BX(BTN_PREVWPN) == 47 + 90 && BY(BTN_NEXTWPN) == 34);
  CHECK(BX(BTN_MENU) == 797 - 24 && BX(BTN_LOAD) == 797 - 90 && BX(BTN_SAVE) == 797 - 156 && BY(BTN_SAVE) == 34);
  CHECK(BX(BTN_CAMERA) == 797 - 222 && K->aButtons[BTN_CAMERA].r == 22 && !K->aButtons[BTN_CAMERA].bPill && BY(BTN_CAMERA) == 34);
  {
    IOSTouchRect rt, r2;
    IOSTouchCore_StatusRects(&rt, &r2);
    CHECK(rt.bValid && rt.x0 >= BX(BTN_PREVWPN) + 22 && rt.x1 <= BX(BTN_CAMERA) - 22 && r2.y0 >= 34 + 22);
    CHECK(rt.x1 - rt.x0 > 240 && fabs((rt.x0 + rt.x1) * 0.5 - 422) < 1e-9); /* (the camera icon alone) */
    /* the cheat icon showing: on the left, 22 pt right of PREV WPN; the text space stays centred */
    IOSTouchCore_Settings()->bShowCheat = 1;
    IOSTouchCore_Layout(844, 390, 47, 0, 47, 21);
    CHECK(BX(BTN_CHEAT) == BX(BTN_PREVWPN) + 66 && BY(BTN_CHEAT) == 34 && K->aButtons[BTN_CHEAT].r == 22);
    IOSTouchRect rt2, rt3;
    IOSTouchCore_StatusRects(&rt2, &r2);
    CHECK(rt2.x0 >= BX(BTN_CHEAT) + 22 + 8 - 1e-9 && fabs((rt2.x0 + rt2.x1) * 0.5 - 422) < 1e-9);
    IOSTouchCore_Settings()->bShowFps = 1;
    IOSTouchCore_Layout(844, 390, 47, 0, 47, 21);
    IOSTouchCore_StatusRects(&rt3, &r2);
    CHECK(rt3.x1 <= rt2.x1 && fabs((rt3.x0 + rt3.x1) * 0.5 - 422) < 1e-9 && rt3.x1 <= K->rFps.x0 - 8 + 1e-9);
    IOSTouchCore_Settings()->bShowFps = 0;
    IOSTouchCore_Settings()->bShowCheat = 0;
    IOSTouchCore_Layout(844, 390, 47, 0, 47, 21);
  }
  /* a touch up top moves or aims (no strip to keep clear) */
  Down(1, 500, 30);
  Move(1, 500, 60);
  CHECK(Read().bAim);
  Up(1, 500, 60);
  /* alive: a tap on the screen asks no restart */
  Down(2, 500, 250); Up(2, 500, 250);
  CHECK(Frame(0.016) == 0);
  /* dead: FIRE still presses FIRE (the game restarts the level on it), and asks no RESTART */
  _hud.bDead = 1;
  SetHud();
  Down(2, BX(BTN_FIRE), BY(BTN_FIRE));
  CHECK(Read().ulButtons & IOSTOUCH_FIRE);
  Up(2, BX(BTN_FIRE), BY(BTN_FIRE));
  CHECK(Frame(0.016) == 0);
  /* dead: a tap anywhere else (the aim area, the stick area, DUCK), however long: RESTART; no aim, no stick */
  {
    const double ax[3] = { 500, 150, BX(BTN_DUCK) }, ay[3] = { 250, 250, BY(BTN_DUCK) };
    for (int k = 0; k < 3; k++) {
      Down(2, ax[k], ay[k]);
      Move(2, ax[k] + 6, ay[k] - 5);
      IOSTouchInput in = Read();
      CHECK(!in.bAim && !K->bStickActive && !K->bAimStick && in.fMoveX == 0 && in.fMoveY == 0
            && !(in.ulButtons & (IOSTOUCH_DUCK | IOSTOUCH_FIRE)));
      Frames(k == 1 ? 1.0 : 0.1);
      Up(2, ax[k] + 6, ay[k] - 5);
      CHECK(Frame(0.016) == IOSTOUCH_REQ_RESTART);
    }
  }
  /* dead: a drag, a cancelled touch: nothing; the top row still works (SAVE: its screen) */
  Down(2, 500, 250); Move(2, 530, 250); Up(2, 500, 250);
  Down(3, 500, 250); Cancel(3, 500, 250);
  CHECK(Frame(0.016) == 0);
  Down(2, BX(BTN_SAVE), BY(BTN_SAVE)); Frames(0.1); Up(2, BX(BTN_SAVE), BY(BTN_SAVE));
  CHECK(Frame(0.016) == IOSTOUCH_REQ_SAVESCREEN);
  /* dead: a near miss beside a top-row button, or a tap on the status text: nothing */
  Down(2, BX(BTN_LOAD) - 30, BY(BTN_LOAD)); Up(2, BX(BTN_LOAD) - 30, BY(BTN_LOAD));
  Down(2, 422, BY(BTN_MENU)); Up(2, 422, BY(BTN_MENU));
  CHECK(Frame(0.016) == 0);
  /* dead: a tap that closes the open tray only closes it */
  Down(0, BX(BTN_MENU), BY(BTN_MENU)); Frames(0.6); Up(0, BX(BTN_MENU), BY(BTN_MENU));
  CHECK(K->bTrayOpen && Frame(0.016) == 0);
  Down(2, 500, 250); CHECK(!K->bTrayOpen); Up(2, 500, 250);
  CHECK(Frame(0.016) == 0);
  /* a finger down while dead, lifted after the revive: no restart */
  Down(2, 500, 250);
  _hud.bDead = 0;
  SetHud();
  Up(2, 500, 250);
  CHECK(Frame(0.016) == 0);
  /* switching out of full screen lays the strip out again */
  _hud = Hud(1038, 1);
  CHECK(IOSTouchCore_SetHud(&_hud) == 1);
  _bFull = 0;

  /* iPhone 14 as in rig/mock.py */
  Phone14();
  CHECK(fabs(BX(BTN_FIRE) - 737) < 0.5 && fabs(BY(BTN_FIRE) - 307) < 0.5);
  /* DUCK left of FIRE, EXECUTE straight above, 30 pt edge to edge (house IOSTOUCH_CLUSTER_GAP) */
  CHECK(fabs(BY(BTN_DUCK) - BY(BTN_FIRE)) < 1e-9 && fabs(Gap(BTN_FIRE, BTN_DUCK) - 30.0) < 1e-9 && BX(BTN_DUCK) < BX(BTN_FIRE));
  CHECK(fabs(BX(BTN_EXECUTE) - BX(BTN_FIRE)) < 1e-9 && fabs(Gap(BTN_FIRE, BTN_EXECUTE) - 30.0) < 1e-9 && BY(BTN_EXECUTE) < BY(BTN_FIRE));
  CHECK(fabs(BX(BTN_DUCK) - 636) < 0.5 && fabs(BY(BTN_EXECUTE) - 204) < 0.5);
  CHECK(fabs(BX(BTN_MENU) - 770) < 0.5 && fabs(BX(BTN_LOAD) - 715) < 0.5 && fabs(BX(BTN_SAVE) - 660) < 0.5);
  CHECK(fabs(K->fPillH - 27.5) < 0.6 && fabs(BY(BTN_MENU) - 16.25) < 0.5);
  CHECK(fabs(BX(BTN_PREVWPN) - BX(BTN_NEXTWPN) - 44) < 0.01 && fabs(K->aButtons[BTN_NEXTWPN].hw - 19) < 1e-9);
  /* in the gap (170..290 game px of 1038) */
  CHECK(BX(BTN_NEXTWPN) - 19 >= 170 * 844 / 1038.0 && BX(BTN_PREVWPN) + 19 <= 290 * 844 / 1038.0);
  /* cheat and camera right of the text, in the strip */
  CHECK(BX(BTN_CHEAT) - K->aButtons[BTN_CHEAT].r >= 640 * 844 / 1038.0 && fabs(BY(BTN_CAMERA) - BY(BTN_SAVE)) < 0.01);
  /* the FPS readout: in the second row while the status text is long; left of SAVE in the strip where there is room */
  CHECK(fabs((K->rFps.y0 + K->rFps.y1) * 0.5 - K->fRow2Y) < 1e-9);
  IOSTouchCore_Settings()->bShowFps = 0;
  OpenTrayAt();
  Tap(BTN_TRAY_FPS);
  CHECK(K->bShowFps && !K->bFpsInStrip && K->rFps.y0 > BY(BTN_SAVE));
  _hud.afTopText[2] = (float)(400.0 / 1038.0); /* a shorter status text */
  SetHud();
  CHECK(K->bFpsInStrip && fabs(K->rFps.x1 - (BX(BTN_SAVE) - 25 - IOSTOUCH_ROW_GAP)) < 1e-9
        && fabs((K->rFps.y0 + K->rFps.y1) * 0.5 - BY(BTN_SAVE)) < 1e-9 && BX(BTN_CHEAT) < K->rFps.x0
        && BX(BTN_CAMERA) - K->aButtons[BTN_CAMERA].r >= 400 * 844 / 1038.0);
  /* no gap: NEXT/PREV left of SAVE */
  Screen(844, 390, 47, 0, 47, 21, 0);
  CHECK(BX(BTN_PREVWPN) < BX(BTN_SAVE) && BX(BTN_PREVWPN) > BX(BTN_NEXTWPN));
  CHECK(BX(BTN_NEXTWPN) - 19 >= 640 * 844 / 1038.0 || BY(BTN_NEXTWPN) > BY(BTN_SAVE));
}

/* ------------------------------------------------------------ the full-screen top row, every combination */
static double EdgeL(int b) { return b < 0 ? K->rFps.x0 : BX(b) - K->aButtons[b].hw; }
static double EdgeR(int b) { return b < 0 ? K->rFps.x1 : BX(b) + K->aButtons[b].hw; }

static void TopRowCombos(const char *name, double W, double H, double inL, double inR, double inB, double gWant)
{
  _bFull = 1;
  Screen(W, H, inL, 0, inR, inB, 0);
  int bad = 0;
  double gMin = 1e9;
  for (int m = 0; m < 8; m++) {
    const int bCheat = m & 1, bCam = (m >> 1) & 1, bFps = (m >> 2) & 1;
    IOSTouchCore_Settings()->bShowCheat = bCheat;
    IOSTouchCore_Settings()->bShowCamera = bCam;
    IOSTouchCore_Settings()->bShowFps = bFps;
    _hud.bCheatOn = bCheat;
    IOSTouchCore_SetHud(&_hud);
    IOSTouchCore_Layout(W, H, inL, 0, inR, inB);
    const double g = K->fTopRowGap;
    gMin = fmin(gMin, g);
    /* the groups as they should be, in order from their corners (-1: the FPS readout) */
    int aL[5], nL = 0, aR[5], nR = 0;
    aL[nL++] = BTN_NEXTWPN; aL[nL++] = BTN_PREVWPN;
    if (bCheat) aL[nL++] = BTN_CHEAT;
    aR[nR++] = BTN_MENU; aR[nR++] = BTN_LOAD; aR[nR++] = BTN_SAVE;
    if (bFps) aR[nR++] = -1;
    if (bCam) aR[nR++] = BTN_CAMERA;
    if (fabs(EdgeL(aL[0]) - (inL > 8 ? inL : 8) - 2) > 1e-9 || fabs(EdgeR(aR[0]) - (W - (inR > 8 ? inR : 8)) + 2) > 1e-9) bad = 1;
    for (int i = 1; i < nL; i++) if (fabs(EdgeL(aL[i]) - EdgeR(aL[i - 1]) - g) > 1e-9) bad = 1;
    for (int i = 1; i < nR; i++) if (fabs(EdgeL(aR[i - 1]) - EdgeR(aR[i]) - g) > 1e-9) bad = 1;
    if (EdgeL(aR[nR - 1]) - EdgeR(aL[nL - 1]) < g - 1e-9) bad = 1;          /* (the groups never meet) */
    for (int i = 0; i < nL; i++) if (aL[i] >= 0 && (K->aButtons[aL[i]].r != 22 || BY(aL[i]) != BY(BTN_MENU) || !IOSTouchCore_IsShown(aL[i]))) bad = 1;
    for (int i = 0; i < nR; i++) if (aR[i] >= 0 && (K->aButtons[aR[i]].r != 22 || BY(aR[i]) != BY(BTN_MENU) || !IOSTouchCore_IsShown(aR[i]))) bad = 1;
    if (!bCheat && IOSTouchCore_IsShown(BTN_CHEAT)) bad = 1;
    if (!bCam && IOSTouchCore_IsShown(BTN_CAMERA)) bad = 1;
    /* the status text's space: centred on the screen, clear of all of them */
    IOSTouchRect rt, r2;
    IOSTouchCore_StatusRects(&rt, &r2);
    if (fabs((r2.x0 + r2.x1) * 0.5 - W * 0.5) > 1e-9) bad = 1;
    if (rt.bValid) {
      if (fabs((rt.x0 + rt.x1) * 0.5 - W * 0.5) > 1e-9) bad = 1;
      for (int i = 0; i < nL; i++) if (EdgeR(aL[i]) > rt.x0 - 8 + 1e-9 && EdgeL(aL[i]) < rt.x1) bad = 1;
      for (int i = 0; i < nR; i++) if (EdgeL(aR[i]) < rt.x1 + 8 - 1e-9 && EdgeR(aR[i]) > rt.x0) bad = 1;
    }
    if (bad) {
      printf("  %s: top row wrong with cheat %d camera %d fps %d (gap %.1f)\n", name, bCheat, bCam, bFps, g);
      break;
    }
    if (gWant > 0 && fabs(g - gWant) > 1e-9) {
      printf("  %s: gap %.1f, not %.0f\n", name, g, gWant);
      bad = 1;
      break;
    }
  }
  CHECK(!bad && gMin >= IOSTOUCH_TOPROW_GAP_MIN);
  if (!bad) printf("  top row %s: all 8 combinations ok (gap %.0f..22)\n", name, gMin);
  IOSTouchCore_Settings()->bShowCheat = IOSTouchCore_Settings()->bShowFps = 0;
  IOSTouchCore_Settings()->bShowCamera = 1;
  _bFull = 0;
}

static void TestTopRow(void)
{
  printf("full-screen top row\n");
  TopRowCombos("iPhone SE", 568, 320, 0, 0, 0, 0);
  TopRowCombos("iPhone 14", 844, 390, 47, 47, 21, 22);
  TopRowCombos("iPhone 16 Pro Max", 956, 440, 62, 62, 21, 22);
}

/* ------------------------------------------------------------ stick, aim */
static void TestStick(void)
{
  printf("stick and aim\n");
  Phone14();
  CHECK(!K->bStickActive);
  Down(1, 150, 250);
  CHECK(K->bStickActive && K->fStickOX == 150 && K->fStickOY == 250);
  Move(1, 150, 250 - 21); /* 35% up: walk (run starts at 60%) */
  IOSTouchInput in = Read();
  CHECK(in.fMoveY > 0.3f && in.fMoveY < 0.6f && fabsf(in.fMoveX) < 1e-4f && !(in.ulButtons & IOSTOUCH_RUN));
  Move(1, 150 + 80, 250); /* past the edge, right: run */
  in = Read();
  CHECK(fabsf(in.fMoveX - 1.0f) < 1e-4f && (in.ulButtons & IOSTOUCH_RUN));
  Move(1, 150, 250 + 52); /* 87% down: run */
  in = Read();
  CHECK(in.fMoveY < -0.99f && (in.ulButtons & IOSTOUCH_RUN));
  Move(1, 153, 252); /* dead zone */
  in = Read();
  CHECK(in.fMoveX == 0 && in.fMoveY == 0);
  Up(1, 153, 252);
  CHECK(!K->bStickActive);

  /* FIRE: held fires, a drag on it aims */
  Down(3, BX(BTN_FIRE), BY(BTN_FIRE));
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_FIRE);
  Move(3, BX(BTN_FIRE), BY(BTN_FIRE) - 20);
  in = Read();
  CHECK((in.ulButtons & IOSTOUCH_FIRE) && in.bAim && in.fAimY > 0.99f);
  Up(3, BX(BTN_FIRE), BY(BTN_FIRE) - 20);
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_FIRE));
  /* a FIRE tap quicker than a read: one read's press */
  Tap(BTN_FIRE);
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_FIRE);
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_FIRE));
  /* DUCK, EXECUTE (while it can do something) */
  _hud.bCanExecute = 1;
  SetHud();
  Down(4, BX(BTN_DUCK) + 30, BY(BTN_DUCK)); /* within the slop */
  Down(5, BX(BTN_EXECUTE), BY(BTN_EXECUTE));
  in = Read();
  CHECK((in.ulButtons & IOSTOUCH_DUCK) && (in.ulButtons & IOSTOUCH_EXECUTE));
  Up(4, 0, 0); Up(5, 0, 0);
  _hud.bCanExecute = 0;
  SetHud();
  /* a second finger on the left while the stick is down aims */
  Down(1, 100, 300);
  Down(2, 200, 300);
  Move(2, 200, 330);
  in = Read();
  CHECK(K->bStickActive && in.bAim && in.fAimY < -0.99f);
  Up(1, 0, 0); Up(2, 0, 0);
  /* a touch on the strip but off the pills does nothing */
  Down(1, 100, 10);
  Move(1, 160, 60);
  in = Read();
  CHECK(!K->bStickActive && !in.bAim);
  Up(1, 0, 0);
}

/* ------------------------------------------------------------ the aim stick */
static int Near(float a, double b) { return fabs(a - b) < 1e-4; }

static void TestAimStick(void)
{
  printf("aim stick\n");
  Phone14();
  const double ox = 550, oy = 250; /* (the aim area: right of the stick zone, clear of the buttons) */
  /* it appears where the thumb lands; there, no aim and no fire */
  Down(2, ox, oy);
  IOSTouchInput in = Read();
  CHECK(K->bAimStick && K->fAimStickOX == ox && K->fAimStickOY == oy && !K->bStickActive);
  CHECK(!in.bAim && !(in.ulButtons & IOSTOUCH_FIRE));
  /* the dead zone: no aim (the dude keeps facing) */
  Move(2, ox + 7, oy - 6);
  in = Read();
  CHECK(!in.bAim);
  /* a light push: aims the way the thumb is from the centre, no fire */
  Move(2, ox + 20, oy - 20);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 0.70711) && Near(in.fAimY, 0.70711) && !(in.ulButtons & IOSTOUCH_FIRE));
  /* the thumb held still: the aim stays, no drift */
  Frames(1.0);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 0.70711) && Near(in.fAimY, 0.70711));
  /* by position, not by motion: moving back towards the centre (still outside the dead zone) keeps the direction */
  Move(2, ox + 12, oy - 12);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 0.70711) && Near(in.fAimY, 0.70711));
  /* pushed to 80% of the radius: fires too (a tick); hysteresis down to 70% */
  const int ctTicks = K->ctAimFireTicks;
  Move(2, ox + 0.78 * IOSTOUCH_AIM_RADIUS, oy);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 1.0) && !(in.ulButtons & IOSTOUCH_FIRE));
  Move(2, ox + 0.81 * IOSTOUCH_AIM_RADIUS, oy);
  in = Read();
  CHECK((in.ulButtons & IOSTOUCH_FIRE) && K->bAimFiring && K->ctAimFireTicks == ctTicks + 1);
  Move(2, ox + 0.72 * IOSTOUCH_AIM_RADIUS, oy);
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_FIRE); /* (still: above 70%) */
  Move(2, ox + 0.68 * IOSTOUCH_AIM_RADIUS, oy);
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_FIRE) && in.bAim && !K->bAimFiring);
  Move(2, ox + 0.85 * IOSTOUCH_AIM_RADIUS, oy);
  CHECK(K->ctAimFireTicks == ctTicks + 2);
  /* beyond the radius: the knob stays on the edge, the direction follows, the centre stays put */
  Move(2, ox + 150, oy);
  in = Read();
  CHECK(Near(K->fAimStickX, 1.0) && Near(K->fAimStickY, 0.0) && Near(in.fAimX, 1.0) && (in.ulButtons & IOSTOUCH_FIRE));
  Move(2, ox, oy + 150);
  in = Read();
  CHECK(Near(K->fAimStickY, 1.0) && Near(in.fAimY, -1.0) && Near(in.fAimX, 0.0) && K->fAimStickOX == ox && K->fAimStickOY == oy);
  /* back to the centre: no aim, no fire */
  Move(2, ox + 3, oy + 2);
  in = Read();
  CHECK(!in.bAim && !(in.ulButtons & IOSTOUCH_FIRE));
  /* lift: the aim and the fire end, the stick goes */
  Move(2, ox + 100, oy);
  CHECK(Read().ulButtons & IOSTOUCH_FIRE);
  Up(2, ox + 100, oy);
  in = Read();
  CHECK(!in.bAim && !(in.ulButtons & IOSTOUCH_FIRE) && !K->bAimStick);
  /* FIRE's drags aim by position too (same dead zone); FIRE stays held */
  const double fx = BX(BTN_FIRE), fy = BY(BTN_FIRE);
  Down(3, fx, fy);
  Move(3, fx + 6, fy);
  in = Read();
  CHECK((in.ulButtons & IOSTOUCH_FIRE) && !in.bAim && !K->bAimStick);
  Move(3, fx, fy - 30);
  in = Read();
  CHECK((in.ulButtons & IOSTOUCH_FIRE) && in.bAim && Near(in.fAimY, 1.0));
  Move(3, fx, fy - 15); /* (moving down, still above where it landed: still up) */
  in = Read();
  CHECK(in.bAim && Near(in.fAimY, 1.0));
  Up(3, fx, fy - 15);
  in = Read();
  CHECK(!in.bAim);
  /* two fingers: the newest to aim wins; it lifting gives the aim back to the other */
  Down(2, ox, oy);
  Move(2, ox + 30, oy);          /* right */
  Down(4, 450, 150);
  Move(4, 420, 150);             /* left: the newest */
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, -1.0) && K->fAimStickOX == 450);
  Up(4, 420, 150);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 1.0) && K->bAimStick && K->fAimStickOX == ox);
  Up(2, ox + 30, oy);
  /* two sticks: the older pushed full (firing), the newer light: the newer has the aim
     and nothing fires (fire, aim and the drawn knob agree) */
  Down(2, ox, oy);
  Move(2, ox + 0.9 * IOSTOUCH_AIM_RADIUS, oy);
  CHECK(Read().ulButtons & IOSTOUCH_FIRE);
  Down(4, 450, 150);
  Move(4, 450, 150 - 20);       /* up, light */
  in = Read();
  CHECK(in.bAim && Near(in.fAimY, 1.0) && !(in.ulButtons & IOSTOUCH_FIRE) && !K->bAimFiring);
  /* the newer back in its dead zone: still the newer's (no aim), not handed back to the older */
  Move(4, 452, 150);
  in = Read();
  CHECK(!in.bAim && !(in.ulButtons & IOSTOUCH_FIRE));
  /* the newer lifts: the older has the aim (and its fire) again */
  Up(4, 452, 150);
  in = Read();
  CHECK(in.bAim && Near(in.fAimX, 1.0) && (in.ulButtons & IOSTOUCH_FIRE));
  Up(2, 0, 0);
  CHECK(!(Read().ulButtons & IOSTOUCH_FIRE));
  /* the move stick and the aim stick together */
  Down(1, 150, 250);
  Move(1, 150, 250 - 50);
  Down(2, ox, oy);
  Move(2, ox - 30, oy);
  in = Read();
  CHECK(in.fMoveY > 0.9f && in.bAim && Near(in.fAimX, -1.0) && K->bStickActive && K->bAimStick);
  Up(1, 0, 0); Up(2, 0, 0);
  /* the wheel opening lets go of the aim stick (no fire left held) */
  IOSTouchWeapons w;
  memset(&w, 0, sizeof(w));
  w.bValid = 1; w.ctWeapons = 2; w.abOwned[0] = w.abOwned[1] = 1; w.aiAmmo[0] = w.aiAmmo[1] = 5; w.iCurrent = 0;
  IOSTouchCore_SetWeapons(&w);
  Down(2, ox, oy);
  Move(2, ox + 55, oy);
  CHECK(Read().ulButtons & IOSTOUCH_FIRE);
  Down(5, BX(BTN_NEXTWPN), BY(BTN_NEXTWPN));
  Frames(0.5);
  in = Read();
  CHECK(K->bWheelOpen && !in.bAim && !(in.ulButtons & IOSTOUCH_FIRE) && !K->bAimStick);
  Up(5, 0, 0); Up(2, 0, 0);
}

/* ------------------------------------------------------------ the wheel's slice count changing (the cheat's Deathwad) */
static double PX(double x, double deg, double dist) { return x + dist * cos(deg * M_PI / 180.0); }
static double PY(double y, double deg, double dist) { return y - dist * sin(deg * M_PI / 180.0); }

static IOSTouchWeapons WeaponsN(int n)
{
  IOSTouchWeapons w;
  memset(&w, 0, sizeof(w));
  w.bValid = 1;
  w.ctWeapons = n;
  for (int i = 0; i < n; i++) {
    w.aiType[i] = 100 + i;
    w.abOwned[i] = 1;
    w.aiAmmo[i] = 10;
  }
  w.iCurrent = 0;
  return w;
}

static void TestWheelCount(void)
{
  printf("wheel slice count\n");
  Phone14();
  const int an[2] = { 13, 14 };
  for (int k = 0; k < 2; k++) {
    IOSTouchWeapons w = WeaponsN(an[k]);
    IOSTouchCore_SetWeapons(&w);
    const int n = IOSTouchCore_WheelSlices();
    const double wd = IOSTouchCore_WheelSliceWidth();
    int bEven = n == an[k] && fabs(wd - fmin(29.0, 322.0 / n)) < 1e-9;
    for (int i = 1; i < n; i++) bEven = bEven && fabs(IOSTouchCore_WheelSliceDeg(i - 1) - IOSTouchCore_WheelSliceDeg(i) - wd) < 1e-9;
    /* symmetric about straight up: the cancel gap centred at the bottom, no other gap */
    bEven = bEven && fabs((IOSTouchCore_WheelSliceDeg(0) + IOSTouchCore_WheelSliceDeg(n - 1)) * 0.5 - 90.0) < 1e-9;
    bEven = bEven && n * wd <= 322.0 + 1e-9;
    CHECK(bEven);
    printf("  %d slices of %.2f degrees, the gap %.1f\n", n, wd, 360.0 - n * wd);
  }
  /* open with 14, the game sends 13 (the cheat went off): the wheel closes, picking nothing */
  IOSTouchWeapons w14 = WeaponsN(14), w13 = WeaponsN(13);
  IOSTouchCore_SetWeapons(&w14);
  const double nx = BX(BTN_NEXTWPN), ny = BY(BTN_NEXTWPN);
  Down(0, nx, ny);
  Move(0, nx + 15, ny + 15);
  const double d13 = IOSTouchCore_WheelSliceDeg(13);
  Move(0, PX(nx, d13, 50), PY(ny, d13, 50));
  CHECK(K->bWheelOpen && IOSTouchCore_WheelPointed(NULL) == 13);
  IOSTouchCore_SetWeapons(&w14); /* (the same: stays open) */
  CHECK(K->bWheelOpen);
  IOSTouchCore_SetWeapons(&w13);
  CHECK(!K->bWheelOpen && !IOSTouchCore_HoldsGame());
  Up(0, PX(nx, d13, 50), PY(ny, d13, 50));
  IOSTouchInput in = Read();
  CHECK(in.iSelectWeapon == 0);
  /* opened again with 13: laid out for 13, its last slice picks the 13th weapon */
  Down(0, nx, ny);
  Move(0, nx + 15, ny + 15);
  const double d12 = IOSTouchCore_WheelSliceDeg(12);
  Move(0, PX(nx, d12, 50), PY(ny, d12, 50));
  CHECK(K->bWheelOpen && IOSTouchCore_WheelSlices() == 13 && IOSTouchCore_WheelPointed(NULL) == 12);
  Up(0, PX(nx, d12, 50), PY(ny, d12, 50));
  in = Read();
  CHECK(in.iSelectWeapon == 1 + 112);
  /* 13 -> 14 while open: closes too */
  Down(0, nx, ny);
  Move(0, nx + 15, ny + 15);
  CHECK(K->bWheelOpen);
  IOSTouchCore_SetWeapons(&w14);
  CHECK(!K->bWheelOpen);
  Up(0, nx + 15, ny + 15);
  CHECK(Read().iSelectWeapon == 0);
}

/* ------------------------------------------------------------ the crosshair */
static void TestCrosshair(void)
{
  printf("crosshair\n");
  Phone14();
  double x = -1, y = -1;
  CHECK(!IOSTouchCore_CrosshairShows(&x, &y)); /* (the game hasn't said) */
  _hud.bCrosshair = 1;
  _hud.fCrossX = 0.25f;
  _hud.fCrossY = 0.5f;
  SetHud();
  CHECK(IOSTouchCore_CrosshairShows(&x, &y) && fabs(x - 211) < 1e-4 && fabs(y - 195) < 1e-4);
  _hud.fCrossX = 0.75f; /* (it follows the game every frame) */
  SetHud();
  CHECK(IOSTouchCore_CrosshairShows(&x, &y) && fabs(x - 633) < 1e-4);
  _hud.fCrossX = 1.5f; /* off the screen */
  SetHud();
  CHECK(!IOSTouchCore_CrosshairShows(NULL, NULL));
  _hud.fCrossX = 0.5f;
  SetHud();
  /* the wheel open: hidden; closed: back */
  IOSTouchWeapons w = WeaponsN(13);
  IOSTouchCore_SetWeapons(&w);
  Down(0, BX(BTN_NEXTWPN), BY(BTN_NEXTWPN));
  Move(0, BX(BTN_NEXTWPN) + 15, BY(BTN_NEXTWPN) + 15);
  CHECK(K->bWheelOpen && !IOSTouchCore_CrosshairShows(NULL, NULL));
  Up(0, BX(BTN_NEXTWPN), BY(BTN_NEXTWPN));
  CHECK(!K->bWheelOpen && IOSTouchCore_CrosshairShows(NULL, NULL));
  /* the level list open: hidden */
  IOSTouchCore_SetLevels((const char *const[]){ "Hwy" }, 1);
  _hud.bCheatOn = 1;
  SetHud();
  OpenTrayAt();
  Tap(BTN_TRAY_LEVEL);
  CHECK(K->bLevelListOpen && !IOSTouchCore_CrosshairShows(NULL, NULL));
  IOSTouchCore_CloseLevelList();
  CHECK(IOSTouchCore_CrosshairShows(NULL, NULL));
  _hud.bCheatOn = 0;
  /* the game says no; other modes */
  _hud.bCrosshair = 0;
  SetHud();
  CHECK(!IOSTouchCore_CrosshairShows(NULL, NULL));
  _hud.bCrosshair = 1;
  SetHud();
  IOSTouchCore_SetMode(IOSTOUCH_MENU, _now);
  CHECK(!IOSTouchCore_CrosshairShows(NULL, NULL));
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  CHECK(!IOSTouchCore_CrosshairShows(NULL, NULL));
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  CHECK(IOSTouchCore_CrosshairShows(NULL, NULL));
  /* it never takes a touch: a touch on it is the aim stick's (or whatever is there) */
  CHECK(IOSTouchCore_CrosshairShows(&x, &y) && IOSTouchCore_ButtonAt(x, y) < 0);
  /* the crosshair mode: FIXED shows it where the game says; OFF never, whatever the game sends */
  CHECK(IOSTouchCore_CrosshairMode() == IOSTOUCH_CROSS_TARGET);
  IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_FIXED;
  CHECK(IOSTouchCore_CrosshairShows(&x, &y) && fabs(x - 422) < 1e-4);
  IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_OFF;
  CHECK(!IOSTouchCore_CrosshairShows(&x, &y));
  OpenTrayAt();
  Tap(BTN_TRAY_AIM); /* (its panel; MODE's TARGET chip: back) */
  {
    const IOSTouchRect c = IOSTouchCore_AimChipRect(AIMROW_MODE, IOSTOUCH_CROSS_TARGET);
    Down(0, (c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5);
    Up(0, (c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5);
  }
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_TARGET && IOSTouchCore_CrosshairShows(NULL, NULL));
  Down(0, 400, 200); Up(0, 400, 200); /* (closes the tray) */
  _hud.bCrosshair = 0;
  SetHud();
}

/* ------------------------------------------------------------ EXECUTE, only while it can */
static void TestExecute(void)
{
  printf("execute\n");
  Phone14();
  const double ex = BX(BTN_EXECUTE), ey = BY(BTN_EXECUTE);
  const double dx = BX(BTN_DUCK), fx = BX(BTN_FIRE), fr = K->aButtons[BTN_FIRE].r, dr = K->aButtons[BTN_DUCK].r;
  /* hidden while it can't; a touch on its spot is the aim stick's, not EXECUTE */
  CHECK(!IOSTouchCore_IsShown(BTN_EXECUTE) && IOSTouchCore_ButtonAt(ex, ey) != BTN_EXECUTE);
  Down(0, ex, ey);
  Move(0, ex, ey - 30);
  IOSTouchInput in = Read();
  CHECK(K->bAimStick && in.bAim && Near(in.fAimY, 1.0) && !(in.ulButtons & IOSTOUCH_EXECUTE));
  /* ...even when it shows meanwhile (the touch stays what it began as) */
  _hud.bCanExecute = 1;
  SetHud();
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_EXECUTE) && in.bAim);
  Up(0, ex, ey - 30);
  /* shown: same place and size; DUCK and FIRE unmoved */
  CHECK(IOSTouchCore_IsShown(BTN_EXECUTE) && BX(BTN_EXECUTE) == ex && BY(BTN_EXECUTE) == ey && K->aButtons[BTN_EXECUTE].r == 31);
  CHECK(BX(BTN_DUCK) == dx && BX(BTN_FIRE) == fx && K->aButtons[BTN_FIRE].r == fr && K->aButtons[BTN_DUCK].r == dr);
  /* held as it stops being possible (the execution began): stays shown and pressed until the lift */
  Down(1, ex, ey);
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_EXECUTE);
  _hud.bCanExecute = 0;
  SetHud();
  Frames(0.5);
  in = Read();
  CHECK(IOSTouchCore_IsShown(BTN_EXECUTE) && IOSTouchCore_IsLit(BTN_EXECUTE) && (in.ulButtons & IOSTOUCH_EXECUTE));
  Up(1, ex, ey);
  in = Read();
  CHECK(!IOSTouchCore_IsShown(BTN_EXECUTE) && !(in.ulButtons & IOSTOUCH_EXECUTE));
  /* a quick tap while it can: one read's press */
  _hud.bCanExecute = 1;
  SetHud();
  Down(1, ex, ey); Up(1, ex, ey);
  _hud.bCanExecute = 0;
  SetHud();
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_EXECUTE);
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_EXECUTE));
  /* dead: unchanged (a tap on its spot restarts) */
  _hud.bDead = 1;
  _hud.bCanExecute = 1;
  SetHud();
  Down(2, ex, ey); Up(2, ex, ey);
  CHECK(Frame(0.016) == IOSTOUCH_REQ_RESTART);
  _hud.bDead = 0;
  _hud.bCanExecute = 0;
  SetHud();
}

/* ------------------------------------------------------------ the game's menus: BACK */
static void TestMenuBack(void)
{
  printf("menus: BACK\n");
  const double aW[3] = { 568, 844, 956 }, aH[3] = { 320, 390, 440 }, aIn[3] = { 0, 47, 62 }, aB[3] = { 0, 21, 21 };
  for (int k = 0; k < 3; k++) {
    Screen(aW[k], aH[k], aIn[k], 0, aIn[k], aB[k], 1);
    IOSTouchCore_SetMode(IOSTOUCH_MENU, _now);
    /* only BACK shows, 44 pt round, top left inside the safe area (where NEXT WPN sits in full-screen play) */
    int ctShown = 0;
    for (int b = 0; b < BTN_COUNT; b++) ctShown += IOSTouchCore_IsShown(b);
    const double left = aIn[k] > 8 ? aIn[k] : 8;
    CHECK(ctShown == 1 && IOSTouchCore_IsShown(BTN_BACK) && K->aButtons[BTN_BACK].r == 22 && !K->aButtons[BTN_BACK].bPill);
    CHECK(BX(BTN_BACK) == left + 24 && BY(BTN_BACK) == 34 && ButtonInside(BTN_BACK, aIn[k], 0, aW[k] - aIn[k], aH[k] - aB[k]));
  }
  Phone14();
  IOSTouchCore_SetMode(IOSTOUCH_MENU, _now);
  const double bx = BX(BTN_BACK), by = BY(BTN_BACK);
  /* the overlay takes touches on BACK (with the usual 6 pt) and nowhere else: those are SDL's clicks */
  CHECK(IOSTouchCore_TakesTouchAt(bx, by) && IOSTouchCore_TakesTouchAt(bx + 26, by));
  CHECK(!IOSTouchCore_TakesTouchAt(bx + 40, by) && !IOSTouchCore_TakesTouchAt(422, 195) && !IOSTouchCore_TakesTouchAt(BX(BTN_FIRE), BY(BTN_FIRE))
        && !IOSTouchCore_TakesTouchAt(150, 250));
  /* a tap on BACK, however long: REQ_BACK, once */
  Down(0, bx, by);
  CHECK(IOSTouchCore_IsLit(BTN_BACK));
  unsigned int ul = Frames(0.6);
  Up(0, bx + 3, by + 2);
  ul |= Frame(0.016) | Frames(0.2);
  CHECK(ul == IOSTOUCH_REQ_BACK);
  /* slid off, or 10 pt and back, or cancelled: nothing */
  Down(0, bx, by); Move(0, bx + 60, by + 40); Up(0, bx + 60, by + 40);
  Down(0, bx, by); Move(0, bx + 12, by); Move(0, bx, by); Up(0, bx, by);
  Down(0, bx, by); Cancel(0, bx, by);
  CHECK(Frames(0.1) == 0);
  /* touches elsewhere (should one come) do nothing in the overlay: no stick, no aim, no input, no request */
  Down(1, 150, 250); Move(1, 150, 200);
  Down(2, 550, 250); Move(2, 600, 250);
  IOSTouchInput in = Read();
  CHECK(!K->bStickActive && !K->bAimStick && !in.bAim && in.ulButtons == 0 && in.fMoveX == 0 && in.fMoveY == 0);
  Up(1, 150, 200); Up(2, 600, 250);
  CHECK(Frames(0.1) == 0);
  /* out of the menus: BACK goes (play: the play buttons again; hidden: nothing, the overlay takes no touch) */
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  CHECK(!IOSTouchCore_IsShown(BTN_BACK) && IOSTouchCore_IsShown(BTN_FIRE) && IOSTouchCore_ButtonAt(bx, by) != BTN_BACK);
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  CHECK(!IOSTouchCore_IsShown(BTN_BACK) && !IOSTouchCore_TakesTouchAt(bx, by));
  /* BACK held as the menu closes: no request after */
  IOSTouchCore_SetMode(IOSTOUCH_MENU, _now);
  Down(0, bx, by);
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  Up(0, bx, by);
  CHECK(Frames(0.1) == 0);
  /* never in play */
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  Down(0, bx, by); Up(0, bx, by);
  CHECK(!(Frames(0.1) & IOSTOUCH_REQ_BACK));
}

/* ------------------------------------------------------------ SAVE, LOAD, MENU */
static void TestSaveLoad(void)
{
  printf("save, load, menu\n");
  for (int k = 0; k < 2; k++) {
    const int b = k ? BTN_LOAD : BTN_SAVE;
    const unsigned int screen = k ? IOSTOUCH_REQ_LOADSCREEN : IOSTOUCH_REQ_SAVESCREEN;
    const unsigned int quick = k ? IOSTOUCH_REQ_QUICKLOAD : IOSTOUCH_REQ_QUICKSAVE;
    Phone14();
    /* tap */
    Down(0, BX(b), BY(b));
    unsigned int ul = Frames(0.1);
    Up(0, BX(b), BY(b));
    ul |= Frame(1.0 / 60);
    CHECK(ul == screen);
    /* held: once, with the finger down */
    Down(0, BX(b), BY(b));
    ul = Frames(0.2);
    CHECK(ul == 0 && (k ? K->fLoadRing : K->fSaveRing) > 0.5f);
    ul = Frames(0.2);
    CHECK(ul == quick);
    ul = Frames(0.5);
    Up(0, BX(b), BY(b));
    ul |= Frames(0.1);
    CHECK(ul == 0);
    /* slid off: nothing, even back on */
    Down(0, BX(b), BY(b));
    Frames(0.1);
    Move(0, BX(b), BY(b) + 40);
    Move(0, BX(b), BY(b));
    ul = Frames(0.5);
    Up(0, BX(b), BY(b));
    ul |= Frames(0.1);
    CHECK(ul == 0);
  }
  /* both held: one, SAVE */
  Phone14();
  Down(0, BX(BTN_LOAD), BY(BTN_LOAD));
  Down(1, BX(BTN_SAVE), BY(BTN_SAVE));
  unsigned int ul = Frames(0.5);
  CHECK(ul == IOSTOUCH_REQ_QUICKSAVE);
  Up(0, 0, 0); Up(1, 0, 0);

  /* MENU tap / hold */
  Phone14();
  Down(0, BX(BTN_MENU), BY(BTN_MENU));
  ul = Frames(0.2);
  Up(0, BX(BTN_MENU), BY(BTN_MENU));
  ul |= Frame(0.016);
  CHECK(ul == IOSTOUCH_REQ_MENU && !K->bTrayOpen);
  Down(0, BX(BTN_MENU), BY(BTN_MENU));
  ul = Frames(0.6);
  CHECK(K->bTrayOpen);
  Up(0, BX(BTN_MENU), BY(BTN_MENU));
  ul |= Frame(0.016);
  CHECK(ul == 0 && K->bTrayOpen);
  /* a touch elsewhere closes it */
  Down(0, 400, 200);
  CHECK(!K->bTrayOpen);
  Up(0, 400, 200);
  /* MENU slid off before the hold: neither */
  Down(0, BX(BTN_MENU), BY(BTN_MENU));
  Move(0, BX(BTN_MENU) - 60, BY(BTN_MENU) + 60);
  ul = Frames(0.6);
  Up(0, BX(BTN_MENU) - 60, BY(BTN_MENU) + 60);
  ul |= Frame(0.016);
  CHECK(ul == 0 && !K->bTrayOpen);
  /* hold MENU and slide onto a tray button: it acts */
  Down(0, BX(BTN_MENU), BY(BTN_MENU));
  Frames(0.6);
  Move(0, BX(BTN_TRAY_FPS), BY(BTN_TRAY_FPS));
  CHECK(IOSTouchCore_IsLit(BTN_TRAY_FPS));
  Up(0, BX(BTN_TRAY_FPS), BY(BTN_TRAY_FPS));
  CHECK(K->bShowFps && !K->bTrayOpen);
}

/* ------------------------------------------------------------ the tray */
static void OpenTray(void)
{
  Down(9, BX(BTN_MENU), BY(BTN_MENU));
  Frames(0.6);
  Up(9, BX(BTN_MENU), BY(BTN_MENU));
}

static void OpenTrayAt(void) { OpenTray(); }

static void TestTray(void)
{
  printf("tray\n");
  Phone14();
  OpenTray();
  CHECK(K->bTrayOpen);
  CHECK(IOSTouchCore_IsShown(BTN_TRAY_FPS) && IOSTouchCore_IsShown(BTN_TRAY_KEYS) && IOSTouchCore_IsShown(BTN_TRAY_CHEAT)
        && IOSTouchCore_IsShown(BTN_TRAY_CAMERA) && IOSTouchCore_IsShown(BTN_TRAY_AIM));
  IOSTouchCore_SetLevels((const char *const[]){ "Hwy", "Mine", "Ctrl" }, 3);
  CHECK(!IOSTouchCore_IsShown(BTN_TRAY_LEVEL));
  /* CHEAT, CAMERA, AIM, FPS, keyboard (under MENU), 50 apart, one row (no SLOW) */
  CHECK(fabs(BX(BTN_TRAY_CAMERA) - BX(BTN_TRAY_CHEAT) - 50) < 1e-6
        && fabs(BX(BTN_TRAY_AIM) - BX(BTN_TRAY_CAMERA) - 50) < 1e-6 && fabs(BX(BTN_TRAY_FPS) - BX(BTN_TRAY_AIM) - 50) < 1e-6
        && fabs(BX(BTN_TRAY_KEYS) - BX(BTN_TRAY_FPS) - 50) < 1e-6);
  CHECK(fabs(BX(BTN_TRAY_KEYS) - BX(BTN_MENU)) < 1e-6 && K->ctTrayRows == 1);
  for (int b = BTN_TRAY_CHEAT; b <= BTN_TRAY_LAST; b++) CHECK(BY(b) == BY(BTN_TRAY_CHEAT));
  const double xCheat = BX(BTN_TRAY_CHEAT), xAim = BX(BTN_TRAY_AIM);
  /* AIM's label: the mode; gold unless off (its panel: TestAimPanel) */
  {
    char ab[32];
    CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_TARGET && IOSTouchCore_CrosshairMode() == IOSTOUCH_CROSS_TARGET);
    CHECK(IOSTouchCore_IsOn(BTN_TRAY_AIM) && strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nTARGET") == 0);
    IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_FIXED;
    CHECK(IOSTouchCore_IsOn(BTN_TRAY_AIM) && strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nFIXED") == 0);
    IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_OFF;
    CHECK(!IOSTouchCore_IsOn(BTN_TRAY_AIM) && strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nOFF") == 0);
    IOSTouchCore_Settings()->iCrosshairMode = 7; /* (a bad saved value reads as the default) */
    CHECK(IOSTouchCore_CrosshairMode() == IOSTOUCH_CROSS_TARGET && strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nTARGET") == 0);
    IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_TARGET;
    CHECK(BX(BTN_TRAY_AIM) == xAim && BX(BTN_TRAY_CHEAT) == xCheat);
  }
  /* CHEAT: shows the icon and asks the cheat on */
  Tap(BTN_TRAY_CHEAT);
  CHECK(K->bShowCheat && (Frame(0.016) & IOSTOUCH_REQ_CHEAT));
  CHECK(!IOSTouchCore_IsOn(BTN_TRAY_CHEAT)); /* (gold only once the game has it on) */
  _hud.bCheatOn = 1;
  SetHud();
  CHECK(IOSTouchCore_IsOn(BTN_TRAY_CHEAT));
  CHECK(IOSTouchCore_IsShown(BTN_TRAY_LEVEL));
  /* LEVEL comes in at the left end: the rest stay put (no FOLLOW, no SLOW) */
  CHECK(fabs(BX(BTN_TRAY_CHEAT) - BX(BTN_TRAY_LEVEL) - 50) < 1e-6
        && BX(BTN_TRAY_CHEAT) == xCheat && BX(BTN_TRAY_AIM) == xAim && fabs(BX(BTN_TRAY_KEYS) - BX(BTN_MENU)) < 1e-6);
  CHECK(IOSTouchCore_IsShown(BTN_CHEAT));
  /* the cheat icon toggles */
  Down(0, 400, 200); Up(0, 400, 200); /* (closes the tray) */
  Tap(BTN_CHEAT);
  CHECK(Frame(0.016) == IOSTOUCH_REQ_CHEAT);
  /* LEVEL opens the list; the game holds still; a pick comes once */
  OpenTray();
  Tap(BTN_TRAY_LEVEL);
  CHECK(K->bLevelListOpen && !K->bTrayOpen && IOSTouchCore_HoldsGame());
  CHECK((Frame(0.016) & IOSTOUCH_REQ_LEVEL) && strcmp(IOSTouchCore_LevelName(1), "Mine") == 0);
  IOSTouchCore_PickLevel(2);
  CHECK(!K->bLevelListOpen && IOSTouchCore_TakeLevelPick() == 2 && IOSTouchCore_TakeLevelPick() == -1);
  OpenTray();
  Tap(BTN_TRAY_LEVEL);
  Down(0, 20, 300); /* a touch off the list closes it */
  CHECK(!K->bLevelListOpen && IOSTouchCore_TakeLevelPick() == -1);
  Up(0, 20, 300);
  /* keyboard: asks, closes */
  OpenTray();
  Tap(BTN_TRAY_KEYS);
  CHECK(Frame(0.016) == IOSTOUCH_REQ_KEYBOARD);
  /* cheat off: LEVEL goes */
  _hud.bCheatOn = 0;
  SetHud();
  OpenTray();
  CHECK(!IOSTouchCore_IsShown(BTN_TRAY_LEVEL));
  /* CHEAT tapped again hides the icon (the cheat is off: no request) */
  Tap(BTN_TRAY_CHEAT);
  CHECK(!K->bShowCheat && Frame(0.016) == 0);
  /* CAMERA: tap hides / shows the icon (held: nothing more) */
  CHECK(K->bShowCamera);
  Tap(BTN_TRAY_CAMERA);
  CHECK(!K->bShowCamera && !IOSTouchCore_IsShown(BTN_CAMERA) && K->bTrayOpen);
  Tap(BTN_TRAY_CAMERA);
  CHECK(K->bShowCamera);
  Down(0, BX(BTN_TRAY_CAMERA), BY(BTN_TRAY_CAMERA));
  Frames(0.8);
  Up(0, BX(BTN_TRAY_CAMERA), BY(BTN_TRAY_CAMERA));
  CHECK(!K->bShowCamera && K->bTrayOpen && Frame(0.016) == 0);
  /* the mode survives everything but a fresh launch, which starts at TARGET */
  IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_FIXED;
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  CHECK(IOSTouchCore_CrosshairMode() == IOSTOUCH_CROSS_FIXED);
  Phone14();
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_TARGET);
}

/* ------------------------------------------------------------ the wheel */
static IOSTouchWeapons Weapons(void)
{
  static const char *names[] = { "Machine Gun", "Shotgun", "Spray Cannon", "Grenades", "Missiles", "Heatseekers",
                                 "Molotovs", "Napalm", "Flamer", "Mines", "Deathwad" };
  IOSTouchWeapons w;
  memset(&w, 0, sizeof(w));
  w.bValid = 1;
  w.ctWeapons = 11;
  for (int i = 0; i < 11; i++) {
    w.aiType[i] = 10 + i;
    w.apszName[i] = names[i];
    w.abOwned[i] = i < 8;
    w.aiAmmo[i] = (i == 3) ? 0 : 20 + i;
  }
  w.aiAmmo[0] = -1;
  w.iCurrent = 0;
  return w;
}

/* A point dist out from (x,y) at deg (counter-clockwise from right, screen up +) */

static void TestWheel(void)
{
  printf("weapon wheel\n");
  Phone14();
  IOSTouchWeapons w = Weapons();
  IOSTouchCore_SetWeapons(&w);
  const double nx = BX(BTN_NEXTWPN), ny = BY(BTN_NEXTWPN);
  /* quick tap: one NEXT */
  Down(0, nx, ny);
  Frames(0.1);
  Up(0, nx, ny);
  IOSTouchInput in = Read();
  CHECK((in.ulButtons & IOSTOUCH_NEXTWEAPON) && !K->bWheelOpen);
  in = Read();
  CHECK(!(in.ulButtons & IOSTOUCH_NEXTWEAPON));
  /* PREV tap */
  Tap(BTN_PREVWPN);
  in = Read();
  CHECK(in.ulButtons & IOSTOUCH_PREVWEAPON);
  /* slid 10 pt: opens at once; the game holds still */
  Down(0, nx, ny);
  Move(0, nx + 6, ny + 6);
  CHECK(!K->bWheelOpen);
  Move(0, nx + 8, ny + 8);
  CHECK(K->bWheelOpen && IOSTouchCore_HoldsGame());
  /* slide toward slice 2 (Spray Cannon) and lift: picked */
  const double d2 = IOSTouchCore_WheelSliceDeg(2);
  Move(0, PX(nx, d2, 40), PY(ny, d2, 40));
  int bCancel = 0;
  CHECK(IOSTouchCore_WheelPointed(&bCancel) == 2 && !bCancel && K->ctWheelTicks > 0);
  const char *title, *hint;
  int count;
  IOSTouchCore_WheelMiddle(&title, &count, &hint);
  CHECK(strcmp(title, "Spray Cannon") == 0 && count == 22 && strcmp(hint, "lift to select") == 0);
  CHECK(strcmp(IOSTouchCore_WheelSliceName(10), "Deathwad") == 0 && strcmp(IOSTouchCore_WheelSliceName(11), "") == 0);
  Up(0, PX(nx, d2, 40), PY(ny, d2, 40));
  CHECK(!K->bWheelOpen && !IOSTouchCore_HoldsGame());
  in = Read();
  CHECK(in.iSelectWeapon == 1 + 12 && !(in.ulButtons & (IOSTOUCH_NEXTWEAPON | IOSTOUCH_PREVWEAPON)));
  in = Read();
  CHECK(in.iSelectWeapon == 0);
  /* the gap at the bottom cancels */
  Down(0, nx, ny);
  Move(0, nx, ny + 12);
  Move(0, nx, ny + 50);
  CHECK(IOSTouchCore_WheelPointed(&bCancel) == IOSTOUCH_WHEEL_CANCEL && bCancel);
  IOSTouchCore_WheelMiddle(&title, &count, &hint);
  CHECK(strcmp(hint, "lift to cancel") == 0);
  Up(0, nx, ny + 50);
  in = Read();
  CHECK(!K->bWheelOpen && in.iSelectWeapon == 0);
  /* slide back into the dead zone and lift: open to tap; tap a slice */
  Down(0, nx, ny);
  Move(0, nx + 11, ny); /* (open, still in the 14 pt dead zone) */
  Up(0, nx + 11, ny);
  CHECK(K->bWheelOpen && K->bWheelTapMode);
  const double d5 = IOSTouchCore_WheelSliceDeg(5);
  const double rr = (K->fWheelR0 + K->fWheelR1) * 0.5;
  Down(1, PX(K->fWheelCX, d5, rr), PY(K->fWheelCY, d5, rr));
  Up(1, PX(K->fWheelCX, d5, rr), PY(K->fWheelCY, d5, rr));
  in = Read();
  CHECK(!K->bWheelOpen && in.iSelectWeapon == 1 + 15);
  /* hold 0.3 s: open to tap; a no-ammo slice stays open, not found too, then elsewhere closes */
  Down(0, nx, ny);
  Frames(0.2);
  CHECK(!K->bWheelOpen && K->afWheelRing[0] > 0.3f);
  Frames(0.2);
  CHECK(K->bWheelOpen && K->bWheelTapMode);
  Up(0, nx, ny);
  CHECK(K->bWheelOpen);
  const double d3 = IOSTouchCore_WheelSliceDeg(3); /* grenades: no ammo */
  Down(1, PX(K->fWheelCX, d3, rr), PY(K->fWheelCY, d3, rr));
  IOSTouchCore_WheelMiddle(&title, &count, &hint);
  CHECK(strcmp(hint, "no ammo") == 0 && count == 0);
  Up(1, PX(K->fWheelCX, d3, rr), PY(K->fWheelCY, d3, rr));
  CHECK(K->bWheelOpen);
  CHECK(IOSTouchCore_WheelSliceState(9) == WSTATE_NOTFOUND && IOSTouchCore_WheelSliceCount(9) == -1);
  Down(1, K->fWheelCX, K->fWheelCY); /* the middle */
  Up(1, K->fWheelCX, K->fWheelCY);
  in = Read();
  CHECK(!K->bWheelOpen && in.iSelectWeapon == 0);
  /* slices: 11 of 29 degrees, the gap at the bottom */
  CHECK(fabs(IOSTouchCore_WheelSliceWidth() - 29.0) < 1e-9);
  w.ctWeapons = 16;
  IOSTouchCore_SetWeapons(&w);
  CHECK(fabs(IOSTouchCore_WheelSliceWidth() - 322.0 / 16) < 1e-9);
  /* the wheel closes, picking nothing, when the dude can't change weapon */
  Down(0, nx, ny);
  Move(0, nx + 20, ny);
  CHECK(K->bWheelOpen);
  w.bValid = 0;
  IOSTouchCore_SetWeapons(&w);
  CHECK(!K->bWheelOpen);
  Up(0, nx + 20, ny);
  in = Read();
  CHECK(in.iSelectWeapon == 0);
  /* the opener taken away by iOS: open to tap */
  w.bValid = 1;
  IOSTouchCore_SetWeapons(&w);
  Down(0, nx, ny);
  Move(0, nx + 20, ny);
  Cancel(0, nx + 20, ny);
  CHECK(K->bWheelOpen && K->bWheelTapMode);
  Down(1, K->fWheelCX, K->fWheelCY); Up(1, K->fWheelCX, K->fWheelCY);
  CHECK(!K->bWheelOpen);
  /* a mode change closes it */
  w.bValid = 1;
  IOSTouchCore_SetWeapons(&w);
  Down(0, nx, ny);
  Move(0, nx + 20, ny);
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  CHECK(!K->bWheelOpen);
}

/* ------------------------------------------------------------ the camera */
static void TestCamera(void)
{
  printf("camera\n");
  Phone14();
  const double cx = BX(BTN_CAMERA), cy = BY(BTN_CAMERA);
  CHECK(IOSTouchCore_IsShown(BTN_CAMERA));
  /* tap: a photo */
  Down(0, cx, cy);
  unsigned int ul = Frames(0.1);
  Up(0, cx, cy);
  ul |= Frame(0.016);
  CHECK(ul == IOSTOUCH_REQ_PHOTO);
  /* a long press: still one photo (as it lifts), nothing while held; the game never holds still for it */
  Down(0, cx, cy);
  ul = Frames(2.0);
  CHECK(ul == 0 && !IOSTouchCore_HoldsGame() && IOSTouchCore_IsShown(BTN_FIRE));
  Move(0, cx + 4, cy + 3); /* (a little wobble is still a tap) */
  Up(0, cx + 4, cy + 3);
  ul = Frame(0.016) | Frames(0.5);
  CHECK(ul == IOSTOUCH_REQ_PHOTO);
  /* slid 10 pt and back: nothing */
  Down(0, cx, cy);
  Move(0, cx + 12, cy);
  Move(0, cx, cy);
  Up(0, cx, cy);
  CHECK(Frames(0.1) == 0);
  /* iOS took the touch away: nothing */
  Down(0, cx, cy);
  Cancel(0, cx, cy);
  CHECK(Frames(0.1) == 0);
  /* slides (any way) do nothing: no burst, no zoom-out, no slow motion */
  const double adx[4] = { 15, -15, 0, 0 }, ady[4] = { 0, 0, 40, -20 };
  for (int k = 0; k < 4; k++) {
    Down(0, cx, cy);
    Move(0, cx + adx[k], cy + ady[k]);
    ul = Frames(0.8);
    Up(0, cx + adx[k], cy + ady[k]);
    ul |= Frame(0.016);
    CHECK(ul == 0 && !IOSTouchCore_HoldsGame());
  }
  /* a camera tap on a mode change's far side asks nothing more */
  Down(0, cx, cy);
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  Up(0, cx, cy);
  CHECK(Frames(0.1) == 0);
  /* the camera hidden: nothing there */
  Phone14();
  IOSTouchCore_Settings()->bShowCamera = 0;
  CHECK(IOSTouchCore_ButtonAt(cx, cy) != BTN_CAMERA);
}

/* ------------------------------------------------------------ AIM's panel */
static void TapAt(double x, double y)
{
  Down(1, x, y);
  Frame(0.05);
  Up(1, x, y);
}
static void TapChip(int row, int chip)
{
  const IOSTouchRect c = IOSTouchCore_AimChipRect(row, chip);
  TapAt((c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5);
}
static void TapRowName(int row)
{
  const IOSTouchRect n = IOSTouchCore_AimRowNameRect(row);
  TapAt(n.x0 + 30, (n.y0 + n.y1) * 0.5);
}

static int PanelLooksRight(double W, double H, double inL, double inR, double inB)
{
  const IOSTouchRect *r = &K->rAimPanel;
  const IOSTouchRect *t = &K->arTrayBack[K->ctTrayRows - 1];
  int ok = r->bValid && fabs(r->x1 - K->arTrayBack[0].x1) < 1e-6 && r->y0 >= t->y1 + 1e-6;
  ok = ok && r->x0 >= fmax(inL, 8.0) - 1e-6 && r->x1 <= W - fmax(inR, 8.0) + 1e-6 && r->y1 <= H - fmax(inB, 8.0);
  int ctRows = 0;
  for (int row = 0; row < AIMROW_COUNT; row++) {
    if (!IOSTouchCore_AimRowShown(row)) continue;
    ctRows++;
    const IOSTouchRect n = IOSTouchCore_AimRowNameRect(row);
    ok = ok && n.bValid && n.x0 >= r->x0 && fabs(n.x1 - n.x0 - IOSTOUCH_PANEL_PAD_X - IOSTOUCH_PANEL_NAME_W) < 1e-6;
    double xPrev = n.x1;
    for (int i = 0; i < IOSTouchCore_AimChips(row); i++) {
      const IOSTouchRect c = IOSTouchCore_AimChipRect(row, i);
      ok = ok && c.bValid && c.x0 >= xPrev - 1e-6 && c.x1 <= r->x1 - IOSTOUCH_PANEL_PAD_X + 1e-6 && c.y0 > r->y0 && c.y1 < r->y1
           && fabs(c.y1 - c.y0 - IOSTOUCH_CHIP_H) < 1e-6;
      xPrev = c.x1 + IOSTOUCH_CHIP_GAP;
      int row2 = -1, chip2 = -9;
      ok = ok && IOSTouchCore_AimTargetAt((c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5, &row2, &chip2) && row2 == row && chip2 == i;
    }
  }
  ok = ok && fabs(r->y1 - r->y0 - (2 * IOSTOUCH_PANEL_PAD_Y + ctRows * IOSTOUCH_PANEL_ROW_H)) < 1e-6;
  return ok;
}

static void TestAimPanel(void)
{
  printf("AIM's panel\n");
  char ab[32];
  _bFull = 1;
  Screen(956, 440, 62, 0, 62, 21, 1);
  OpenTray();
  CHECK(K->bTrayOpen && !K->bAimPanelOpen && !IOSTouchCore_IsLit(BTN_TRAY_AIM));
  /* a tap on AIM: the panel under the tray, AIM lit, the tray still open */
  Tap(BTN_TRAY_AIM);
  CHECK(K->bAimPanelOpen && K->bTrayOpen && IOSTouchCore_IsLit(BTN_TRAY_AIM) && Frame(0.016) == 0);
  CHECK(IOSTouchCore_AimRowShown(AIMROW_MODE) && IOSTouchCore_AimRowShown(AIMROW_SIZE));
  CHECK(PanelLooksRight(956, 440, 62, 62, 21));
  CHECK(strcmp(IOSTouchCore_AimRowName(AIMROW_MODE), "MODE") == 0 && strcmp(IOSTouchCore_AimRowName(AIMROW_SIZE), "SIZE") == 0);
  CHECK(IOSTouchCore_AimChips(AIMROW_MODE) == 3 && IOSTouchCore_AimChips(AIMROW_SIZE) == 4);
  CHECK(strcmp(IOSTouchCore_AimChipLabel(AIMROW_MODE, 0), "TARGET") == 0 && strcmp(IOSTouchCore_AimChipLabel(AIMROW_MODE, 2), "OFF") == 0
        && strcmp(IOSTouchCore_AimChipLabel(AIMROW_SIZE, 1), "MEDIUM") == 0 && strcmp(IOSTouchCore_AimChipLabel(AIMROW_SIZE, 3), "DOT") == 0);
  CHECK(IOSTouchCore_AimChipChosen(AIMROW_MODE, IOSTOUCH_CROSS_TARGET) && IOSTouchCore_AimChipChosen(AIMROW_SIZE, IOSTOUCH_CROSS_DOT)
        && !IOSTouchCore_AimChipChosen(AIMROW_SIZE, IOSTOUCH_CROSS_LARGE));
  printf("  panel at %.0f,%.0f - %.0f,%.0f (tray %.0f..%.0f, bottom %.0f)\n", K->rAimPanel.x0, K->rAimPanel.y0, K->rAimPanel.x1,
         K->rAimPanel.y1, K->arTrayBack[0].x0, K->arTrayBack[0].x1, K->arTrayBack[0].y1);
  /* chips: at once, a selection tick each, the panel stays */
  int ctTicks = K->ctPanelTicks;
  TapChip(AIMROW_MODE, IOSTOUCH_CROSS_FIXED);
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_FIXED && K->ctPanelTicks == ctTicks + 1 && K->bAimPanelOpen && K->bTrayOpen);
  CHECK(strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nFIXED") == 0 && Frame(0.016) == 0);
  TapChip(AIMROW_SIZE, IOSTOUCH_CROSS_MEDIUM);
  CHECK(K->iCrosshairSize == IOSTOUCH_CROSS_MEDIUM && IOSTouchCore_CrosshairSize() == IOSTOUCH_CROSS_MEDIUM && K->ctPanelTicks == ctTicks + 2);
  /* the stick and aim never see the panel's touches */
  CHECK(!K->bStickActive && !K->bAimStick);
  /* a press slid from one chip to another does nothing */
  {
    const IOSTouchRect a = IOSTouchCore_AimChipRect(AIMROW_SIZE, 0), b = IOSTouchCore_AimChipRect(AIMROW_SIZE, 2);
    Down(2, (a.x0 + a.x1) * 0.5, (a.y0 + a.y1) * 0.5);
    Move(2, (b.x0 + b.x1) * 0.5, (b.y0 + b.y1) * 0.5);
    Up(2, (b.x0 + b.x1) * 0.5, (b.y0 + b.y1) * 0.5);
    CHECK(K->iCrosshairSize == IOSTOUCH_CROSS_MEDIUM && K->bAimPanelOpen);
  }
  /* the panel's padding takes the touch and does nothing */
  TapAt(K->rAimPanel.x1 - 3, K->rAimPanel.y0 + 2);
  CHECK(K->bAimPanelOpen && K->bTrayOpen && K->iCrosshairSize == IOSTOUCH_CROSS_MEDIUM);
  /* OFF hides SIZE: the panel closes up to one row (the size is kept) */
  const double ySize = (IOSTouchCore_AimChipRect(AIMROW_SIZE, 0).y0 + IOSTouchCore_AimChipRect(AIMROW_SIZE, 0).y1) * 0.5;
  TapChip(AIMROW_MODE, IOSTOUCH_CROSS_OFF);
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_OFF && !IOSTouchCore_AimRowShown(AIMROW_SIZE) && !IOSTouchCore_IsOn(BTN_TRAY_AIM));
  CHECK(PanelLooksRight(956, 440, 62, 62, 21) && !IOSTouchCore_AimChipRect(AIMROW_SIZE, 0).bValid && !IOSTouchCore_AimRowNameRect(AIMROW_SIZE).bValid);
  CHECK(strcmp(IOSTouchCore_Label(BTN_TRAY_AIM, ab, sizeof(ab)), "AIM\nOFF") == 0 && K->iCrosshairSize == IOSTOUCH_CROSS_MEDIUM);
  {
    int row = -1, chip = -1;
    CHECK(!IOSTouchCore_AimTargetAt(K->rAimPanel.x0 + 150, ySize, &row, &chip));
  }
  /* a row's name: that row back to its default, a toast and a reset haptic */
  int ctResets = K->ctPanelResets;
  TapRowName(AIMROW_MODE);
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_TARGET && K->ctPanelResets == ctResets + 1 && K->bAimPanelOpen);
  CHECK(IOSTouchCore_MessageShows(_now) && strcmp(K->szMessage, "Aim mode back to Target") == 0);
  CHECK(IOSTouchCore_AimRowShown(AIMROW_SIZE) && IOSTouchCore_AimChipChosen(AIMROW_SIZE, IOSTOUCH_CROSS_MEDIUM) && PanelLooksRight(956, 440, 62, 62, 21));
  TapRowName(AIMROW_SIZE);
  CHECK(K->iCrosshairSize == IOSTOUCH_CROSS_DOT && K->ctPanelResets == ctResets + 2);
  CHECK(strcmp(K->szMessage, "Crosshair size back to Dot") == 0);
  /* AIM held 0.45 s (a ring): everything back, a toast, the panel closes (the tray stays) */
  TapChip(AIMROW_MODE, IOSTOUCH_CROSS_FIXED);
  TapChip(AIMROW_SIZE, IOSTOUCH_CROSS_SMALL);
  Down(3, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM));
  Frames(0.2);
  CHECK(K->fAimRing > 0.2f && K->fAimRing < 0.8f && K->iCrosshairMode == IOSTOUCH_CROSS_FIXED);
  Frames(0.35);
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_TARGET && K->iCrosshairSize == IOSTOUCH_CROSS_DOT && !K->bAimPanelOpen && K->bTrayOpen);
  CHECK(strcmp(K->szMessage, "Aim back to the defaults: target, dot") == 0 && K->ctPanelResets == ctResets + 3 && K->fAimRing == 0.0f);
  Up(3, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM));
  CHECK(!K->bAimPanelOpen && K->bTrayOpen && Frame(0.016) == 0); /* (its lift doesn't open the panel again) */
  /* held, but slid off before the ring fills: nothing (and no tap) */
  IOSTouchCore_Settings()->iCrosshairMode = IOSTOUCH_CROSS_FIXED;
  Down(3, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM));
  Frames(0.2);
  Move(3, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM) + 80);
  Frames(0.5);
  Up(3, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM) + 80);
  CHECK(K->iCrosshairMode == IOSTOUCH_CROSS_FIXED && !K->bAimPanelOpen && K->bTrayOpen && K->fAimRing == 0.0f);
  /* AIM tapped twice: open, closed */
  Tap(BTN_TRAY_AIM);
  CHECK(K->bAimPanelOpen);
  Tap(BTN_TRAY_AIM);
  CHECK(!K->bAimPanelOpen && K->bTrayOpen);
  /* the build stamp's place: the panel sits where it was (the view hides the stamp while it's open) */
  Tap(BTN_TRAY_AIM);
  CHECK(K->rAimPanel.y0 <= K->fVersionY);
  /* other tray buttons work with it open (CAMERA: the tray and the panel stay; FPS closes both, as the tray) */
  Tap(BTN_TRAY_CAMERA);
  CHECK(!K->bShowCamera && K->bAimPanelOpen && K->bTrayOpen);
  Tap(BTN_TRAY_CAMERA);
  CHECK(K->bShowCamera && K->bAimPanelOpen);
  Tap(BTN_TRAY_FPS);
  CHECK(K->bShowFps && !K->bAimPanelOpen && !K->bTrayOpen);
  IOSTouchCore_Settings()->bShowFps = 0;
  OpenTray();
  Tap(BTN_TRAY_AIM);
  CHECK(K->bAimPanelOpen);
  /* a touch elsewhere closes the tray and the panel (and does its own thing: the stick) */
  Down(4, 150, 300);
  CHECK(!K->bTrayOpen && !K->bAimPanelOpen && K->bStickActive);
  Up(4, 150, 300);
  /* MENU held, slid onto AIM: the panel */
  Down(5, BX(BTN_MENU), BY(BTN_MENU));
  Frames(0.6);
  CHECK(K->bTrayOpen);
  Move(5, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM));
  CHECK(IOSTouchCore_IsLit(BTN_TRAY_AIM));
  Up(5, BX(BTN_TRAY_AIM), BY(BTN_TRAY_AIM));
  CHECK(K->bAimPanelOpen && K->bTrayOpen);
  /* a chip's press when the tray goes (a mode change) does nothing */
  {
    const IOSTouchRect c = IOSTouchCore_AimChipRect(AIMROW_SIZE, IOSTOUCH_CROSS_LARGE);
    Down(6, (c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5);
    IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
    CHECK(!K->bAimPanelOpen && !K->bTrayOpen);
    IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
    Up(6, (c.x0 + c.x1) * 0.5, (c.y0 + c.y1) * 0.5);
    CHECK(K->iCrosshairSize == IOSTOUCH_CROSS_DOT);
  }
  /* a bad saved size reads as DOT (the default) */
  IOSTouchCore_Settings()->iCrosshairSize = 9;
  CHECK(IOSTouchCore_CrosshairSize() == IOSTOUCH_CROSS_DOT);
  IOSTouchCore_Settings()->iCrosshairSize = IOSTOUCH_CROSS_DOT;
  /* the smallest phones: the panel fits inside the safe area, under a tray of every button */
  const double aScr[3][6] = { { 568, 320, 0, 0, 0, 0 }, { 844, 390, 47, 0, 47, 21 }, { 667, 375, 0, 0, 0, 0 } };
  for (int k = 0; k < 3; k++) {
    for (int bFull = 0; bFull < 2; bFull++) {
      _bFull = bFull;
      Screen(aScr[k][0], aScr[k][1], aScr[k][2], aScr[k][3], aScr[k][4], aScr[k][5], 1);
      _hud.bCheatOn = 1;
      SetHud();
      IOSTouchCore_SetLevels((const char *const[]){ "Hwy" }, 1);
      OpenTray();
      Tap(BTN_TRAY_AIM);
      CHECK(K->bAimPanelOpen && PanelLooksRight(aScr[k][0], aScr[k][1], aScr[k][2], aScr[k][4], aScr[k][5]));
      if (!PanelLooksRight(aScr[k][0], aScr[k][1], aScr[k][2], aScr[k][4], aScr[k][5]))
        printf("  panel wrong at %.0fx%.0f full %d: %.0f,%.0f - %.0f,%.0f\n", aScr[k][0], aScr[k][1], bFull, K->rAimPanel.x0, K->rAimPanel.y0,
               K->rAimPanel.x1, K->rAimPanel.y1);
    }
  }
  _bFull = 0;
}

/* ------------------------------------------------------------ NEXT LEVEL */
/* a network game: no SAVE / LOAD / CHEAT / LEVEL, and nothing holds the game still */
static void TestNetGame(void)
{
  printf("network game\n");
  _bFull = 0;
  Phone14();
  _hud.bCheatOn = 1;
  SetHud();
  CHECK(IOSTouchCore_IsShown(BTN_SAVE) && IOSTouchCore_IsShown(BTN_LOAD));
  _hud.bNetGame = 1;
  SetHud();
  CHECK(!IOSTouchCore_IsShown(BTN_SAVE) && !IOSTouchCore_IsShown(BTN_LOAD) && !IOSTouchCore_IsShown(BTN_CHEAT));
  CHECK(IOSTouchCore_IsShown(BTN_MENU) && IOSTouchCore_IsShown(BTN_NEXTWPN));
  OpenTray();
  CHECK(K->bTrayOpen && !IOSTouchCore_IsShown(BTN_TRAY_CHEAT) && !IOSTouchCore_IsShown(BTN_TRAY_LEVEL));
  CHECK(IOSTouchCore_IsShown(BTN_TRAY_AIM) && IOSTouchCore_IsShown(BTN_TRAY_KEYS));
  CHECK(IOSTouchCore_ButtonAt(BX(BTN_SAVE), BY(BTN_SAVE)) != BTN_SAVE);
  Down(0, 400, 200); Up(0, 400, 200);
  /* the weapon wheel opens but doesn't hold the game */
  IOSTouchWeapons w = WeaponsN(6);
  IOSTouchCore_SetWeapons(&w);
  const double nx = BX(BTN_NEXTWPN), ny = BY(BTN_NEXTWPN);
  Down(0, nx, ny);
  Move(0, nx + 15, ny + 15);
  CHECK(K->bWheelOpen && !IOSTouchCore_HoldsGame());
  Up(0, nx + 15, ny + 15);
  Frame(0.016);
  /* back to single player: SAVE and LOAD again */
  _hud.bNetGame = 0;
  SetHud();
  CHECK(IOSTouchCore_IsShown(BTN_SAVE) && IOSTouchCore_IsShown(BTN_LOAD));
  _hud.bCheatOn = 0;
  SetHud();
}

static void TestNextLevel(void)
{
  printf("NEXT LEVEL\n");
  char ab[32];
  _bFull = 1;
  Screen(956, 440, 62, 0, 62, 21, 1);
  const IOSTouchButton *p = &K->aButtons[BTN_NEXTLEVEL];
  /* hidden until the game says the next-level key would end the level */
  CHECK(!IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  _hud.bNextLevel = 1;
  SetHud();
  CHECK(IOSTouchCore_IsShown(BTN_NEXTLEVEL) && strcmp(IOSTouchCore_Label(BTN_NEXTLEVEL, ab, sizeof(ab)), "NEXT LEVEL \xE2\x96\xB6") == 0);
  /* a gold pill centred on the screen, just under the top row, clear of every top-row button */
  CHECK(p->bPill && fabs(p->x - 478) < 1e-6 && fabs(2 * p->hw - IOSTOUCH_NEXTLEVEL_W) < 1e-6 && fabs(2 * p->r - IOSTOUCH_NEXTLEVEL_H) < 1e-6);
  CHECK(fabs(p->y - p->r - (BY(BTN_MENU) + IOSTOUCH_TOPROW_RADIUS + IOSTOUCH_NEXTLEVEL_GAP)) < 1e-6);
  for (int b = BTN_NEXTWPN; b <= BTN_CAMERA; b++) CHECK(!IOSTouchCore_IsShown(b) || Gap(b, BTN_NEXTLEVEL) >= 0.0);
  printf("  at %.0f,%.0f (%.0f x %.0f)\n", p->x, p->y, 2 * p->hw, 2 * p->r);
  CHECK(IOSTouchCore_ButtonAt(p->x, p->y) == BTN_NEXTLEVEL);
  /* a tap: the next-level key, once, with a light haptic */
  const int ctTaps = K->ctNextLevelTaps;
  Tap(BTN_NEXTLEVEL);
  CHECK(Frame(0.016) == IOSTOUCH_REQ_NEXTLEVEL && Frame(0.016) == 0 && K->ctNextLevelTaps == ctTaps + 1);
  /* slid off: nothing */
  Down(0, p->x, p->y);
  Move(0, p->x, p->y + 80);
  Up(0, p->x, p->y + 80);
  CHECK(Frame(0.016) == 0);
  /* the goal no longer met under the finger: hidden, and its lift asks nothing */
  Down(0, p->x, p->y);
  _hud.bNextLevel = 0;
  SetHud();
  CHECK(!IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  Up(0, p->x, p->y);
  CHECK(Frame(0.016) == 0 && K->ctNextLevelTaps == ctTaps + 1);
  _hud.bNextLevel = 1;
  SetHud();
  /* the status line in the row under the top row: it moves under that */
  IOSTouchRect rt, r2;
  IOSTouchCore_StatusRects(&rt, &r2);
  IOSTouchCore_SetStatusBottom(r2.y1);
  CHECK(fabs(p->y - p->r - (r2.y1 + IOSTOUCH_NEXTLEVEL_GAP)) < 1e-6 && fabs(p->x - 478) < 1e-6);
  IOSTouchCore_SetStatusBottom(0.0);
  CHECK(fabs(p->y - p->r - (BY(BTN_MENU) + IOSTOUCH_TOPROW_RADIUS + IOSTOUCH_NEXTLEVEL_GAP)) < 1e-6);
  /* hidden while the wheel, the level list or AIM's panel is open, and while dead */
  IOSTouchWeapons w;
  memset(&w, 0, sizeof(w));
  w.bValid = 1; w.ctWeapons = 3; w.iCurrent = 0;
  for (int i = 0; i < 3; i++) { w.aiType[i] = i; w.apszName[i] = "W"; w.abOwned[i] = 1; w.aiAmmo[i] = 5; }
  IOSTouchCore_SetWeapons(&w);
  Down(0, BX(BTN_NEXTWPN), BY(BTN_NEXTWPN));
  Frames(0.4);
  CHECK(K->bWheelOpen && !IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  Up(0, BX(BTN_NEXTWPN), BY(BTN_NEXTWPN));
  Down(0, K->fWheelCX, K->fWheelCY + K->fWheelR1 * 0.9); /* (the gap at the bottom: cancel) */
  Up(0, K->fWheelCX, K->fWheelCY + K->fWheelR1 * 0.9);
  CHECK(!K->bWheelOpen && IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  IOSTouchCore_SetLevels((const char *const[]){ "Hwy", "Mine" }, 2);
  _hud.bCheatOn = 1;
  SetHud();
  OpenTray();
  Tap(BTN_TRAY_LEVEL);
  CHECK(K->bLevelListOpen && !IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  IOSTouchCore_CloseLevelList();
  CHECK(IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  _hud.bDead = 1;
  SetHud();
  CHECK(!IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  _hud.bDead = 0;
  SetHud();
  /* the open tray: hidden only where it would meet the tray; never under AIM's panel */
  for (int bCheat = 0; bCheat < 2; bCheat++) {
    _hud.bCheatOn = bCheat;
    SetHud();
    OpenTray();
    const IOSTouchRect *t = &K->arTrayBack[0];
    const int bMeets = p->x + p->hw + 4 > t->x0 && p->y - p->r - 4 < t->y1;
    CHECK(IOSTouchCore_IsShown(BTN_NEXTLEVEL) == !bMeets);
    printf("  tray open, cheat %d: tray from x %.0f, NEXT LEVEL to %.0f: %s\n", bCheat, t->x0, p->x + p->hw, bMeets ? "hidden" : "shown");
    Tap(BTN_TRAY_AIM);
    CHECK(K->bAimPanelOpen && !IOSTouchCore_IsShown(BTN_NEXTLEVEL));
    Down(0, 150, 300); Up(0, 150, 300); /* (closes both) */
    CHECK(!K->bTrayOpen && IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  }
  /* out of play: never */
  IOSTouchCore_SetMode(IOSTOUCH_MENU, _now);
  CHECK(!IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, _now);
  CHECK(!IOSTouchCore_IsShown(BTN_NEXTLEVEL));
  IOSTouchCore_SetMode(IOSTOUCH_GAMEPLAY, _now);
  /* the game's own strip (not full screen): under the second row, centred */
  _bFull = 0;
  Phone14();
  _hud.bNextLevel = 1;
  SetHud();
  CHECK(IOSTouchCore_IsShown(BTN_NEXTLEVEL) && fabs(p->x - 422) < 1e-6 && p->y - p->r >= K->fRow2Y + K->fPillH * 0.5);
  _hud.bNextLevel = 0;
}

int main(void)
{
  TestLayout();
  TestTopRow();
  TestStick();
  TestAimStick();
  TestMenuBack();
  TestExecute();
  TestWheelCount();
  TestCrosshair();
  TestSaveLoad();
  TestTray();
  TestWheel();
  TestCamera();
  TestAimPanel();
  TestNetGame();
  TestNextLevel();
  printf("%d passed, %d failed\n", _ctPass, _ctFail);
  return _ctFail ? 1 : 0;
}
