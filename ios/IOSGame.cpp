// POSTAL for iOS: the game side of the touch controls and the extras.
// See IOSGame.h. Everything runs on the main thread (POSTAL's game loop).
#include "RSPiX.h"
#include <math.h>
#include <stdlib.h>
#include "realm.h"
#include "dude.h"
#include "person.h"
#include "SampleMaster.h"
#include "input.h"
#include "play.h"
#include "score.h"
#include "IOSGame.h"
#include "IOSTouch.h"
#include "camera.h"
#include "hood.h"
#include "ORANGE/GUI/guiItem.h"
#include "ORANGE/GUI/edit.h"
#include "SDL.h"	// (SDL_GetTicks)
#if PLATFORM_IOS
#include "IOSPhotos.h"
#endif

extern int wideScreenWidth;

////////////////////////////////////////////////////////////////////////////////
// State
////////////////////////////////////////////////////////////////////////////////
static IOSTouchInput	s_in;					// the overlay's input, read once per frame shown
static unsigned		s_uPresents		= 0;	// frames shown
static unsigned		s_uLastPlay		= 0;	// the frame shown when play last ran
static unsigned		s_uPlayReq		= 0;	// IOSGAME_PLAY_*
static int				s_iNext			= IOSGAME_NEXT_NONE;
static int16_t			s_sNextRealm	= 0;
static bool				s_bCheat			= false;
static bool				s_bNetGame		= false;	// the level being played is a network game (PlayFrame)
static int				s_iWantWeapon	= -1;		// a network game: the weapon the wheel picked, asked for with the
static int				s_ctWantFrames	= 0;		// ...game's weapon keys over the next frames (the dude is everyone's)
static bool				s_bKeyboard		= false;
static int				s_ctRestart		= 0;	// frames left to send the revive key (a tap after death)
static unsigned		s_uLevel			= 0;	// bumped for each new realm
static int32_t		s_lGoalUntil		= 0;	// game time the goal line shows until (its first seconds of play)
static CRealm*			s_prealm			= NULL;	// valid only during the frame it was set
static CDude*			s_pdude			= NULL;
static bool				s_bLevelsSent	= false;
static CDude*			s_pdudeInvincibleSet = NULL;	// the dude the cheat made invincible
static bool				s_bWasInvincible = false;		// ...and whether it already was (the game's own cheat)

// Levels the cheat's list and autoplay choose from (Play_InitLevelSelectMenu's)
#define IOSGAME_MAX_LEVELS 40
static char				s_aszLevel[IOSGAME_MAX_LEVELS][64];
static int				s_ctLevels		= 0;

static void LoadLevelNames(void)
	{
	if (s_ctLevels > 0)
		return;
	char szFile[256], szTitle[256];
	for (int16_t i = 0; i < IOSGAME_MAX_LEVELS; i++)
		{
		szTitle[0] = '\0';
		if (Play_GetRealmInfo(false, false, false, 3, i, 1, szFile, sizeof(szFile), szTitle, sizeof(szTitle)) != 0)
			break;
		if (szFile[0] == '\0')
			break;
		strncpy(s_aszLevel[i], szTitle[0] ? szTitle : szFile, sizeof(s_aszLevel[i]) - 1);
		s_ctLevels = i + 1;
		}
	}

////////////////////////////////////////////////////////////////////////////////
// The cheat: invincible, every weapon, ammo kept full
////////////////////////////////////////////////////////////////////////////////
static void ApplyCheat(CDude* pdude)
	{
	CStockPile* ps = &pdude->m_stockpile;
	const CStockPile& max = CStockPile::ms_stockpileBackPackMax;
	ps->m_sMachineGun = ps->m_sMissileLauncher = ps->m_sShotGun = ps->m_sSprayCannon = 1;
	ps->m_sFlameThrower = ps->m_sNapalmLauncher = ps->m_sDeathWadLauncher = ps->m_sDoubleBarrel = 1;
	ps->m_sBackpack = 1;
	ps->m_sNumGrenades = max.m_sNumGrenades;
	ps->m_sNumFireBombs = max.m_sNumFireBombs;
	ps->m_sNumMissiles = max.m_sNumMissiles;
	ps->m_sNumNapalms = max.m_sNumNapalms;
	ps->m_sNumBullets = max.m_sNumBullets;
	ps->m_sNumShells = max.m_sNumShells;
	ps->m_sNumFuel = max.m_sNumFuel;
	ps->m_sNumMines = max.m_sNumMines;
	ps->m_sNumHeatseekers = max.m_sNumHeatseekers;
	if (ps->m_sKevlarLayers < CStockPile::ms_stockpileMax.m_sKevlarLayers)
		ps->m_sKevlarLayers = CStockPile::ms_stockpileMax.m_sKevlarLayers;
	if (s_pdudeInvincibleSet != pdude)
		{
		s_pdudeInvincibleSet = pdude;
		s_bWasInvincible = pdude->IOS_IsInvincible();
		}
	pdude->IOS_SetInvincible(true);
	}

static void EndInvincible(void)
	{
	if (s_pdude && s_pdudeInvincibleSet == s_pdude)
		s_pdude->IOS_SetInvincible(s_bWasInvincible);	// as it was before the cheat
	s_pdudeInvincibleSet = NULL;
	}

static void SetCheat(bool bOn)
	{
	if (bOn == s_bCheat)
		return;
	s_bCheat = bOn;
	// The laugh when it goes on (from the tray or the icon alike); off is silent
	if (bOn)
		PlaySample(g_smidDemonLaugh1, SampleMaster::UserFeedBack);
	if (!bOn)
		EndInvincible();					// keeps the weapons, as JK's sithewok...
	if (!bOn && s_pdude)
		{
		// ...but the Deathwad, which only a cheat ever gives: it goes with the cheat
		s_pdude->m_stockpile.m_sDeathWadLauncher = 0;
		if (s_pdude->GetCurrentWeapon() == CDude::DeathWad
			&& !s_pdude->SetWeapon(CDude::SemiAutomatic, false))
			s_pdude->SetWeapon(CDude::NoWeapon, false);
		}
	IOSTouch_ShowMessage(bOn ? "Cheat on: can't die, every weapon, endless ammo" : "Cheat off", 2.5);
	}

////////////////////////////////////////////////////////////////////////////////
// The weapon wheel's view of the dude
////////////////////////////////////////////////////////////////////////////////
static const struct { CDude::WeaponType type; const char* pszName; } s_aWheel[] =
	{
	{ CDude::SemiAutomatic,		"Machine Gun" },
	{ CDude::ShotGun,				"Shotgun" },
	{ CDude::SprayCannon,		"Spray Cannon" },
	{ CDude::Grenade,				"Grenades" },
	{ CDude::Rocket,				"Missiles" },
	{ CDude::Heatseeker,			"Heatseekers" },
	{ CDude::FireBomb,			"Cocktails" },
	{ CDude::Napalm,				"Napalm" },
	{ CDude::FlameThrower,		"Flamethrower" },
	{ CDude::ProximityMine,		"Proximity Mines" },
	{ CDude::TimedMine,			"Timed Mines" },
	{ CDude::BouncingBettyMine,"Bouncing Betties" },
	{ CDude::DeathWad,			"Deathwad" },
	{ CDude::DoubleBarrel,		"Double Barrel" },
	};
#define IOSGAME_WHEEL_SLICES ((int)(sizeof(s_aWheel) / sizeof(s_aWheel[0])))

// The wheel's slices now (indices into s_aWheel): every weapon, but the Deathwad
// only while the cheat is on (only a cheat ever gives it). Returns the count.
static int WheelSlices(int* aiWheel)
	{
	int ct = 0;
	for (int i = 0; i < IOSGAME_WHEEL_SLICES; i++)
		if (s_bCheat || s_aWheel[i].type != CDude::DeathWad)
			aiWheel[ct++] = i;
	return ct;
	}

static bool Owns(CDude* pdude, CDude::WeaponType type, int16_t sAmmo)
	{
	const CStockPile* ps = &pdude->m_stockpile;
	switch (type)
		{
		case CDude::SemiAutomatic:	return ps->m_sMachineGun != 0;
		case CDude::ShotGun:			return ps->m_sShotGun != 0;
		case CDude::SprayCannon:	return ps->m_sSprayCannon != 0;
		case CDude::Rocket:
		case CDude::Heatseeker:		return ps->m_sMissileLauncher != 0;
		case CDude::Napalm:			return ps->m_sNapalmLauncher != 0;
		case CDude::FlameThrower:	return ps->m_sFlameThrower != 0;
		case CDude::DeathWad:		return ps->m_sDeathWadLauncher != 0;
		case CDude::DoubleBarrel:	return ps->m_sDoubleBarrel != 0;
		default:							return sAmmo > 0;	// thrown and laid weapons: owned while there are some
		}
	}

// The wheel's pictures: cut from the hood's full toolbar picture, where the
// bottom bar draws each weapon (toolbar.cpp's rectangles, in 640x480 terms).
// The double barrel borrows the shotgun's; the deathwad the missiles', recoloured.
static const struct { CDude::WeaponType type; int16_t x, y, w, h; bool bFire; } s_aIcon[] =
	{
	{ CDude::SemiAutomatic,		123, 443, 48, 23 },
	{ CDude::ShotGun,				176, 444, 42, 19 },
	{ CDude::SprayCannon,		221, 442, 44, 22 },
	{ CDude::Grenade,				272, 443, 19, 23 },
	{ CDude::Rocket,				306, 442, 54, 21 },
	{ CDude::Heatseeker,			337, 464, 26, 13 },
	{ CDude::FireBomb,			390, 442, 20, 24 },
	{ CDude::Napalm,				413, 441, 49, 23 },
	{ CDude::FlameThrower,		464, 442, 52, 22 },
	{ CDude::ProximityMine,		567, 443, 30, 23 },
	{ CDude::TimedMine,			599, 443, 30, 26 },
	{ CDude::BouncingBettyMine,538, 444, 28, 28 },
	{ CDude::DoubleBarrel,		176, 444, 42, 19 },
	// The Deathwad (a cheat's secret weapon: a rocket stuffed with napalm, fuel and
	// grenades) was never on the bar: the missile launcher, in fire colours
	{ CDude::DeathWad,			306, 442, 54, 21, true },
	};

static CHood* s_phoodIcons = NULL;	// the hood the icons were last cut from...
static bool s_bIconsCheat = false;		// ...and the cheat then (it changes the slices)

static void SendIcons(CRealm* prealm)
	{
	CHood* phood = prealm ? prealm->m_phood : NULL;
	if (!phood || (phood == s_phoodIcons && s_bIconsCheat == s_bCheat) || !phood->m_pimFullBar || !phood->m_pimFullBar->m_pData)
		return;
	s_phoodIcons = phood;
	s_bIconsCheat = s_bCheat;
	int aiWheel[IOSGAME_WHEEL_SLICES];
	const int ctSlices = WheelSlices(aiWheel);
	RImage* pim = phood->m_pimFullBar;
	// The empty bar is the same picture without the weapons: where the two match is
	// the bar's background, which the wheel shows see-through (just the weapon)
	RImage* pimEmpty = phood->m_pimEmptyBar;
	if (pimEmpty && (!pimEmpty->m_pData || pimEmpty->m_sWidth != pim->m_sWidth || pimEmpty->m_sHeight != pim->m_sHeight))
		pimEmpty = NULL;
	// The bar picture may be just the bottom strip, or the whole 480 lines
	int16_t sYOff = (pim->m_sHeight < 480) ? (int16_t)(480 - pim->m_sHeight) : 0;
	for (int i = 0; i < ctSlices; i++)
		{
		for (unsigned k = 0; k < sizeof(s_aIcon) / sizeof(s_aIcon[0]); k++)
			{
			if (s_aIcon[k].type != s_aWheel[aiWheel[i]].type)
				continue;
			int16_t x0 = s_aIcon[k].x, y0 = s_aIcon[k].y - sYOff, w = s_aIcon[k].w, h = s_aIcon[k].h;
			if (x0 < 0 || y0 < 0 || x0 + w > pim->m_sWidth || y0 + h > pim->m_sHeight)
				break;
			unsigned char* pub = (unsigned char*)malloc((size_t)w * h * 4);
			if (!pub)
				break;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					{
					size_t o = (size_t)(y0 + y) * pim->m_lPitch + x0 + x;
					uint8_t idx = pim->m_pData[o];
					uint32_t c = IOS_PaletteARGB(idx);
					unsigned char* d = pub + ((size_t)y * w + x) * 4;
					d[0] = (unsigned char)(c >> 16); d[1] = (unsigned char)(c >> 8); d[2] = (unsigned char)c;
					bool bBack = idx == 0;	// index 0 is the bar's see-through black
					if (!bBack && pimEmpty)
						{
						// the same colour as the empty bar there, or close to it (the weapons'
						// soft shadows on the bar): background
						uint32_t e = IOS_PaletteARGB(pimEmpty->m_pData[(size_t)(y0 + y) * pimEmpty->m_lPitch + x0 + x]);
						int dr = (int)((c >> 16) & 255) - (int)((e >> 16) & 255);
						int dg = (int)((c >> 8) & 255) - (int)((e >> 8) & 255);
						int db = (int)(c & 255) - (int)(e & 255);
						int r = (int)((c >> 16) & 255), b = (int)(c & 255);
						bBack = dr == 0 && dg == 0 && db == 0
							|| (r - b > 18 && dr * dr + dg * dg + db * db < 48 * 48);	// (the weapons are grey; the bar and its shadows brown)
						}
					d[3] = bBack ? 0 : 255;
					if (s_aIcon[k].bFire)
						{
						// its brightness on a dark red -> orange -> yellow ramp
						int l = (int)(((c >> 16) & 255) * 30 + ((c >> 8) & 255) * 59 + (c & 255) * 11) / 100;
						l = l * 2 > 255 ? 255 : l * 2;
						d[0] = (unsigned char)(l < 128 ? 96 + l : 224 + (l - 128) / 4);
						d[1] = (unsigned char)(l < 128 ? l / 3 : 42 + (l - 128) * 3 / 2);
						d[2] = (unsigned char)(l < 192 ? 0 : (l - 192) * 2);
						}
					}
			// Clear stray dots: a pixel with at most one solid neighbour
			for (int pass = 0; pass < 1; pass++)
				for (int y = 0; y < h; y++)
					for (int x = 0; x < w; x++)
						{
						unsigned char* d = pub + ((size_t)y * w + x) * 4;
						if (!d[3])
							continue;
						int ct = 0;
						for (int dy = -1; dy <= 1; dy++)
							for (int dx = -1; dx <= 1; dx++)
								if ((dx || dy) && x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h
									&& pub[((size_t)(y + dy) * w + x + dx) * 4 + 3])
									ct++;
						if (ct <= 1)
							d[3] = 0;
						}
			IOSTouch_SetWeaponIcon(i, pub, w, h);
			free(pub);
			break;
			}
		}
	}

static void SendWeapons(CDude* pdude)
	{
	IOSTouchWeapons w;
	memset(&w, 0, sizeof(w));
	w.iCurrent = -1;
	if (pdude && pdude->m_state != CThing3d::State_Dead)
		{
		w.bValid = 1;
		int aiWheel[IOSGAME_WHEEL_SLICES];
		w.ctWeapons = WheelSlices(aiWheel);
		for (int i = 0; i < w.ctWeapons; i++)
			{
			const int k = aiWheel[i];
			CThing::ClassIDType id;
			int16_t* psNum = NULL;
			pdude->GetWeaponInfo(s_aWheel[k].type, &id, &psNum);
			int16_t sAmmo = psNum ? *psNum : 0;
			w.aiType[i] = s_aWheel[k].type;
			w.apszName[i] = s_aWheel[k].pszName;
			w.abOwned[i] = Owns(pdude, s_aWheel[k].type, sAmmo) ? 1 : 0;
			w.aiAmmo[i] = (s_bCheat && s_aWheel[k].type == CDude::SemiAutomatic) ? -1 : sAmmo;
			if (pdude->GetCurrentWeapon() == s_aWheel[k].type)
				w.iCurrent = i;
			}
		}
	IOSTouch_SetWeapons(&w);
	// No slices (dead, no dude): the overlay drops the icons with them, so send them
	// again once there are slices (a revive in place keeps the hood and the cheat)
	static int s_ctSent = 0;
	if (w.ctWeapons == 0 && s_ctSent != 0)
		s_phoodIcons = NULL;
	s_ctSent = w.ctWeapons;
	}

////////////////////////////////////////////////////////////////////////////////
// Per frame
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// Camera: photos, bursts, the zoom-out photo, freeze and pan
////////////////////////////////////////////////////////////////////////////////
enum { PHOTO_NONE = 0, PHOTO_ONE };
static int		s_iPhoto		= PHOTO_NONE;	// a grab wanted on the next frame shown
static bool		s_bCrossNow = false, s_bCanExecNow = false, s_bAliveNow = false;	// PlayFrame's findings, for Present
static bool		s_bNextLevelNow = false;	// PlayFrame: the next-level key would end the level now (NEXT LEVEL shows)
static int16_t		s_sCrossSceneX = 0, s_sCrossSceneY = 0;	// the aim point in the scene
static bool		s_bCrossOnTarget = false;	// Target mode: something a bullet would hit...
static int16_t		s_sTargetSceneX = 0, s_sTargetSceneY = 0;	// ...here
static CCamera*	s_pcamera		= NULL;		// the play camera, valid while s_prealm is

// Saves pixels (0xAARRGGBB, top row first) as a photo of one kind
static void SavePhoto(const uint32_t* pul, int w, int h, int iRowFrom, int iRows, const char* pszKind, int iFlags)
	{
	unsigned char* pub = (unsigned char*)malloc((size_t)w * iRows * 4);
	if (!pub)
		return;
	for (int y = 0; y < iRows; y++)
		{
		const uint32_t* src = pul + (size_t)(iRowFrom + y) * w;
		unsigned char* dst = pub + (size_t)y * w * 4;
		for (int x = 0; x < w; x++, dst += 4)
			{
			uint32_t c = src[x];
			dst[0] = (unsigned char)(c >> 16); dst[1] = (unsigned char)(c >> 8); dst[2] = (unsigned char)c; dst[3] = 255;
			}
		}
#if PLATFORM_IOS
	IOSPhotos_Save(pub, w, iRows, 0, pszKind, iFlags);
#else
	// Test rig: a PPM in the rig folder
	const char* pszDir = getenv("POSTAL_RIG_DIR");
	char szPath[1024];
	snprintf(szPath, sizeof(szPath), "%s/photo %s.ppm", pszDir ? pszDir : ".", pszKind);
	FILE* f = fopen(szPath, "wb");
	if (f)
		{
		fprintf(f, "P6\n%d %d\n255\n", w, iRows);
		for (int i = 0; i < w * iRows; i++)
			fwrite(pub + i * 4, 3, 1, f);
		fclose(f);
		}
	fprintf(stderr, "RIG PHOTO: %s %dx%d\n", pszKind, w, iRows);
	(void)iFlags;
#endif
	free(pub);
	}

void IOSGame_FrameShown(const uint32_t* pul, int w, int h)
	{
	if (s_iPhoto == PHOTO_NONE || !pul || w <= 0 || h <= 0)
		return;
	// Full-screen play: the whole frame is the game's picture (no strips to crop)
	int iTop = 0, iRows = h;
#if PLATFORM_IOS
	SavePhoto(pul, w, h, iTop, iRows, "screenshot", IOSPHOTOS_ADD_INFO);	// what's on screen, without the buttons
#else
	SavePhoto(pul, w, h, iTop, iRows, "screenshot", 0);
#endif
	s_iPhoto = PHOTO_NONE;
	}

void IOSGame_LevelGone(void)
	{
	// Frames shown from now on (the load, the next level's intro) are out of play
	s_prealm = NULL;
	s_pdude = NULL;
	s_pcamera = NULL;
	s_pdudeInvincibleSet = NULL;
	s_bCrossNow = s_bCanExecNow = s_bAliveNow = s_bNextLevelNow = false;
	}

void IOSGame_PlayFrame(CRealm* prealm, CDude* pdude, CCamera* pcamera, bool bLive, bool bSinglePlayer,
	bool bNetGame, bool bNetCanAdvance)
	{
	s_bNextLevelNow = false;
	s_bNetGame = bNetGame;
	// A network game: the cheat is single player only. Off without touching the dude (everyone's
	// copy of the game must stay the same; the cheat never touched this one)
	if (bNetGame && s_bCheat)
		{
		s_bCheat = false;
		s_pdudeInvincibleSet = NULL;
		IOSTouch_ShowMessage("Cheat off: single player only", 2.5);
		}
	// Demos (the attract mode, the ending) play recorded input: leave them alone
	if (!bLive)
		return;
	// A new level: another realm or hood, or the realm's clock started again
	// (one CRealm serves every level of a Play(), and the in-game menu skips frames)
	static CRealm* s_prealmSeen = NULL;
	static CHood* s_phoodSeen = NULL;
	static int32_t s_lTimeSeen = 0;
	int32_t lTime = prealm->m_time.GetGameTime();
	if (prealm != s_prealmSeen || prealm->m_phood != s_phoodSeen || lTime + 1000 < s_lTimeSeen)
		{
		s_uLevel++;
		s_lGoalUntil = lTime + 8000;	// as the PC strip did: the goal for its first 8 seconds
		s_phoodIcons = NULL;
		s_pdudeInvincibleSet = NULL;
		}
	s_prealmSeen = prealm;
	s_phoodSeen = prealm->m_phood;
	s_lTimeSeen = lTime;
	s_pcamera = pcamera;
	s_prealm = prealm;
	s_pdude = pdude;
	s_uLastPlay = s_uPresents;
	if (pdude && s_bCheat)
		ApplyCheat(pdude);
	SendIcons(prealm);
	// The crosshair (the game's aim point, from the scene to the screen: the film is the
	// whole screen in full-screen play) and EXECUTE, for Present
	s_bCrossNow = s_bCanExecNow = false;
	s_bAliveNow = pdude && !pdude->IsDead();
	// NEXT LEVEL: while the next-level key (F1) would end the level now (the game's own goal
	// check, whatever the level's scoring), single player, alive; in a network game, as the
	// game's F1 there: the host's, while the game is playing (no goal needed)
	if (bNetGame)
		s_bNextLevelNow = bNetCanAdvance && s_bAliveNow;
	else
		s_bNextLevelNow = bSinglePlayer && s_bAliveNow && prealm->IOS_NextLevelKeyEnds();
	if (s_bAliveNow)
		{
		s_bCanExecNow = pdude->IOS_CanExecute();
		// (in the scene: Present turns it into a screen spot with the camera as it
		// was for the frame drawn -- it scrolls after this, before the frame is drawn)
		const int iCross = IOSTouch_CrosshairMode();
		if (iCross != IOSTOUCH_CROSS_OFF)
			{
			pdude->IOS_AimPoint(false, &s_sCrossSceneX, &s_sCrossSceneY);	// (the fixed spot: the fallback)
			s_bCrossOnTarget = iCross == IOSTOUCH_CROSS_TARGET
				&& pdude->IOS_AimPoint(true, &s_sTargetSceneX, &s_sTargetSceneY);
			s_bCrossNow = true;
			}
		}
	SendWeapons(pdude);
#ifdef POSTAL_RIG
	// Test rig only: "kills N" in $POSTAL_RIG_DIR/rig.goal sets the hostile kill count (NEXT LEVEL's
	// checks: the goal met without a long fight); the file is read once
	{
		const char* pszDir = getenv("POSTAL_RIG_DIR");
		char szGoal[1024];
		snprintf(szGoal, sizeof(szGoal), "%s/rig.goal", pszDir ? pszDir : ".");
		FILE* fg = fopen(szGoal, "r");
		if (fg)
			{
			int iKills = 0;
			if (fscanf(fg, "kills %d", &iKills) == 1 && iKills >= 0)
				prealm->m_sHostileKills = (int16_t)(iKills < prealm->m_sHostileBirths ? iKills : prealm->m_sHostileBirths);
			fclose(fg);
			remove(szGoal);
			}
	}
	// Test rig only: a network game's sync log, each game second: the random state and a sum
	// of every thing's place per kind, to find where two copies part
	if (bNetGame)
		{
		extern int32_t RigRandState(void);
		static int32_t s_lSyncSec = -1;
		if (lTime / 1000 != s_lSyncSec)
			{
			s_lSyncSec = lTime / 1000;
			char sz[4096];
			int n = snprintf(sz, sizeof(sz), "RIG SYNC t=%ld rand=%ld", (long)lTime, (long)RigRandState());
			for (int c = 0; c < CThing::TotalIDs && n < (int)sizeof(sz) - 64; c++)
				{
				double dSum = 0;
				int ct = 0;
				for (CListNode<CThing>* pln = prealm->m_aclassHeads[c].m_pnNext;
					pln != &(prealm->m_aclassTails[c]); pln = pln->m_pnNext)
					{
					dSum += pln->m_powner->GetX() * 3.0 + pln->m_powner->GetZ();
					ct++;
					}
				if (ct)
					n += snprintf(sz + n, sizeof(sz) - n, " %d:%d/%.0f", c, ct, dSum);
				}
			fprintf(stderr, "%s\n", sz);
			extern FILE* RigRandLog(void);
			if (FILE* fr = RigRandLog())
				fprintf(fr, "%s\n", sz);
			}
		}
	// Test rig only: the dude's state, for scripted checks
	if (pdude)
		{
		const char* pszDir = getenv("POSTAL_RIG_DIR");
		char szPath[1024];
		snprintf(szPath, sizeof(szPath), "%s/dude.state.tmp", pszDir ? pszDir : ".");	// (written whole, then renamed: a reader never sees half)
		FILE* f = fopen(szPath, "w");
		if (f)
			{
			fprintf(f, "births %d goal %.0f mode %d nextlevel %d\n", prealm->m_sHostileBirths, prealm->m_dKillsPercentGoal, (int)prealm->m_ScoringMode, s_bNextLevelNow ? 1 : 0);
			fprintf(f, "kills %d\nx %.1f\ny %.1f\nz %.1f\nrot %.1f\nhp %d\nbullets %d\nshells %d\nweapon %d\nstate %d\ntime %ld\n", prealm->m_sHostileKills,
				pdude->GetX(), pdude->GetY(), pdude->GetZ(), pdude->m_dRot, pdude->m_stockpile.m_sHitPoints,
				pdude->m_stockpile.m_sNumBullets, pdude->m_stockpile.m_sNumShells, (int)pdude->GetCurrentWeapon(),
				(int)pdude->m_state, (long)prealm->m_time.GetGameTime());
			// every dude in the realm (a network game: each copy's view of all players, to compare)
			fprintf(f, "dudes");
			for (CListNode<CThing>* pln = prealm->m_aclassHeads[CThing::CDudeID].m_pnNext;
				pln != &(prealm->m_aclassTails[CThing::CDudeID]); pln = pln->m_pnNext)
				{
				CDude* pd = (CDude*)pln->m_powner;
				fprintf(f, " %d:%.0f,%.0f,%d,%d", (int)pd->m_sDudeNum, pd->GetX(), pd->GetZ(), (int)pd->m_stockpile.m_sHitPoints, (int)pd->GetCurrentWeapon());
				}
			fprintf(f, "\n");
			fclose(f);
			char szFinal[1024];
			snprintf(szFinal, sizeof(szFinal), "%s/dude.state", pszDir ? pszDir : ".");
			rename(szPath, szFinal);
			}
		}
#endif
	}

// Full-screen play: the strip's text and the weapon bar's numbers, for the overlay
static void FillFullScreenHud(IOSTouchHud* phud)
	{
	phud->bFullScreen = 1;
	phud->iHealth = -1;
	phud->iAmmo = -1;
	if (!s_prealm)
		return;
	ScoreGetStatusText(s_prealm, phud->szStatus, sizeof(phud->szStatus), phud->szGoal, sizeof(phud->szGoal));
	// (counted from the first frame played, not the realm's clock: that already ran
	// through the level's intro screen)
	if (s_prealm->m_time.GetGameTime() >= s_lGoalUntil)
		phud->szGoal[0] = '\0';
	if (s_pdude)
		{
		// As the bar shows it: a percentage of full health (at least 1 while alive)
		int iHp = s_pdude->m_sOrigHitPoints > 0 ? s_pdude->m_stockpile.m_sHitPoints * 100 / s_pdude->m_sOrigHitPoints : 0;
		if (iHp < 1 && s_pdude->m_stockpile.m_sHitPoints > 0)
			iHp = 1;
		phud->iHealth = s_pdude->IsDead() ? 0 : iHp;
		phud->iKevlar = s_pdude->m_stockpile.m_sKevlarLayers;
		phud->bDead = s_pdude->IsDead() ? 1 : 0;
		CDude::WeaponType wt = s_pdude->GetCurrentWeapon();
		for (int i = 0; i < IOSGAME_WHEEL_SLICES; i++)
			if (s_aWheel[i].type == wt)
				{
				phud->pszWeapon = s_aWheel[i].pszName;
				CThing::ClassIDType id;
				int16_t* psNum = NULL;
				s_pdude->GetWeaponInfo(wt, &id, &psNum);
				phud->iAmmo = (wt == CDude::SemiAutomatic || !psNum) ? -1 : *psNum;	// the machine gun never runs out
				}
		}
	}

static void TopBar(IOSTouchHud* phud)
	{
	// The game's status strip: the top 40 of 480 lines; its text the left ~650 of
	// wideScreenWidth; "Population N" ends near 165, "Hostiles" starts near 295.
	double w = wideScreenWidth > 0 ? wideScreenWidth : 640;
	phud->afTopBar[0] = 0; phud->afTopBar[1] = 0; phud->afTopBar[2] = 1; phud->afTopBar[3] = 40.0f / 480.0f;
	phud->afTopText[0] = 0; phud->afTopText[1] = 0; phud->afTopText[2] = (float)(650.0 / w); phud->afTopText[3] = 40.0f / 480.0f;
	phud->afTopGap[0] = (float)(170.0 / w); phud->afTopGap[1] = 0;
	phud->afTopGap[2] = (float)(290.0 / w); phud->afTopGap[3] = 40.0f / 480.0f;
	}

// A text field has the focus: the menus' player name, host name and address to connect to,
// the network dialogs' chat line (an REdit shown, with every parent shown)
static bool EditHasFocus(void)
	{
	RGuiItem* pgui = RGuiItem::ms_pguiFocus;
	if (!pgui || pgui->m_type != RGuiItem::Edit)
		return false;
	for (RGuiItem* p = pgui; p; p = p->GetParent())
		if (!p->m_sVisible)
			return false;
	return true;
	}

void IOSGame_Present(void* pSDLWindow)
	{
	s_uPresents++;
	// The iOS keyboard comes up while a text field has the focus, and goes with it (unless
	// the tray's keyboard asked for it). Its letters reach the field as key presses.
	{
	static bool s_bEditKeys = false;
	static RGuiItem* s_pguiEdit = NULL;
	const bool bEdit = EditHasFocus();
	if (bEdit && RGuiItem::ms_pguiFocus != s_pguiEdit)
		{
		// The caret after the text, so the keyboard's delete key takes the old text away
		// (it starts at the front: a phone has no arrow keys to move it)
		REdit* pedit = (REdit*)RGuiItem::ms_pguiFocus;
		pedit->m_sCaretPos = (int16_t)strlen(pedit->m_szText);
		pedit->Compose();
		}
	s_pguiEdit = bEdit ? RGuiItem::ms_pguiFocus : NULL;
	if (bEdit != s_bEditKeys)
		{
		s_bEditKeys = bEdit;
		if (bEdit)
			SDL_StartTextInput();
		else if (!s_bKeyboard)
			SDL_StopTextInput();
#ifdef POSTAL_RIG
		fprintf(stderr, "RIG KEYBOARD: %s\n", bEdit ? "up" : "down");
#endif
		}
	}
	bool bPlaying = (s_uPresents - s_uLastPlay) <= 1 && s_pdude != NULL;
	if (!bPlaying)
		{
		s_prealm = NULL;
		s_pdude = NULL;
		}
	// (Out of play the game's menus go back with their own BACK item: WishPiX/Menu/menu.cpp)
	int iMode = bPlaying ? IOSTOUCH_GAMEPLAY : IOSTOUCH_HIDDEN;

	if (!s_bLevelsSent && bPlaying)
		{
		LoadLevelNames();
		const char* apsz[IOSGAME_MAX_LEVELS];
		for (int i = 0; i < s_ctLevels; i++)
			apsz[i] = s_aszLevel[i];
		IOSTouch_SetLevels(apsz, s_ctLevels);
		s_bLevelsSent = true;
		}

	IOSTouchHud hud;
	memset(&hud, 0, sizeof(hud));
	// (no status strip in full-screen play: TopBar's rectangles stay empty)
	hud.bCheatOn = s_bCheat;
	FillFullScreenHud(&hud);
	hud.bNextLevel = (bPlaying && s_bNextLevelNow) ? 1 : 0;
	hud.bNetGame = (bPlaying && s_bNetGame) ? 1 : 0;
	hud.uLevel = s_uLevel;
	// The crosshair and EXECUTE, as PlayFrame found them (only it may touch the dude:
	// a frame shown just after a level is torn down still has the old one)
	if (bPlaying && s_bCrossNow && s_pcamera && s_pcamera->m_pimFilm
		&& s_pcamera->m_pimFilm->m_sWidth > 0 && s_pcamera->m_pimFilm->m_sHeight > 0)
		{
		// (the camera is the play info's and lives until IOSGame_LevelGone; the film is
		// the whole screen in full-screen play). The target if it's on the screen, else
		// the fixed spot.
		const float fW = (float)s_pcamera->m_pimFilm->m_sWidth, fH = (float)s_pcamera->m_pimFilm->m_sHeight;
		for (int iTry = s_bCrossOnTarget ? 0 : 1; iTry < 2 && !hud.bCrosshair; iTry++)
			{
			const int16_t sX = iTry == 0 ? s_sTargetSceneX : s_sCrossSceneX;
			const int16_t sY = iTry == 0 ? s_sTargetSceneY : s_sCrossSceneY;
			const float fX = (float)(sX - s_pcamera->m_sScene2FilmX) / fW;
			const float fY = (float)(sY - s_pcamera->m_sScene2FilmY) / fH;
			if (fX >= 0.0f && fX <= 1.0f && fY >= 0.0f && fY <= 1.0f)
				{
				hud.bCrosshair = 1;
				hud.fCrossX = fX;
				hud.fCrossY = fY;
				hud.bCrossOnTarget = iTry == 0 ? 1 : 0;
				}
			}
		hud.bFiring = (s_in.ulButtons & IOSTOUCH_FIRE) ? 1 : 0;
		}
	// EXECUTE's button: while a press would execute someone; kept up 0.25 s after,
	// so a victim at the edge of reach doesn't make it flicker
	static uint32_t s_ulExecUntil = 0;
	const uint32_t ulNow = SDL_GetTicks();
	if (bPlaying && s_bCanExecNow)
		s_ulExecUntil = ulNow + 250;
	else if (!bPlaying || !s_bAliveNow)
		s_ulExecUntil = 0;
	hud.bCanExecute = (int32_t)(s_ulExecUntil - ulNow) > 0 ? 1 : 0;

	static unsigned s_uDrawn = 0;
	unsigned req = IOSTouch_Update(pSDLWindow, iMode, &hud, ++s_uDrawn);
	IOSTouch_ReadInput(&s_in);
	if (!bPlaying)
		{
		// Out of play (menus, cutscenes, loading) the buttons can't ask for
		// anything; drop what may have come in on the way out, so nothing
		// fires later at the wrong moment.
		memset(&s_in, 0, sizeof(s_in));
		s_ctRestart = 0;
		req = 0;
		(void)IOSTouch_TakeLevelPick();
		s_iWantWeapon = -1;
		return;
		}

	if (s_bNetGame)
		{
		// A network game: no saving, loading, cheat or level list (their buttons are hidden;
		// anything that came in on the way is dropped). MENU, the keyboard, photos and the
		// host's NEXT LEVEL go on below.
		req &= ~(IOSTOUCH_REQ_SAVESCREEN | IOSTOUCH_REQ_QUICKSAVE | IOSTOUCH_REQ_LOADSCREEN
			| IOSTOUCH_REQ_QUICKLOAD | IOSTOUCH_REQ_CHEAT | IOSTOUCH_REQ_LEVEL);
		(void)IOSTouch_TakeLevelPick();
		}

	if (req & IOSTOUCH_REQ_MENU)			s_uPlayReq |= IOSGAME_PLAY_MENU;
	if (req & IOSTOUCH_REQ_SAVESCREEN)	s_uPlayReq |= IOSGAME_PLAY_SAVESCREEN;
	if (req & IOSTOUCH_REQ_QUICKSAVE)	s_uPlayReq |= IOSGAME_PLAY_QUICKSAVE;
	if (req & IOSTOUCH_REQ_LOADSCREEN)
		{
		s_iNext = IOSGAME_NEXT_LOADSCREEN;
		s_uPlayReq |= IOSGAME_PLAY_ASKABORT;
		}
	if (req & IOSTOUCH_REQ_QUICKLOAD)
		{
		// Only leave the level if there is a quick save to load
		RFile file;
		if (file.Open((char*)IOSGame_QuickSaveFile(), "rb", RFile::LittleEndian) == 0)
			{
			file.Close();
			s_iNext = IOSGAME_NEXT_QUICKLOAD;
			s_uPlayReq |= IOSGAME_PLAY_ABORT;
			}
		else
			IOSTouch_ShowMessage("No quick save yet: hold SAVE to make one", 2.5);
		}
	if (req & IOSTOUCH_REQ_CHEAT)
		SetCheat(!s_bCheat);
	int iPick = IOSTouch_TakeLevelPick();
	if (iPick >= 0 && iPick < s_ctLevels)
		{
		s_iNext = IOSGAME_NEXT_LEVEL;
		s_sNextRealm = (int16_t)iPick;
		s_uPlayReq |= IOSGAME_PLAY_ABORT;
		}
	if (req & IOSTOUCH_REQ_KEYBOARD)
		{
		s_bKeyboard = !s_bKeyboard;
		if (s_bKeyboard)
			SDL_StartTextInput();
		else
			SDL_StopTextInput();
		}
	// Camera
	if (req & IOSTOUCH_REQ_PHOTO)
		s_iPhoto = PHOTO_ONE;
	// Dead: a tap anywhere restarts the level (sent for a few frames, like a held key)
	if (req & IOSTOUCH_REQ_RESTART)
		s_ctRestart = 3;
	// NEXT LEVEL: the next-level key, as F1 (play.cpp: the game's own end-of-level check and path)
	if ((req & IOSTOUCH_REQ_NEXTLEVEL) && s_bNextLevelNow)
		s_uPlayReq |= IOSGAME_PLAY_NEXTLEVEL;
	}

unsigned IOSGame_TakePlayRequests(void)
	{
	unsigned u = s_uPlayReq;
	s_uPlayReq = 0;
	return u;
	}

int IOSGame_TakeNext(int16_t* psRealm)
	{
	int i = s_iNext;
	s_iNext = IOSGAME_NEXT_NONE;
	if (psRealm)
		*psRealm = s_sNextRealm;
	return i;
	}

////////////////////////////////////////////////////////////////////////////////
// Input
////////////////////////////////////////////////////////////////////////////////
static double ScreenAngle(float x, float y)
	{
	// Screen terms (right +, up +) to the dude's rotation: 0 east, 90 up the screen
	double d = atan2((double)y, (double)x) * 180.0 / M_PI;
	if (d < 0)
		d += 360.0;
	return d;
	}

// The move stick: false while it isn't pushed
static bool IOSGame_MoveStick(double* pdVel, double* pdAngle)
	{
	float x = s_in.fMoveX, y = s_in.fMoveY;
	double v = sqrt((double)x * x + (double)y * y);
	if (v < 0.01)
		return false;
	*pdVel = v > 1.0 ? 1.0 : v;
	*pdAngle = ScreenAngle(x, y);
	return true;
	}

// The game's weapon key that takes the dude one step towards iWant (dude.cpp's
// rules: keys 1-9 are the weapons from the machine gun to the flamethrower (5 again: the
// heatseekers); 10 steps through the mines; 0 through no weapon and the double barrel)
static U32 NetWeaponKey(int iWant)
	{
	if (iWant >= CDude::SemiAutomatic && iWant <= CDude::FlameThrower)
		return INPUT_WEAPON_0 + ((U32)iWant << INPUT_WEAPONS_BIT);
	switch (iWant)
		{
		case CDude::ProximityMine:
		case CDude::TimedMine:
		case CDude::BouncingBettyMine:
			return INPUT_WEAPON_10;
		case CDude::DoubleBarrel:
			return INPUT_WEAPON_0;
		default:
			return 0;
		}
	}

U64 IOSGame_Input(U64 input)
	{
	if (s_ctRestart > 0)
		{
		s_ctRestart--;
		if (s_pdude && s_pdude->IsDead())
			input |= INPUT_REVIVE;				// dead: a tap restarts the level (the game's revive key)
		}
	// Dead: FIRE restarts the level (the game's revive key), but only a fresh press:
	// a FIRE (or aim stick) still held from the fight that killed him must be let go first
	static bool s_bReviveArmed = false;
	bool bDead = s_pdude && s_pdude->IsDead();
	if (bDead)
		{
		if (!(s_in.ulButtons & IOSTOUCH_FIRE))
			s_bReviveArmed = true;
		else if (s_bReviveArmed)
			input |= INPUT_REVIVE;
		}
	else
		s_bReviveArmed = false;
	if ((s_in.ulButtons & IOSTOUCH_FIRE) && !bDead)	input |= INPUT_FIRE;
	if (s_in.ulButtons & IOSTOUCH_DUCK)			input |= INPUT_DUCK;
	if (s_in.ulButtons & IOSTOUCH_EXECUTE)		input |= INPUT_EXECUTE;
	// POSTAL 2015 runs by default (its run key walks). The stick walks below its
	// edge and runs at the edge (the overlay sets IOSTOUCH_RUN there).
	if (s_in.fMoveX != 0 || s_in.fMoveY != 0)
		{
		if (s_in.ulButtons & IOSTOUCH_RUN)
			input |= INPUT_RUN;
		else
			input &= ~INPUT_RUN;
		}
	if (s_in.ulButtons & IOSTOUCH_NEXTWEAPON)	input |= INPUT_WEAPON_NEXT;
	if (s_in.ulButtons & IOSTOUCH_PREVWEAPON)	input |= INPUT_WEAPON_PREV;
	if (s_in.iSelectWeapon > 0 && s_pdude)
		{
		if (s_bNetGame)
			{
			// A network game: the dude is changed only through his input (sent to every
			// player), so the pick is asked for with the game's own weapon keys
			s_iWantWeapon = s_in.iSelectWeapon - 1;
			s_ctWantFrames = 12;
			}
		else if (s_pdude->SetWeapon((CDude::WeaponType)(s_in.iSelectWeapon - 1), false))
			PlaySample(g_smidLoadedWeapon, SampleMaster::UserFeedBack);	// as NEXT/PREV do
		}
	if (s_iWantWeapon >= 0)
		{
		const int iCur = s_pdude ? (int)s_pdude->GetCurrentWeapon() : -1;
		if (!s_bNetGame || !s_pdude || bDead || iCur == s_iWantWeapon || --s_ctWantFrames < 0)
			s_iWantWeapon = -1;
		else if (!(input & INPUT_WEAPONS_MASK))
			input |= NetWeaponKey(s_iWantWeapon);
		}
	if (s_bNetGame)
		{
		// A network game: the sticks go in the input too (dude.cpp reads every dude's from his own)
		double dVel = 0.0, dMove = 0.0, dAim = 0.0;
		const bool bMove = IOSGame_MoveStick(&dVel, &dMove);
		const bool bAim = s_in.bAim && !bDead;
		if (bAim)
			dAim = ScreenAngle(s_in.fAimX, s_in.fAimY);
		input = (input & ~INPUT_IOS_STICKS_MASK) | InputIOSPackSticks(bMove, dVel, dMove, bAim, dAim);
		}
	return input;
	}

bool IOSGame_Move(double* pdVel, double* pdAngle)
	{
	// (a network game: the dude reads it from his input instead -- and never a controller's
	// stick from here, which would steer every player's dude)
	if (s_bNetGame)
		{
		*pdVel = 0.0;
		*pdAngle = 0.0;
		return true;
		}
	return IOSGame_MoveStick(pdVel, pdAngle);
	}

bool IOSGame_Aim(double* pdAngle)
	{
	if (!s_in.bAim || s_bNetGame)
		return false;
	*pdAngle = ScreenAngle(s_in.fAimX, s_in.fAimY);
	return true;
	}

bool IOSGame_HoldsGame(void)
	{
	return IOSTouch_HoldsGame() != 0;
	}

const char* IOSGame_QuickSaveFile(void)
	{
	return "savegame/quick.gme";
	}

