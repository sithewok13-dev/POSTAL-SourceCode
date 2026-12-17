/* POSTAL for iOS: the touch overlay (UIKit, ARC). See IOSTouch.h.

   A thin view over SDL's: it hands UIKit's touches to the plain C core (IOSTouchCore.c, which the Linux harness tests) and
   draws what the core says. It never calls the game: IOSTouch_Update
   returns requests, IOSTouch_ReadInput plain input values.

   Ported from Serious Sam's ios/IOSTouch.m (the view, the wheel's drawing,
   the level list, the settings). */

#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "SDL.h"
#include "SDL_syswm.h"
#include "IOSTouch.h"
#include "IOSTouchCore.h"
#include "IOSPhotos.h"

/* Kept in the app's settings (the house keys; each app keeps its own) */
#define KEY_SHOW_FPS    @"iosTouchShowFps"
#define KEY_SHOW_CAMERA @"iosTouchShowCamera"
#define KEY_CROSSHAIR   @"iosTouchCrosshairMode"
#define KEY_CROSS_SIZE  @"iosTouchCrosshairSize"
/* (the cheat icon is not kept: the cheat itself starts off each launch, and the icon with it) */

#define CAMERA_SOUND 1108 /* iOS's shutter */


/* ---------------------------------------------------------------- the wheel's icons */
/* As the game hands them over (IOSTouch_SetWeaponIcon), per slice, in the three tints */
static id _aIconImages[IOSTOUCH_WPN_MAX][3];
static unsigned int _uIconGen = 0;

static CGImageRef MakeImageRGBA(const unsigned char *pub, int w, int h)
{
  CFDataRef data = CFDataCreate(NULL, pub, (CFIndex)w * h * 4);
  CGDataProviderRef dp = CGDataProviderCreateWithCFData(data);
  CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
  CGImageRef im = CGImageCreate(w, h, 8, 32, (size_t)w * 4, cs, (CGBitmapInfo)kCGBitmapByteOrderDefault | (CGBitmapInfo)kCGImageAlphaLast,
                                dp, NULL, true, kCGRenderingIntentDefault);
  CGColorSpaceRelease(cs);
  CGDataProviderRelease(dp);
  CFRelease(data);
  return im;
}

/* ---------------------------------------------------------------- looks */
static UIColor *Grey(CGFloat w, CGFloat a) { return [UIColor colorWithWhite:w alpha:a]; }
static UIColor *Gold(CGFloat a) { return [UIColor colorWithRed:1.0 green:0.78 blue:0.25 alpha:a]; }
static UIColor *PanelGold(CGFloat a) { return [UIColor colorWithRed:1.0 green:0.75 blue:0.24 alpha:a]; } /* (the house HUD panel's chips, NEXT LEVEL) */
static UIColor *RingBlue(void) { return [UIColor colorWithRed:0.47 green:0.78 blue:1.0 alpha:0.95]; }

static UIFont *CondensedBold(CGFloat size)
{
#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 160000
  if (@available(iOS 16.0, *)) return [UIFont systemFontOfSize:size weight:UIFontWeightBold width:UIFontWidthCondensed];
#endif
  return [UIFont boldSystemFontOfSize:size - 1];
}

static NSAttributedString *Symbol(NSString *name, CGFloat size, UIColor *colour)
{
  UIImageSymbolConfiguration *cfg = [UIImageSymbolConfiguration configurationWithPointSize:size weight:UIImageSymbolWeightSemibold];
  UIImage *img = [UIImage systemImageNamed:name withConfiguration:cfg];
  if (!img) return nil;
  NSTextAttachment *att = [[NSTextAttachment alloc] init];
  att.image = [img imageWithTintColor:colour renderingMode:UIImageRenderingModeAlwaysOriginal];
  return [NSAttributedString attributedStringWithAttachment:att];
}

/* The cheat icon: a hand grenade, POSTAL style -- an oval body with its
   grooves, the fuse head and lever on top, the pin's ring at the side.
   Drawn once per colour (gold: the cheat on; grey: off). */
static UIImage *GrenadeImage(CGFloat size, UIColor *body, UIColor *metal)
{
  UIGraphicsImageRenderer *r = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(size, size)];
  return [r imageWithActions:^(UIGraphicsImageRendererContext *ctx) {
    CGContextRef c = ctx.CGContext;
    const CGFloat s = size;
    /* the body */
    CGRect rb = CGRectMake(s * 0.24, s * 0.30, s * 0.46, s * 0.60);
    UIBezierPath *pb = [UIBezierPath bezierPathWithOvalInRect:rb];
    [body setFill];
    [pb fill];
    /* its grooves: two across, one down */
    CGContextSaveGState(c);
    [pb addClip];
    CGContextSetStrokeColorWithColor(c, [UIColor colorWithWhite:0.0 alpha:0.45].CGColor);
    CGContextSetLineWidth(c, fmax(1.0, s * 0.045));
    for (int i = 1; i <= 2; i++) {
      const CGFloat y = rb.origin.y + rb.size.height * i / 3.0;
      CGContextMoveToPoint(c, rb.origin.x, y);
      CGContextAddLineToPoint(c, CGRectGetMaxX(rb), y);
    }
    CGContextMoveToPoint(c, CGRectGetMidX(rb), rb.origin.y);
    CGContextAddLineToPoint(c, CGRectGetMidX(rb), CGRectGetMaxY(rb));
    CGContextStrokePath(c);
    CGContextRestoreGState(c);
    /* the fuse head */
    [metal setFill];
    [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(s * 0.36, s * 0.18, s * 0.22, s * 0.15) cornerRadius:s * 0.03] fill];
    /* the lever, down the right side */
    UIBezierPath *pl = [UIBezierPath bezierPath];
    [pl moveToPoint:CGPointMake(s * 0.56, s * 0.20)];
    [pl addLineToPoint:CGPointMake(s * 0.80, s * 0.26)];
    [pl addLineToPoint:CGPointMake(s * 0.74, s * 0.62)];
    pl.lineWidth = fmax(1.2, s * 0.07);
    pl.lineCapStyle = kCGLineCapRound;
    pl.lineJoinStyle = kCGLineJoinRound;
    [metal setStroke];
    [pl stroke];
    /* the pin's ring, at the top left */
    UIBezierPath *pr = [UIBezierPath bezierPathWithOvalInRect:CGRectMake(s * 0.08, s * 0.08, s * 0.24, s * 0.24)];
    pr.lineWidth = fmax(1.0, s * 0.055);
    [pr stroke];
    UIBezierPath *pp = [UIBezierPath bezierPath];
    [pp moveToPoint:CGPointMake(s * 0.28, s * 0.24)];
    [pp addLineToPoint:CGPointMake(s * 0.38, s * 0.25)];
    pp.lineWidth = fmax(1.0, s * 0.05);
    [pp stroke];
  }];
}

/* A slice's colour: round the colour wheel, by slice */
static void SliceColour(int i, int n, CGFloat *pr, CGFloat *pg, CGFloat *pb)
{
  UIColor *c = [UIColor colorWithHue:(n > 0 ? (CGFloat)i / n : 0) saturation:0.55 brightness:0.85 alpha:1.0];
  CGFloat a;
  [c getRed:pr green:pg blue:pb alpha:&a];
}

static UIBezierPath *WedgePath(CGPoint c, CGFloat deg0, CGFloat deg1, CGFloat r0, CGFloat r1)
{
  /* UIKit's angles go clockwise (y down) */
  const CGFloat a0 = -deg1 * M_PI / 180.0, a1 = -deg0 * M_PI / 180.0;
  UIBezierPath *p = [UIBezierPath bezierPathWithArcCenter:c radius:r1 startAngle:a0 endAngle:a1 clockwise:YES];
  [p addArcWithCenter:c radius:r0 startAngle:a1 endAngle:a0 clockwise:NO];
  [p closePath];
  return p;
}

static CGPoint AtDeg(CGPoint c, double deg, double r)
{
  return CGPointMake(c.x + r * cos(deg * M_PI / 180.0), c.y - r * sin(deg * M_PI / 180.0));
}

/* "v0.1.57", or "v0.1.57 (57)" where the build number isn't already its end */
static NSString *VersionText(void)
{
  NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
  id ver = [info objectForKey:@"CFBundleShortVersionString"];
  id build = [info objectForKey:@"CFBundleVersion"];
  if (![ver isKindOfClass:[NSString class]] || [ver length] == 0) ver = @"?";
  if ([build isKindOfClass:[NSString class]] && [build length] > 0 && ![build isEqualToString:ver]
      && ![ver hasSuffix:[@"." stringByAppendingString:build]]) {
    return [NSString stringWithFormat:@"v%@ (%@)", ver, build];
  }
  return [NSString stringWithFormat:@"v%@", ver];
}

/* The level list sits on this, which keeps the touches on it */
@interface IOSTouchPanel : UIView
@end
@implementation IOSTouchPanel
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
@end

/* What the open wheel was last drawn for */
typedef struct {
  int ct, hot, bCancel, bTapMode, iCurrent;
  int aiState[IOSTOUCH_WPN_MAX], aiCount[IOSTOUCH_WPN_MAX];
  unsigned int uIconGen;
  double cx, cy, r1;
} WheelKey;

@interface IOSTouchOverlay : UIView <UITableViewDataSource, UITableViewDelegate> {
  UILabel *aViews[BTN_COUNT];
  CAShapeLayer *aRings[BTN_COUNT];
  CALayer *cheatIcon;
  UIImage *cheatOn, *cheatOff;
  int bCheatIconOn;
  UIView *stickBase, *stickKnob;
  UIView *aimBase, *aimKnob;   /* the aim stick (as the move stick) */
  /* the crosshair (where his shots go): a layer under every view (so under the buttons and sticks, over the
     game), its dark outline and its white (red while firing) marks; made once, only moved */
  CALayer *crossLayer;
  CAShapeLayer *crossOutline, *crossMarks;
  UIBezierPath *aCrossPath[4][2]; /* (made once: per size, the usual and the locked-on look) */
  int iCrossLook; /* what it was set for: -1 none yet, else bit 0 red (firing), bit 1 locked, bits 2-3 the size */
  /* AIM's panel (under the tray): its backing, the rows' names, the chips (drawn where the core says) */
  UIView *aimPanel;
  UILabel *aAimRowNames[AIMROW_COUNT];
  UILabel *aAimChips[AIMROW_COUNT][4];
  UINotificationFeedbackGenerator *doneTap;
  CAShapeLayer *aimFireRing;   /* ...its faint ring where it starts to fire */
  UIView *aTrayBack[2];
  UILabel *versionLabel, *fpsLabel, *messageLabel;
  /* full screen: the game's info, drawn over the game (no panel) */
  UILabel *statusLabel, *goalLabel, *healthLabel, *weaponLabel, *deadLabel;
  NSString *infoKey;
  int iFpsLabel;
  double tMessageShown;
  UIView *cameraFlash;
  /* the wheel */
  UIView *wheelView;
  CAShapeLayer *wheelDisc, *wheelNeedle;
  CAShapeLayer *aSlices[IOSTOUCH_WPN_MAX];
  CALayer *aIcons[IOSTOUCH_WPN_MAX];
  UILabel *aCounts[IOSTOUCH_WPN_MAX], *aNames[IOSTOUCH_WPN_MAX];
  UILabel *midTitle, *midCount, *midHint, *cancelLabel;
  int bWheelShown;
  WheelKey wheelKey;
  /* the level list */
  IOSTouchPanel *levelPanel;
  UILabel *levelTitle;
  UIButton *levelClose;
  UITableView *levelTable;
  /* haptics */
  UISelectionFeedbackGenerator *selTick;
  UIImpactFeedbackGenerator *lightTap;
  /* the settings as saved */
  int bFpsSaved, bCameraSaved, iCrossSaved, iCrossSizeSaved;
  int bExecWanted, bExecShownNow, bExecFading; /* EXECUTE: whether it should show, whether it does (fading in or shown) */
  int iLooksKey;
}
- (void)refresh;
- (void)cameraFeedback:(int)bLight;
- (void)drawInfoInContext:(CGContextRef)c width:(CGFloat)w height:(CGFloat)h;
@end

@implementation IOSTouchOverlay

static CAShapeLayer *MakeRing(void)
{
  CAShapeLayer *ring = [CAShapeLayer layer];
  ring.fillColor = [UIColor clearColor].CGColor;
  ring.strokeColor = RingBlue().CGColor;
  ring.lineWidth = 3.0;
  ring.strokeEnd = 0.0;
  ring.hidden = YES;
  return ring;
}

static UIView *MakeBack(CGFloat corner)
{
  UIView *v = [[UIView alloc] initWithFrame:CGRectZero];
  v.backgroundColor = Grey(0.0, 0.55);
  v.layer.cornerRadius = corner;
  v.layer.borderWidth = 1.5;
  v.layer.borderColor = Grey(1.0, 0.4).CGColor;
  v.userInteractionEnabled = NO;
  v.hidden = YES;
  return v;
}

static UILabel *MakeLabel(CGFloat size, CGFloat alpha)
{
  UILabel *l = [[UILabel alloc] initWithFrame:CGRectZero];
  l.textAlignment = NSTextAlignmentCenter;
  l.textColor = Grey(1.0, alpha);
  l.font = [UIFont systemFontOfSize:size weight:UIFontWeightSemibold];
  l.userInteractionEnabled = NO;
  l.hidden = YES;
  return l;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  self = [super initWithFrame:frame];
  if (!self) return nil;
  self.backgroundColor = [UIColor clearColor];
  self.opaque = NO;
  self.multipleTouchEnabled = YES;
  self.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;

  /* the settings: no FPS, the camera icon on, the crosshair on Target (the cheat icon starts hidden) */
  IOSTouchCore *k = IOSTouchCore_Settings();
  NSUserDefaults *d = [NSUserDefaults standardUserDefaults];
  k->bShowFps = [d boolForKey:KEY_SHOW_FPS] ? 1 : 0;
  if ([d objectForKey:KEY_SHOW_CAMERA]) k->bShowCamera = [d boolForKey:KEY_SHOW_CAMERA] ? 1 : 0;
  if ([d objectForKey:KEY_CROSSHAIR]) k->iCrosshairMode = (int)[d integerForKey:KEY_CROSSHAIR]; /* (a bad value reads as TARGET) */
  if ([d objectForKey:KEY_CROSS_SIZE]) k->iCrosshairSize = (int)[d integerForKey:KEY_CROSS_SIZE]; /* (a bad value reads as DOT; never chosen: DOT) */
  bFpsSaved = k->bShowFps;
  bCameraSaved = k->bShowCamera;
  iCrossSaved = k->iCrosshairMode;
  iCrossSizeSaved = k->iCrosshairSize;

  for (int i = 0; i < 2; i++) {
    aTrayBack[i] = MakeBack(IOSTOUCH_TRAY_BACK);
    [self addSubview:aTrayBack[i]];
  }

  for (int b = 0; b < BTN_COUNT; b++) {
    UILabel *l = [[UILabel alloc] initWithFrame:CGRectZero];
    l.textAlignment = NSTextAlignmentCenter;
    l.textColor = Grey(1.0, 0.92);
    l.numberOfLines = 2;
    l.adjustsFontSizeToFitWidth = YES;
    l.minimumScaleFactor = 0.6;
    l.layer.borderWidth = 1.5;
    l.layer.borderColor = Grey(1.0, 0.65).CGColor;
    /* (clipped to its rounded corners: a UILabel's background is drawn square
       otherwise -- the square "shadow" behind FIRE, DUCK and EXECUTE in
       build 0.1.12; the hold ring and the cheat icon are inside it) */
    l.clipsToBounds = YES;
    l.userInteractionEnabled = NO;
    l.hidden = YES;
    aViews[b] = l;
    aRings[b] = MakeRing();
    [l.layer addSublayer:aRings[b]];
    [self addSubview:l];
  }
  /* the tray over the rest */
  for (int b = BTN_TRAY_FIRST; b <= BTN_TRAY_LAST; b++) [self bringSubviewToFront:aViews[b]];
  [self insertSubview:aTrayBack[0] belowSubview:aViews[BTN_TRAY_FIRST]];
  [self insertSubview:aTrayBack[1] belowSubview:aViews[BTN_TRAY_FIRST]];
  /* AIM's panel, over the tray */
  aimPanel = MakeBack(14.0);
  aimPanel.backgroundColor = Grey(0.0, 0.62);
  [self addSubview:aimPanel];
  for (int row = 0; row < AIMROW_COUNT; row++) {
    aAimRowNames[row] = MakeLabel(13, 0.92);
    aAimRowNames[row].font = [UIFont boldSystemFontOfSize:13];
    aAimRowNames[row].textAlignment = NSTextAlignmentLeft;
    aAimRowNames[row].text = [NSString stringWithUTF8String:IOSTouchCore_AimRowName(row)];
    [self addSubview:aAimRowNames[row]];
    for (int i = 0; i < 4; i++) {
      UILabel *c = MakeLabel(11, 0.95);
      c.font = [UIFont boldSystemFontOfSize:11];
      c.adjustsFontSizeToFitWidth = YES;
      c.minimumScaleFactor = 0.7;
      c.layer.cornerRadius = IOSTOUCH_CHIP_H * 0.5;
      c.layer.borderWidth = 1.5;
      c.clipsToBounds = YES;
      c.text = [NSString stringWithUTF8String:IOSTouchCore_AimChipLabel(row, i)];
      aAimChips[row][i] = c;
      [self addSubview:c];
    }
  }

  UIColor *white = Grey(1.0, 0.92);
  NSAttributedString *s;
  if ((s = Symbol(@"keyboard", 14, white))) aViews[BTN_TRAY_KEYS].attributedText = s;
  else aViews[BTN_TRAY_KEYS].text = @"TYPE";
  if ((s = Symbol(@"camera", 13, white))) aViews[BTN_TRAY_CAMERA].attributedText = s;
  else aViews[BTN_TRAY_CAMERA].text = @"CAM";
  cheatIcon = [CALayer layer];
  cheatIcon.contentsGravity = kCAGravityResizeAspect;
  [aViews[BTN_CHEAT].layer addSublayer:cheatIcon];
  bCheatIconOn = -1;


  stickBase = [[UIView alloc] initWithFrame:CGRectMake(0, 0, IOSTOUCH_STICK_RADIUS * 2, IOSTOUCH_STICK_RADIUS * 2)];
  stickBase.backgroundColor = Grey(1.0, 0.08);
  stickBase.layer.cornerRadius = IOSTOUCH_STICK_RADIUS;
  stickBase.layer.borderWidth = 1.5;
  stickBase.layer.borderColor = Grey(1.0, 0.45).CGColor;
  stickBase.userInteractionEnabled = NO;
  stickBase.hidden = YES;
  stickKnob = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 48, 48)];
  stickKnob.backgroundColor = Grey(1.0, 0.30);
  stickKnob.layer.cornerRadius = 24;
  stickKnob.layer.borderWidth = 1.5;
  stickKnob.layer.borderColor = Grey(1.0, 0.45).CGColor;
  stickKnob.userInteractionEnabled = NO;
  stickKnob.hidden = YES;
  [self addSubview:stickBase];
  [self addSubview:stickKnob];
  /* the aim stick: the move stick's look, a faint ring at IOSTOUCH_AIM_FIRE_ON; its knob reddens while it fires */
  aimBase = [[UIView alloc] initWithFrame:CGRectMake(0, 0, IOSTOUCH_AIM_RADIUS * 2, IOSTOUCH_AIM_RADIUS * 2)];
  aimBase.backgroundColor = Grey(1.0, 0.08);
  aimBase.layer.cornerRadius = IOSTOUCH_AIM_RADIUS;
  aimBase.layer.borderWidth = 1.5;
  aimBase.layer.borderColor = Grey(1.0, 0.45).CGColor;
  aimBase.userInteractionEnabled = NO;
  aimBase.hidden = YES;
  aimFireRing = [CAShapeLayer layer];
  aimFireRing.frame = aimBase.bounds;
  aimFireRing.path = [UIBezierPath bezierPathWithArcCenter:CGPointMake(IOSTOUCH_AIM_RADIUS, IOSTOUCH_AIM_RADIUS)
                                                    radius:IOSTOUCH_AIM_RADIUS * IOSTOUCH_AIM_FIRE_ON
                                                startAngle:0 endAngle:2 * M_PI clockwise:YES].CGPath;
  aimFireRing.fillColor = [UIColor clearColor].CGColor;
  aimFireRing.strokeColor = [UIColor colorWithRed:1.0 green:0.45 blue:0.4 alpha:0.35].CGColor;
  aimFireRing.lineWidth = 1.0;
  [aimBase.layer addSublayer:aimFireRing];
  aimKnob = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 48, 48)];
  aimKnob.backgroundColor = Grey(1.0, 0.30);
  aimKnob.layer.cornerRadius = 24;
  aimKnob.layer.borderWidth = 1.5;
  aimKnob.layer.borderColor = Grey(1.0, 0.45).CGColor;
  aimKnob.userInteractionEnabled = NO;
  aimKnob.hidden = YES;
  [self addSubview:aimBase];
  [self addSubview:aimKnob];

  versionLabel = MakeLabel(10, 0.55);
  versionLabel.font = [UIFont monospacedDigitSystemFontOfSize:10 weight:UIFontWeightMedium];
  versionLabel.shadowColor = Grey(0.0, 0.6);
  versionLabel.shadowOffset = CGSizeMake(0, 1);
  versionLabel.text = VersionText();
  [versionLabel sizeToFit];
  versionLabel.bounds = CGRectMake(0, 0, versionLabel.bounds.size.width + 8, IOSTOUCH_VERSION_H);
  [self addSubview:versionLabel];

  fpsLabel = MakeLabel(11, 0.85);
  fpsLabel.font = [UIFont monospacedDigitSystemFontOfSize:11 weight:UIFontWeightSemibold];
  fpsLabel.backgroundColor = Grey(0.0, 0.35);
  fpsLabel.layer.cornerRadius = 9.0;
  fpsLabel.clipsToBounds = YES;
  fpsLabel.text = @"-- FPS";
  iFpsLabel = -2;
  [self addSubview:fpsLabel];

  messageLabel = MakeLabel(12, 0.95);
  messageLabel.backgroundColor = Grey(0.0, 0.6);
  messageLabel.layer.cornerRadius = 11.0;
  messageLabel.clipsToBounds = YES;
  [self addSubview:messageLabel];

  cameraFlash = [[UIView alloc] initWithFrame:self.bounds];
  cameraFlash.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  cameraFlash.backgroundColor = [UIColor whiteColor];
  cameraFlash.alpha = 0.0;
  cameraFlash.userInteractionEnabled = NO;
  [self addSubview:cameraFlash];


  selTick = [[UISelectionFeedbackGenerator alloc] init];
  lightTap = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
  doneTap = [[UINotificationFeedbackGenerator alloc] init];

  statusLabel = MakeLabel(13, 1.0);
  goalLabel = MakeLabel(12, 1.0);
  healthLabel = MakeLabel(13, 1.0);
  weaponLabel = MakeLabel(12, 1.0);
  deadLabel = MakeLabel(17, 1.0);
  deadLabel.numberOfLines = 2;
  for (UILabel *l in @[ statusLabel, goalLabel, healthLabel, weaponLabel, deadLabel ]) {
    l.lineBreakMode = NSLineBreakByTruncatingTail;
    l.backgroundColor = [UIColor clearColor];
    [self addSubview:l];
  }
  healthLabel.textAlignment = NSTextAlignmentLeft;

  [self makeCrosshair];
  [self makeWheel];
  [self makeLevelPanel];
  iLooksKey = -1;
  return self;
}

/* ---------------------------------------------------------------- layout */
- (void)placeButton:(int)b
{
  const IOSTouchButton *p = &IOSTouchCore_Get()->aButtons[b];
  UILabel *l = aViews[b];
  const CGRect r = CGRectMake(0, 0, p->hw * 2, p->r * 2);
  if (!CGRectEqualToRect(l.bounds, r)) {
    l.bounds = r;
    l.layer.cornerRadius = p->r;
    aRings[b].frame = r;
    aRings[b].path = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(r, 2.5, 2.5) cornerRadius:p->r - 2.5].CGPath;
    if (b == BTN_CHEAT) cheatIcon.frame = CGRectInset(r, p->r * 0.22, p->r * 0.22); /* (inside the round button, as the others' glyphs) */
    [self styleButton:b];
  }
  const CGPoint c = CGPointMake(p->x, p->y);
  if (!CGPointEqualToPoint(l.center, c)) l.center = c;
}

/* Fonts and fills (sizes follow the layout: an iPad's pills are taller) */
- (void)styleButton:(int)b
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const IOSTouchButton *p = &k->aButtons[b];
  UILabel *l = aViews[b];
  const CGFloat ph = k->fPillH;
  if (b == BTN_FIRE) {
    l.font = [UIFont boldSystemFontOfSize:16];
    l.backgroundColor = [UIColor colorWithRed:0.59 green:0.08 blue:0.08 alpha:0.52];
    l.layer.borderColor = [UIColor colorWithRed:1.0 green:0.6 blue:0.5 alpha:0.75].CGColor;
  }
  else if (b == BTN_DUCK || b == BTN_EXECUTE) {
    /* one line, as big as fits across 80% of the circle (EXECUTE), 12 pt at most, never under 9 */
    l.numberOfLines = 1;
    NSString *t = [NSString stringWithUTF8String:p->label];
    const CGFloat w12 = [t sizeWithAttributes:@{ NSFontAttributeName : [UIFont boldSystemFontOfSize:12] }].width;
    const CGFloat size = w12 > 0 ? fmax(9.0, fmin(12.0, 12.0 * (p->r * 2 * 0.80) / w12)) : 12.0;
    l.font = [UIFont boldSystemFontOfSize:size];
    l.minimumScaleFactor = 9.0 / size;
  }
  else if (b == BTN_BACK) {
    l.font = [UIFont boldSystemFontOfSize:10]; /* (as SAVE, LOAD, MENU) */
  }
  else if (!p->bPill && b >= BTN_NEXTWPN && b <= BTN_MENU) {
    l.font = [UIFont boldSystemFontOfSize:(b <= BTN_PREVWPN ? 9 : 10)]; /* (the house's 22 pt round top row) */
  }
  else if (b == BTN_NEXTWPN || b == BTN_PREVWPN) {
    l.font = [UIFont boldSystemFontOfSize:fmax(7.0, ph * 0.27)];
  }
  else if (b == BTN_SAVE || b == BTN_LOAD || b == BTN_MENU) {
    l.font = [UIFont boldSystemFontOfSize:fmax(8.0, ph * 0.33)];
  }
  else if (b == BTN_NEXTLEVEL) {
    /* the gold pill: white bold letters, one line */
    l.numberOfLines = 1;
    l.font = [UIFont boldSystemFontOfSize:15];
    l.textColor = Grey(1.0, 1.0);
    l.layer.borderWidth = 2.0;
  }
  else if (b >= BTN_TRAY_FIRST) {
    l.font = [UIFont boldSystemFontOfSize:9];
  }
  if (b != BTN_FIRE && b != BTN_NEXTLEVEL) l.backgroundColor = Grey(0.12, 0.52);
  if (b == BTN_CAMERA) {
    /* (a glyph inside the round button, about the size of SAVE's letters' block) */
    NSAttributedString *s = Symbol(@"camera.fill", fmin(16.0, fmax(10.0, p->r * 0.7)), Grey(1.0, 0.92));
    if (s) l.attributedText = s;
    else l.text = @"CAM";
  }
  if (b == BTN_CHEAT) {
    const CGFloat sz = fmax(16.0, p->r * 2 * 0.56);
    cheatOn = GrenadeImage(sz, [UIColor colorWithRed:0.95 green:0.72 blue:0.18 alpha:1.0], Grey(0.92, 1.0));
    cheatOff = GrenadeImage(sz, [UIColor colorWithRed:0.42 green:0.47 blue:0.30 alpha:1.0], Grey(0.75, 1.0));
    bCheatIconOn = -1;
  }
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  const CGRect bnds = self.bounds;
  const UIEdgeInsets in = self.safeAreaInsets;
  IOSTouchCore_Layout(bnds.size.width, bnds.size.height, in.left, in.top, in.right, in.bottom);
  for (int b = 0; b < BTN_COUNT; b++) [self placeButton:b];
  const IOSTouchCore *k = IOSTouchCore_Get();
  fpsLabel.frame = CGRectMake(k->rFps.x0, k->rFps.y0, k->rFps.x1 - k->rFps.x0, k->rFps.y1 - k->rFps.y0);
  memset(&wheelKey, 0, sizeof(wheelKey)); /* (drawn afresh) */
  [self placeLevelPanel];
  iLooksKey = -1;
  [self refresh];
}

static void SetFrameOf(UIView *v, const IOSTouchRect *r)
{
  const CGRect f = CGRectMake(r->x0, r->y0, r->x1 - r->x0, r->y1 - r->y0);
  if (!CGRectEqualToRect(v.frame, f)) v.frame = f;
}

- (void)setRing:(int)b progress:(CGFloat)f
{
  [self setRingLayer:aRings[b] progress:f];
}

- (void)setRingLayer:(CAShapeLayer *)ring progress:(CGFloat)f
{
  const BOOL bHide = f <= 0.0;
  if (ring.hidden != bHide) ring.hidden = bHide;
  if (!bHide && ring.strokeEnd != f) ring.strokeEnd = f;
}

/* ---------------------------------------------------------------- refresh */
/* Everything as the core says, after every touch and frame */
- (void)refresh
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const double now = CACurrentMediaTime();
  [CATransaction begin];
  [CATransaction setDisableActions:YES];

  /* buttons: shown, lit (100%) or idle (65%), switches in gold */
  char buf[64];
  for (int b = 0; b < BTN_COUNT; b++) {
    UILabel *l = aViews[b];
    const int bShown = IOSTouchCore_IsShown(b);
    if (b == BTN_EXECUTE) {
      bExecWanted = bShown; /* (it fades in and out: after this transaction, fadeExecute) */
      if (!bShown) continue;
    }
    else {
      if (l.hidden == bShown) l.hidden = !bShown;
      if (!bShown) continue;
    }
    [self placeButton:b]; /* (the tray changes with what it holds; the strip when FPS is switched) */
    const int bLit = IOSTouchCore_IsLit(b), bOn = IOSTouchCore_IsOn(b);
    /* (NEXT LEVEL: at full, as the lit switches: the gold pill is the prompt) */
    CGFloat alpha = (bLit || bOn || b >= BTN_TRAY_FIRST || b == BTN_NEXTLEVEL) ? 1.0 : IOSTOUCH_IDLE_ALPHA;
    if (l.alpha != alpha && !(b == BTN_EXECUTE && bExecFading)) l.alpha = alpha;
    if (b == BTN_NEXTLEVEL) {
      l.backgroundColor = PanelGold(bLit ? 0.9 : 0.65);
      l.layer.borderColor = PanelGold(1.0).CGColor;
    }
    else if (b != BTN_FIRE) {
      UIColor *bg = bLit ? Grey(1.0, 0.30) : Grey(0.12, 0.52);
      l.backgroundColor = bg;
      l.layer.borderColor = bOn ? Gold(0.95).CGColor : Grey(1.0, 0.65).CGColor;
    }
    const char *label = IOSTouchCore_Label(b, buf, sizeof(buf));
    if (label[0] && b != BTN_TRAY_KEYS && b != BTN_TRAY_CAMERA) {
      NSString *t = [NSString stringWithUTF8String:label];
      if (![l.text isEqualToString:t]) l.text = t;
    }
  }
  /* the cheat icon: gold while the cheat is on */
  if (bCheatIconOn != (k->hud.bCheatOn != 0)) {
    bCheatIconOn = k->hud.bCheatOn != 0;
    cheatIcon.contents = (__bridge id)(bCheatIconOn ? cheatOn : cheatOff).CGImage;
  }

  /* rings */
  [self setRing:BTN_SAVE progress:k->fSaveRing];
  [self setRing:BTN_LOAD progress:k->fLoadRing];
  [self setRing:BTN_MENU progress:k->fMenuRing];
  [self setRing:BTN_NEXTWPN progress:k->afWheelRing[0]];
  [self setRing:BTN_PREVWPN progress:k->afWheelRing[1]];
  [self setRing:BTN_TRAY_AIM progress:k->fAimRing];

  /* the stick, only under the thumb */
  if (k->bStickActive && k->iMode == IOSTOUCH_GAMEPLAY) {
    stickBase.center = CGPointMake(k->fStickOX, k->fStickOY);
    stickKnob.center = CGPointMake(k->fStickOX + k->fStickX * IOSTOUCH_STICK_RADIUS, k->fStickOY + k->fStickY * IOSTOUCH_STICK_RADIUS);
    stickBase.hidden = stickKnob.hidden = NO;
  }
  else {
    stickBase.hidden = stickKnob.hidden = YES;
  }
  /* the aim stick, the same way */
  if (k->bAimStick && k->iMode == IOSTOUCH_GAMEPLAY) {
    aimBase.center = CGPointMake(k->fAimStickOX, k->fAimStickOY);
    aimKnob.center = CGPointMake(k->fAimStickOX + k->fAimStickX * IOSTOUCH_AIM_RADIUS, k->fAimStickOY + k->fAimStickY * IOSTOUCH_AIM_RADIUS);
    aimKnob.backgroundColor = k->bAimFiring ? [UIColor colorWithRed:0.85 green:0.2 blue:0.15 alpha:0.55] : Grey(1.0, 0.30);
    aimBase.hidden = aimKnob.hidden = NO;
  }
  else {
    aimBase.hidden = aimKnob.hidden = YES;
  }

  /* the tray's backings and the version */
  const int bTray = k->bTrayOpen && k->iMode == IOSTOUCH_GAMEPLAY;
  for (int i = 0; i < 2; i++) {
    const int bShow = bTray && i < k->ctTrayRows && k->arTrayBack[i].bValid;
    if (bShow) SetFrameOf(aTrayBack[i], &k->arTrayBack[i]);
    if (aTrayBack[i].hidden == bShow) aTrayBack[i].hidden = !bShow;
  }
  /* (the build stamp hides while AIM's panel is open: the panel is where it was) */
  const int bVersion = bTray && !k->bAimPanelOpen;
  if (bVersion) versionLabel.center = CGPointMake(k->fVersionX, k->fVersionY);
  if (versionLabel.hidden == bVersion) versionLabel.hidden = !bVersion;
  [self syncAimPanel:bTray];

  /* the FPS readout (not under the open tray) */
  SetFrameOf(fpsLabel, &k->rFps);
  const int bFps = k->bShowFps && k->iMode == IOSTOUCH_GAMEPLAY && !(bTray && !k->bFpsInStrip);
  if (fpsLabel.hidden == bFps) fpsLabel.hidden = !bFps;
  if (iFpsLabel != k->iFpsShown) {
    iFpsLabel = k->iFpsShown;
    fpsLabel.text = k->iFpsShown < 0 ? @"-- FPS" : [NSString stringWithFormat:@"%d FPS", k->iFpsShown];
  }

  /* the message */
  const int bMsg = IOSTouchCore_MessageShows(now) && k->iMode == IOSTOUCH_GAMEPLAY;
  if (bMsg && tMessageShown != k->tMessage) {
    tMessageShown = k->tMessage;
    messageLabel.text = [NSString stringWithUTF8String:k->szMessage] ?: @"";
    const CGSize sz = [messageLabel sizeThatFits:CGSizeMake(self.bounds.size.width - 40, 22)];
    messageLabel.bounds = CGRectMake(0, 0, fmin(sz.width + 24, self.bounds.size.width - 24), 22);
  }
  if (bMsg) {
    /* under NEXT LEVEL while it shows */
    CGFloat my = k->fMessageY;
    if (IOSTouchCore_IsShown(BTN_NEXTLEVEL)) {
      const IOSTouchButton *n = &k->aButtons[BTN_NEXTLEVEL];
      my = fmax(my, n->y + n->r + 4.0 + 11.0);
    }
    const CGPoint mc = CGPointMake(k->fMessageX, my);
    if (!CGPointEqualToPoint(messageLabel.center, mc)) messageLabel.center = mc;
  }
  if (messageLabel.hidden == bMsg) messageLabel.hidden = !bMsg;


  [self refreshInfo];
  [self refreshCrosshair];
  [self syncWheel];
  [self syncLevels];
  [CATransaction commit];
  [self fadeExecute];

  /* haptics */
  IOSTouchCore *w = IOSTouchCore_Settings();
  if (w->ctWheelTicks > 0) {
    if (k->bWheelOpen) [selTick selectionChanged];
    w->ctWheelTicks = 0;
  }
  if (w->ctLevelTicks > 0) {
    [selTick selectionChanged];
    w->ctLevelTicks = 0;
  }
  if (w->ctAimFireTicks > 0) {
    [lightTap impactOccurred]; /* (the aim stick began to fire) */
    w->ctAimFireTicks = 0;
  }
  if (w->ctCameraTaps > 0) {
    [lightTap impactOccurred];
    w->ctCameraTaps = 0;
  }
  if (w->ctNextLevelTaps > 0) {
    [lightTap impactOccurred]; /* (NEXT LEVEL) */
    w->ctNextLevelTaps = 0;
  }
  if (w->ctPanelTicks > 0) {
    [selTick selectionChanged]; /* (a chip of AIM's panel) */
    w->ctPanelTicks = 0;
  }
  if (w->ctPanelResets > 0) {
    [doneTap notificationOccurred:UINotificationFeedbackTypeSuccess]; /* (a row, or everything, back to the defaults) */
    w->ctPanelResets = 0;
  }
  [self saveSettings];
}

- (void)saveSettings
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  NSUserDefaults *d = [NSUserDefaults standardUserDefaults];
  if (bFpsSaved != k->bShowFps) { bFpsSaved = k->bShowFps; [d setBool:(k->bShowFps ? YES : NO) forKey:KEY_SHOW_FPS]; }
  if (bCameraSaved != k->bShowCamera) { bCameraSaved = k->bShowCamera; [d setBool:(k->bShowCamera ? YES : NO) forKey:KEY_SHOW_CAMERA]; }
  if (iCrossSaved != k->iCrosshairMode) { iCrossSaved = k->iCrosshairMode; [d setInteger:(NSInteger)k->iCrosshairMode forKey:KEY_CROSSHAIR]; }
  if (iCrossSizeSaved != k->iCrosshairSize) { iCrossSizeSaved = k->iCrosshairSize; [d setInteger:(NSInteger)k->iCrosshairSize forKey:KEY_CROSS_SIZE]; }
}

/* ---------------------------------------------------------------- AIM's panel */
/* As the core lays it out: the backing, each shown row's name and its chips (the chosen one gold) */
- (void)syncAimPanel:(int)bTray
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const int bOpen = bTray && k->bAimPanelOpen;
  if (aimPanel.hidden == bOpen) aimPanel.hidden = !bOpen;
  if (bOpen) SetFrameOf(aimPanel, &k->rAimPanel);
  for (int row = 0; row < AIMROW_COUNT; row++) {
    const int bRow = bOpen && IOSTouchCore_AimRowShown(row);
    UILabel *n = aAimRowNames[row];
    if (n.hidden == bRow) n.hidden = !bRow;
    if (bRow) {
      IOSTouchRect r = IOSTouchCore_AimRowNameRect(row);
      r.x0 += IOSTOUCH_PANEL_PAD_X;
      SetFrameOf(n, &r);
    }
    for (int i = 0; i < 4; i++) {
      UILabel *c = aAimChips[row][i];
      const int bChip = bRow && i < IOSTouchCore_AimChips(row);
      if (c.hidden == bChip) c.hidden = !bChip;
      if (!bChip) continue;
      const IOSTouchRect r = IOSTouchCore_AimChipRect(row, i);
      SetFrameOf(c, &r);
      const int bChosen = IOSTouchCore_AimChipChosen(row, i);
      c.backgroundColor = bChosen ? PanelGold(0.45) : Grey(1.0, 0.10);
      c.layer.borderColor = bChosen ? PanelGold(1.0).CGColor : Grey(1.0, 0.45).CGColor;
    }
  }
  if (bOpen) {
    [self bringSubviewToFront:aimPanel];
    for (int row = 0; row < AIMROW_COUNT; row++) {
      [self bringSubviewToFront:aAimRowNames[row]];
      for (int i = 0; i < 4; i++) [self bringSubviewToFront:aAimChips[row][i]];
    }
  }
}

/* ---------------------------------------------------------------- the game's info (full screen) */
/* White letters with a soft dark shadow, no panel. (No stroke outline: the system font's
   glyphs are built from overlapping parts, and a stroke draws their seams inside the letters.) */
static NSAttributedString *Outlined(NSString *str, UIFont *font, UIColor *colour)
{
  NSShadow *sh = [[NSShadow alloc] init];
  sh.shadowColor = Grey(0.0, 0.9);
  sh.shadowOffset = CGSizeMake(0, 1);
  sh.shadowBlurRadius = 3.0;
  return [[NSAttributedString alloc] initWithString:(str ?: @"")
                                         attributes:@{ NSFontAttributeName : font, NSForegroundColorAttributeName : colour,
                                                       NSShadowAttributeName : sh }];
}

static UIFont *StatusFont(CGFloat size) { return [UIFont systemFontOfSize:size weight:UIFontWeightBold]; }
static UIFont *GoalFont(CGFloat size) { return [UIFont systemFontOfSize:size weight:UIFontWeightSemibold]; }

/* The status line's size: always this (it never shrinks as icons come and go -- it drops to the row
   under the top row instead), smaller only where even that row is too narrow */
#define STATUS_FONT 12.0

/* The biggest size from `from` down to IOSTOUCH_STATUS_MIN_FONT at which the status line (and the
   goal, a point smaller) fit width w; 0 if none */
static CGFloat StatusFits(NSString *st, NSString *goal, CGFloat w, CGFloat from)
{
  for (CGFloat size = from; size >= IOSTOUCH_STATUS_MIN_FONT - 1e-6; size -= 0.5) {
    const CGFloat ws = [st sizeWithAttributes:@{ NSFontAttributeName : StatusFont(size) }].width + 4.0;
    const CGFloat wg = goal.length ? [goal sizeWithAttributes:@{ NSFontAttributeName : GoalFont(size - 1.0) }].width + 4.0 : 0.0;
    if (ws <= w && wg <= w) return size;
  }
  return 0.0;
}

static void PlaceLine(UILabel *l, NSAttributedString *text, CGFloat x0, CGFloat x1, CGFloat cy, CGFloat h)
{
  l.attributedText = text;
  l.frame = CGRectMake(x0, cy - h * 0.5, x1 - x0, h);
  l.hidden = NO;
}

- (void)refreshInfo
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const IOSTouchHud *h = &k->hud;
  const int bShow = k->iMode == IOSTOUCH_GAMEPLAY && h->bFullScreen;
  IOSTouchRect rt, r2;
  if (bShow) IOSTouchCore_StatusRects(&rt, &r2);
  /* made again only when something it shows changed */
  NSString *key = bShow ? [NSString stringWithFormat:@"%s|%s|%d|%d|%d|%s|%d|%.1f,%.1f|%.1f|%.0f", h->szStatus, h->szGoal, h->iHealth,
                                     h->iKevlar, h->iAmmo, h->pszWeapon ? h->pszWeapon : "", h->bDead, rt.x0, rt.x1, k->fInfoY,
                                     self.bounds.size.width]
                        : @"";
  if ([key isEqualToString:(infoKey ?: @"-")]) return;
  infoKey = key;
  for (UILabel *l in @[ statusLabel, goalLabel, healthLabel, weaponLabel, deadLabel ]) l.hidden = YES;
  IOSTouchCore_SetStatusBottom(0.0);
  if (!bShow) return;

  /* the status line (and the goal under it) between the top row's groups, shrunk to fit; where even the
     smallest size doesn't fit, in the row under the top row (across the screen) */
  NSString *st = [NSString stringWithUTF8String:h->szStatus] ?: @"";
  NSString *goal = [NSString stringWithUTF8String:h->szGoal] ?: @"";
  if (st.length || goal.length) {
    /* in the top row at STATUS_FONT if it fits between the buttons showing now, else the row under it
       (same size; smaller only if even that is too narrow) -- centred on the screen either way */
    CGFloat size = rt.bValid ? StatusFits(st, goal, rt.x1 - rt.x0, STATUS_FONT) : 0.0;
    const IOSTouchRect *r = &rt;
    if (size < STATUS_FONT) {
      r = &r2;
      size = StatusFits(st, goal, r2.x1 - r2.x0, STATUS_FONT);
      if (size <= 0.0) size = IOSTOUCH_STATUS_MIN_FONT; /* (then it is cut short, with "...") */
    }
    const CGFloat rh = r->y1 - r->y0;
    const CGFloat ys = goal.length ? r->y0 + rh * 0.30 : (r->y0 + r->y1) * 0.5;
    if (st.length) PlaceLine(statusLabel, Outlined(st, StatusFont(size), Grey(1.0, 1.0)), r->x0, r->x1, ys, size + 6.0);
    if (goal.length) PlaceLine(goalLabel, Outlined(goal, GoalFont(size - 1.0), Gold(1.0)), r->x0, r->x1, r->y0 + rh * 0.74, size + 5.0);
    /* NEXT LEVEL goes under the status line (below the top row, or this, if lower) */
    IOSTouchCore_SetStatusBottom(fmax(statusLabel.hidden ? 0.0 : CGRectGetMaxY(statusLabel.frame),
                                      goalLabel.hidden ? 0.0 : CGRectGetMaxY(goalLabel.frame)));
  }

  /* health (red below 20) and kevlar, bottom left */
  if (h->iHealth >= 0) {
    UIColor *c = h->iHealth < 20 ? [UIColor colorWithRed:1.0 green:0.25 blue:0.2 alpha:1.0] : Grey(1.0, 1.0);
    NSMutableAttributedString *t = [[NSMutableAttributedString alloc] init];
    [t appendAttributedString:Outlined(@"\u2665\uFE0E ", StatusFont(14), [UIColor colorWithRed:0.95 green:0.15 blue:0.15 alpha:1.0])];
    [t appendAttributedString:Outlined([NSString stringWithFormat:@"%d", h->iHealth], StatusFont(14), c)];
    if (h->iKevlar > 0) [t appendAttributedString:Outlined([NSString stringWithFormat:@"   ARMOR %d", h->iKevlar], StatusFont(12), Grey(1.0, 1.0))];
    PlaceLine(healthLabel, t, k->fHealthX, k->fHealthX + 220.0, k->fInfoY, 20.0);
  }
  /* the weapon in hand, bottom centre */
  if (h->pszWeapon && h->pszWeapon[0]) {
    NSString *name = [NSString stringWithUTF8String:h->pszWeapon] ?: [NSString stringWithCString:h->pszWeapon encoding:NSWindowsCP1252StringEncoding];
    NSString *t = h->iAmmo >= 0 ? [NSString stringWithFormat:@"%@  %d", name ?: @"", h->iAmmo] : (name ?: @"");
    PlaceLine(weaponLabel, Outlined(t, GoalFont(13), Grey(1.0, 1.0)), k->fWeaponX - 120.0, k->fWeaponX + 120.0, k->fInfoY, 20.0);
  }
  /* dead */
  if (h->bDead) {
    PlaceLine(deadLabel, Outlined(@"You died: tap the screen to restart", StatusFont(17), Grey(1.0, 1.0)),
              k->left + 20.0, k->right - 20.0, k->fDeadY, 48.0);
  }
}

/* The game's info as it shows now (not the buttons, icons or messages), onto a w x h screenshot (IOSPhotos) */
- (void)drawInfoInContext:(CGContextRef)c width:(CGFloat)w height:(CGFloat)h
{
  const CGSize b = self.bounds.size;
  if (b.width <= 0 || b.height <= 0 || self.hidden) return;
  CGContextSaveGState(c);
  CGContextScaleCTM(c, w / b.width, h / b.height);
  for (UILabel *l in @[ statusLabel, goalLabel, healthLabel, weaponLabel, deadLabel ]) {
    if (l.hidden) continue;
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, l.frame.origin.x, l.frame.origin.y);
    [l.layer renderInContext:c];
    CGContextRestoreGState(c);
  }
  CGContextRestoreGState(c);
}

/* ---------------------------------------------------------------- the crosshair */
/* LARGE: a ring 30 pt across, four short ticks outside it (up, down, left, right) and a dot in the middle:
   white marks 2 pt wide over the same in black 5 pt wide (an outline that reads on snow and on dark
   ground); red while FIRE is held. Locked on someone (Target mode, the game says so) the ring is drawn
   smaller (CROSS_R_LOCKED), the ticks and dot as they are. MEDIUM and SMALL: the same at 70% and 50%
   (the lines a little thinner). DOT: a small white dot with a thin dark outline, a little bigger when
   locked on. AIM's panel picks the size. Its layer sits under every view and takes no touches. */
#define CROSS_R      15.0
#define CROSS_R_LOCKED 12.0
#define CROSS_TICK0  18.0
#define CROSS_TICK1  25.0
#define CROSS_DOT    1.6
#define CROSS_SIZE   56.0
#define CROSS_DOT_R  2.6  /* DOT */
#define CROSS_DOT_R_LOCKED 3.6
static const CGFloat _afCrossScale[4] = { 1.0, 0.7, 0.5, 1.0 };
static const CGFloat _afCrossLine[4] = { 2.0, 1.8, 1.6, 0.0 };    /* the white marks (DOT: filled) */
static const CGFloat _afCrossEdge[4] = { 5.0, 4.4, 3.8, 2.0 };    /* the dark outline under them */
static UIBezierPath *CrossPath(int iSize, int bLocked)
{
  const CGPoint c = CGPointMake(CROSS_SIZE * 0.5, CROSS_SIZE * 0.5);
  if (iSize == IOSTOUCH_CROSS_DOT) {
    const CGFloat r = bLocked ? CROSS_DOT_R_LOCKED : CROSS_DOT_R;
    return [UIBezierPath bezierPathWithArcCenter:c radius:r startAngle:0 endAngle:2 * M_PI clockwise:YES];
  }
  const CGFloat k = _afCrossScale[iSize];
  UIBezierPath *p = [UIBezierPath bezierPathWithArcCenter:c radius:(bLocked ? CROSS_R_LOCKED : CROSS_R) * k startAngle:0 endAngle:2 * M_PI clockwise:YES];
  for (int i = 0; i < 4; i++) {
    const CGFloat dx = (i == 0) - (i == 1), dy = (i == 2) - (i == 3);
    [p moveToPoint:CGPointMake(c.x + dx * CROSS_TICK0 * k, c.y + dy * CROSS_TICK0 * k)];
    [p addLineToPoint:CGPointMake(c.x + dx * CROSS_TICK1 * k, c.y + dy * CROSS_TICK1 * k)];
  }
  const CGFloat d = fmax(1.0, CROSS_DOT * k);
  [p moveToPoint:CGPointMake(c.x + d, c.y)];
  [p addArcWithCenter:c radius:d startAngle:0 endAngle:2 * M_PI clockwise:YES]; /* (the dot: a tiny ring, stroked) */
  return p;
}

- (void)makeCrosshair
{
  for (int z = 0; z < 4; z++) {
    for (int l = 0; l < 2; l++) aCrossPath[z][l] = CrossPath(z, l);
  }
  UIBezierPath *p = aCrossPath[IOSTOUCH_CROSS_LARGE][0];
  NSDictionary *none = @{ @"position" : [NSNull null], @"hidden" : [NSNull null], @"bounds" : [NSNull null],
                          @"strokeColor" : [NSNull null], @"fillColor" : [NSNull null], @"path" : [NSNull null],
                          @"lineWidth" : [NSNull null] };
  crossLayer = [CALayer layer];
  crossLayer.bounds = CGRectMake(0, 0, CROSS_SIZE, CROSS_SIZE);
  crossLayer.opacity = 0.9;
  crossLayer.hidden = YES;
  crossLayer.actions = none;
  crossOutline = [CAShapeLayer layer];
  crossOutline.frame = crossLayer.bounds;
  crossOutline.path = p.CGPath;
  crossOutline.fillColor = [UIColor clearColor].CGColor;
  crossOutline.strokeColor = Grey(0.0, 0.8).CGColor;
  crossOutline.lineWidth = 5.0;
  crossOutline.lineCap = kCALineCapRound;
  crossOutline.actions = none;
  crossMarks = [CAShapeLayer layer];
  crossMarks.frame = crossLayer.bounds;
  crossMarks.path = p.CGPath;
  crossMarks.fillColor = [UIColor clearColor].CGColor;
  crossMarks.strokeColor = Grey(1.0, 1.0).CGColor;
  crossMarks.lineWidth = 2.0;
  crossMarks.lineCap = kCALineCapRound;
  crossMarks.actions = none;
  [crossLayer addSublayer:crossOutline];
  [crossLayer addSublayer:crossMarks];
  [self.layer insertSublayer:crossLayer atIndex:0]; /* (under every view's layer) */
  iCrossLook = -1;
}

/* Every frame: where the game says, at once (no animation), red while firing, the locked look while locked,
   at the size AIM's panel picked */
- (void)refreshCrosshair
{
  double x, y;
  const int bShow = IOSTouchCore_CrosshairShows(&x, &y);
  if (crossLayer.hidden == bShow) crossLayer.hidden = !bShow;
  if (!bShow) return;
  crossLayer.position = CGPointMake(x, y);
  const IOSTouchHud *h = &IOSTouchCore_Get()->hud;
  const int bLocked = h->bCrossOnTarget && IOSTouchCore_CrosshairMode() == IOSTOUCH_CROSS_TARGET;
  const int iSize = IOSTouchCore_CrosshairSize();
  const int iLook = (h->bFiring ? 1 : 0) | (bLocked ? 2 : 0) | (iSize << 2);
  if (iLook == iCrossLook) return;
  iCrossLook = iLook;
  CGPathRef path = aCrossPath[iSize][bLocked ? 1 : 0].CGPath; /* (all made once: only swapped) */
  crossOutline.path = path;
  crossMarks.path = path;
  crossOutline.lineWidth = _afCrossEdge[iSize];
  UIColor *colour = (iLook & 1) ? [UIColor colorWithRed:1.0 green:0.18 blue:0.12 alpha:1.0] : Grey(1.0, 1.0);
  if (iSize == IOSTOUCH_CROSS_DOT) {
    /* a filled dot over a dark ring as wide as the outline: 1 pt of dark shows round it */
    crossMarks.fillColor = colour.CGColor;
    crossMarks.strokeColor = [UIColor clearColor].CGColor;
    crossMarks.lineWidth = 0.0;
  }
  else {
    crossMarks.fillColor = [UIColor clearColor].CGColor;
    crossMarks.strokeColor = colour.CGColor;
    crossMarks.lineWidth = _afCrossLine[iSize];
  }
}

/* EXECUTE comes and goes with what the game says (IOSTouchCore_IsShown): a quick fade, not a pop */
#define EXECUTE_FADE 0.15
- (void)fadeExecute
{
  if (bExecWanted == bExecShownNow) return;
  bExecShownNow = bExecWanted;
  UILabel *l = aViews[BTN_EXECUTE];
  const CGFloat to = IOSTouchCore_IsLit(BTN_EXECUTE) ? 1.0 : IOSTOUCH_IDLE_ALPHA;
  [l.layer removeAllAnimations];
  bExecFading = 1;
  if (bExecShownNow) {
    if (l.hidden) {
      l.alpha = 0.0;
      l.hidden = NO;
    }
    [UIView animateWithDuration:EXECUTE_FADE delay:0 options:UIViewAnimationOptionBeginFromCurrentState
                     animations:^{ l.alpha = to; }
                     completion:^(BOOL done) { self->bExecFading = 0; }];
  }
  else {
    [UIView animateWithDuration:EXECUTE_FADE delay:0 options:UIViewAnimationOptionBeginFromCurrentState
                     animations:^{ l.alpha = 0.0; }
                     completion:^(BOOL done) {
                       self->bExecFading = 0;
                       if (!self->bExecShownNow) l.hidden = YES;
                     }];
  }
}

/* Right after a photo's pixels were taken (IOSPhotos), so none of this is in it */
- (void)cameraFeedback:(int)bLight
{
  [cameraFlash.layer removeAllAnimations];
  [self bringSubviewToFront:cameraFlash];
  cameraFlash.alpha = bLight ? 0.35 : 0.85;
  [UIView animateWithDuration:(bLight ? 0.12 : 0.3) delay:0
                      options:UIViewAnimationOptionCurveEaseOut | UIViewAnimationOptionAllowUserInteraction
                   animations:^{ self->cameraFlash.alpha = 0.0; } completion:nil];
  AudioServicesPlaySystemSound(CAMERA_SOUND);
  [lightTap impactOccurred];
}

/* ---------------------------------------------------------------- the wheel */
- (void)makeWheel
{
  wheelView = [[UIView alloc] initWithFrame:self.bounds];
  wheelView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  wheelView.backgroundColor = Grey(0.0, 0.45);
  wheelView.userInteractionEnabled = NO;
  wheelView.hidden = YES;
  wheelDisc = [CAShapeLayer layer];
  wheelDisc.fillColor = Grey(0.0, 0.85).CGColor;
  [wheelView.layer addSublayer:wheelDisc];
  for (int i = 0; i < IOSTOUCH_WPN_MAX; i++) {
    aSlices[i] = [CAShapeLayer layer];
    aSlices[i].lineJoin = kCALineJoinRound;
    aSlices[i].hidden = YES;
    [wheelView.layer addSublayer:aSlices[i]];
  }
  for (int i = 0; i < IOSTOUCH_WPN_MAX; i++) {
    aIcons[i] = [CALayer layer];
    aIcons[i].contentsGravity = kCAGravityResizeAspect;
    aIcons[i].magnificationFilter = kCAFilterNearest; /* (POSTAL's icons are pixel art) */
    aIcons[i].zPosition = 2.0;
    aIcons[i].hidden = YES;
    [wheelView.layer addSublayer:aIcons[i]];
    aCounts[i] = MakeLabel(9, 0.9);
    aCounts[i].font = [UIFont monospacedDigitSystemFontOfSize:9 weight:UIFontWeightSemibold];
    aCounts[i].layer.zPosition = 2.0;
    [wheelView addSubview:aCounts[i]];
    aNames[i] = MakeLabel(9, 0.9);
    aNames[i].numberOfLines = 2;
    aNames[i].adjustsFontSizeToFitWidth = YES;
    aNames[i].minimumScaleFactor = 0.5;
    aNames[i].layer.zPosition = 2.0;
    [wheelView addSubview:aNames[i]];
  }
  wheelNeedle = [CAShapeLayer layer];
  wheelNeedle.lineWidth = 3.0;
  wheelNeedle.lineCap = kCALineCapRound;
  wheelNeedle.fillColor = [UIColor clearColor].CGColor;
  wheelNeedle.strokeColor = Grey(1.0, 0.8).CGColor;
  wheelNeedle.zPosition = 2.0;
  wheelNeedle.hidden = YES;
  [wheelView.layer addSublayer:wheelNeedle];
  midTitle = MakeLabel(15, 1.0);
  midTitle.font = [UIFont boldSystemFontOfSize:15];
  midTitle.adjustsFontSizeToFitWidth = YES;
  midTitle.minimumScaleFactor = 0.5;
  midCount = MakeLabel(13, 0.9);
  midCount.font = [UIFont monospacedDigitSystemFontOfSize:13 weight:UIFontWeightSemibold];
  midHint = MakeLabel(10, 0.8);
  midHint.adjustsFontSizeToFitWidth = YES;
  midHint.minimumScaleFactor = 0.6;
  cancelLabel = MakeLabel(9, 0.6);
  cancelLabel.text = @"cancel";
  for (UILabel *l in @[ midTitle, midCount, midHint, cancelLabel ]) {
    l.layer.zPosition = 2.0;
    [wheelView addSubview:l];
  }
  [self addSubview:wheelView];
}

- (void)syncWheel
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const int bOpen = k->bWheelOpen && k->iMode == IOSTOUCH_GAMEPLAY;
  if (bOpen && !bWheelShown) {
    bWheelShown = 1;
    memset(&wheelKey, 0, sizeof(wheelKey));
    [self bringSubviewToFront:wheelView];
    [self bringSubviewToFront:aViews[k->iWheelButton]]; /* (its button over the dim) */
    [selTick prepare];
    wheelView.hidden = NO;
  }
  else if (!bOpen && bWheelShown) {
    bWheelShown = 0;
    wheelView.hidden = YES;
  }
  if (bWheelShown) [self drawWheel];
}

- (void)drawWheel
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  WheelKey key;
  memset(&key, 0, sizeof(key));
  key.ct = IOSTouchCore_WheelSlices();
  key.hot = IOSTouchCore_WheelPointed(&key.bCancel);
  key.bTapMode = k->bWheelTapMode;
  key.iCurrent = k->wpn.iCurrent;
  for (int i = 0; i < key.ct; i++) {
    key.aiState[i] = IOSTouchCore_WheelSliceState(i);
    key.aiCount[i] = IOSTouchCore_WheelSliceCount(i);
  }
  key.uIconGen = _uIconGen + 1;
  key.cx = k->fWheelCX;
  key.cy = k->fWheelCY;
  key.r1 = k->fWheelR1;
  const CGPoint c = CGPointMake(k->fWheelCX, k->fWheelCY);
  const double R0 = k->fWheelR0, R1 = k->fWheelR1;
  if (memcmp(&key, &wheelKey, sizeof(key)) != 0) {
    wheelKey = key;
    wheelView.frame = self.bounds;
    wheelDisc.path = [UIBezierPath bezierPathWithArcCenter:c radius:R1 + 14.0 startAngle:0 endAngle:2 * M_PI clockwise:YES].CGPath;
    const double width = IOSTouchCore_WheelSliceWidth();
    for (int i = 0; i < IOSTOUCH_WPN_MAX; i++) {
      const int bOn = i < key.ct;
      aSlices[i].hidden = !bOn;
      aIcons[i].hidden = YES;
      aCounts[i].hidden = aNames[i].hidden = YES;
      if (!bOn) continue;
      const int st = key.aiState[i], bHot = key.hot == i;
      const double deg = IOSTouchCore_WheelSliceDeg(i), half = width * 0.5 - 1.0;
      const double r1 = R1 + (bHot ? IOSTOUCH_WHEEL_POP : 0.0);
      CGFloat r, g, b;
      SliceColour(i, key.ct, &r, &g, &b);
      CGFloat fill = st == WSTATE_READY ? (bHot ? 0.85 : 0.50) : (st == WSTATE_NOAMMO ? 0.22 : 0.10);
      UIColor *cFill = st == WSTATE_READY ? [UIColor colorWithRed:r * fill green:g * fill blue:b * fill alpha:0.95]
                                          : Grey(fill, 0.9);
      aSlices[i].path = WedgePath(c, deg - half, deg + half, R0, r1).CGPath;
      aSlices[i].fillColor = cFill.CGColor;
      aSlices[i].strokeColor = (i == key.iCurrent) ? Grey(1.0, 0.95).CGColor
                               : (st == WSTATE_READY ? [UIColor colorWithRed:r green:g blue:b alpha:bHot ? 1.0 : 0.6].CGColor : Grey(0.4, 0.5).CGColor);
      aSlices[i].lineWidth = (i == key.iCurrent) ? 2.5 : 1.0;
      aSlices[i].zPosition = bHot ? 1.0 : 0.0;
      /* the icon (or the name) and the count under it, upright in the slice */
      const double rm = (R0 + r1) * 0.5 + (bHot ? 2.0 : 0.0);
      const double arc = rm * width * M_PI / 180.0;
      const double sz = fmin(fmin(34.0, arc * 0.78), (r1 - R0) * 0.55);
      const CGPoint m = AtDeg(c, deg, rm);
      const int cnt = key.aiCount[i];
      const CGFloat iy = m.y - (cnt >= 0 ? 6.0 : 0.0);
      id image = _aIconImages[i][st];
      if (image) {
        aIcons[i].frame = CGRectMake(m.x - sz * 0.5, iy - sz * 0.5, sz, sz);
        aIcons[i].contents = image;
        aIcons[i].hidden = NO;
      }
      else {
        /* no icon from the game (the Deathwad has none): its name */
        const char *name = IOSTouchCore_WheelSliceName(i);
        NSString *ns = [NSString stringWithUTF8String:(name[0] ? name : "?")];
        if (!ns) ns = [NSString stringWithCString:name encoding:NSWindowsCP1252StringEncoding];
        aNames[i].text = [(ns ?: @"?") stringByReplacingOccurrencesOfString:@" " withString:@"\n"];
        aNames[i].textColor = Grey(st == WSTATE_READY ? 1.0 : 0.6, st == WSTATE_NOTFOUND ? 0.45 : 0.95);
        aNames[i].bounds = CGRectMake(0, 0, fmax(sz, arc * 0.9), sz);
        aNames[i].center = CGPointMake(m.x, iy);
        aNames[i].hidden = NO;
      }
      if (cnt >= 0) {
        aCounts[i].text = [NSString stringWithFormat:@"%d", cnt];
        aCounts[i].textColor = Grey(st == WSTATE_READY ? 1.0 : 0.6, 0.95);
        aCounts[i].bounds = CGRectMake(0, 0, 30, 12);
        aCounts[i].center = CGPointMake(m.x, iy + sz * 0.5 + 6.0);
        aCounts[i].hidden = NO;
      }
    }
    /* the middle */
    const char *title, *hint;
    int count;
    IOSTouchCore_WheelMiddle(&title, &count, &hint);
    midTitle.text = [NSString stringWithUTF8String:title] ?: @"";
    midTitle.bounds = CGRectMake(0, 0, 2 * R0 - 16, 20);
    midTitle.center = CGPointMake(c.x, c.y - 14);
    midTitle.hidden = title[0] == 0;
    midCount.text = count >= 0 ? [NSString stringWithFormat:@"%d", count] : @"";
    midCount.bounds = CGRectMake(0, 0, 2 * R0 - 16, 16);
    midCount.center = CGPointMake(c.x, c.y + 3);
    midCount.hidden = count < 0;
    midHint.text = [NSString stringWithUTF8String:hint];
    midHint.bounds = CGRectMake(0, 0, 2 * R0 - 12, 14);
    midHint.center = CGPointMake(c.x, c.y + 19);
    midHint.hidden = NO;
    cancelLabel.bounds = CGRectMake(0, 0, 60, 12);
    cancelLabel.center = CGPointMake(c.x, c.y + (R0 + R1) * 0.5);
    cancelLabel.textColor = key.hot == IOSTOUCH_WHEEL_CANCEL ? Grey(1.0, 0.95) : Grey(0.6, 1.0);
    cancelLabel.hidden = NO;
  }
  double deg;
  if (IOSTouchCore_WheelNeedle(&deg)) {
    UIBezierPath *p = [UIBezierPath bezierPath];
    [p moveToPoint:AtDeg(c, deg, R0 * 0.55)];
    [p addLineToPoint:AtDeg(c, deg, R0 - 4.0)];
    wheelNeedle.path = p.CGPath;
    wheelNeedle.hidden = NO;
  }
  else {
    wheelNeedle.hidden = YES;
  }
}

/* ---------------------------------------------------------------- the level list */
- (void)makeLevelPanel
{
  levelPanel = [[IOSTouchPanel alloc] initWithFrame:CGRectZero];
  levelPanel.backgroundColor = Grey(0.0, 0.82);
  levelPanel.layer.cornerRadius = 18.0;
  levelPanel.layer.borderWidth = 1.5;
  levelPanel.layer.borderColor = Gold(0.8).CGColor;
  levelPanel.clipsToBounds = YES;
  levelPanel.hidden = YES;
  levelTitle = [[UILabel alloc] initWithFrame:CGRectZero];
  levelTitle.font = CondensedBold(17);
  levelTitle.textColor = Gold(1.0);
  [levelPanel addSubview:levelTitle];
  levelClose = [UIButton buttonWithType:UIButtonTypeSystem];
  UIImage *x = [UIImage systemImageNamed:@"xmark"
                       withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:15 weight:UIImageSymbolWeightBold]];
  if (x) [levelClose setImage:x forState:UIControlStateNormal];
  else [levelClose setTitle:@"X" forState:UIControlStateNormal];
  levelClose.tintColor = Grey(1.0, 0.85);
  [levelClose addTarget:self action:@selector(closeLevelsTapped) forControlEvents:UIControlEventTouchUpInside];
  [levelPanel addSubview:levelClose];
  levelTable = [[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
  levelTable.backgroundColor = [UIColor clearColor];
  levelTable.separatorColor = Grey(1.0, 0.12);
  levelTable.indicatorStyle = UIScrollViewIndicatorStyleWhite;
  levelTable.dataSource = self;
  levelTable.delegate = self;
  [levelPanel addSubview:levelTable];
  [self addSubview:levelPanel];
}

- (void)placeLevelPanel
{
  const CGRect b = self.bounds;
  const UIEdgeInsets in = self.safeAreaInsets;
  const CGFloat w = fmin(440.0, b.size.width - in.left - in.right - 40.0);
  const CGFloat h = fmax(120.0, b.size.height - fmax(in.top, 8.0) - fmax(in.bottom, 8.0) - 16.0);
  const CGFloat left = in.left + (b.size.width - in.left - in.right - w) * 0.5;
  levelPanel.frame = CGRectMake(left, fmax(in.top, 8.0) + 8.0, w, h);
  levelTitle.frame = CGRectMake(18, 10, w - 70, 26);
  levelClose.frame = CGRectMake(w - 46, 4, 42, 38);
  levelTable.frame = CGRectMake(0, 46, w, h - 46);
}

- (void)syncLevels
{
  const IOSTouchCore *k = IOSTouchCore_Get();
  const int bOpen = k->bLevelListOpen && k->iMode == IOSTOUCH_GAMEPLAY;
  if (bOpen && levelPanel.hidden) {
    levelTitle.text = [NSString stringWithFormat:@"LEVEL  (%d)", k->ctLevels];
    [self placeLevelPanel];
    [levelTable reloadData];
    [levelTable setContentOffset:CGPointZero animated:NO];
    levelPanel.hidden = NO;
    [self bringSubviewToFront:levelPanel];
    [selTick prepare];
  }
  else if (!bOpen && !levelPanel.hidden) {
    levelPanel.hidden = YES;
  }
}

- (void)closeLevelsTapped
{
  IOSTouchCore_CloseLevelList();
  [self refresh];
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section
{
  return IOSTouchCore_Get()->ctLevels;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath
{
  UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:@"level"];
  if (!cell) {
    cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"level"];
    cell.backgroundColor = [UIColor clearColor];
    UIView *sel = [[UIView alloc] init];
    sel.backgroundColor = Gold(0.3);
    cell.selectedBackgroundView = sel;
  }
  const int row = (int)indexPath.row;
  UIFont *font = CondensedBold(16);
  NSMutableAttributedString *text = [[NSMutableAttributedString alloc]
    initWithString:[NSString stringWithFormat:@"%d.  ", row + 1]
        attributes:@{ NSFontAttributeName : font, NSForegroundColorAttributeName : Gold(1.0) }];
  const char *name = IOSTouchCore_LevelName(row);
  NSString *n = [NSString stringWithUTF8String:name];
  if (!n) n = [NSString stringWithCString:name encoding:NSWindowsCP1252StringEncoding]; /* (the game's own 8-bit letters) */
  [text appendAttributedString:[[NSAttributedString alloc] initWithString:(n ?: @"")
                                                               attributes:@{ NSFontAttributeName : font,
                                                                             NSForegroundColorAttributeName : Grey(1.0, 0.92) }]];
  cell.textLabel.attributedText = text;
  return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath
{
  [tableView deselectRowAtIndexPath:indexPath animated:NO];
  IOSTouchCore_PickLevel((int)indexPath.row);
  [self refresh];
}

/* ---------------------------------------------------------------- touches */
/* Which touches are the overlay's: in play all of them; in the game's menus only those on BACK -- the
   rest find SDL's view under it, as mouse clicks, exactly as when the overlay is hidden */
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  if (self.hidden || !IOSTouchCore_TakesTouchAt(point.x, point.y)) return nil;
  return [super hitTest:point withEvent:event];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  for (UITouch *t in touches) {
    const CGPoint p = [t locationInView:self];
    IOSTouchCore_TouchBegan((__bridge const void *)t, p.x, p.y, t.timestamp);
  }
  [self refresh];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  for (UITouch *t in touches) {
    /* the places UIKit merged into this move, so a slide off SAVE and back still counts */
    for (UITouch *c in [event coalescedTouchesForTouch:t]) {
      const CGPoint q = [c locationInView:self];
      IOSTouchCore_TouchMoved((__bridge const void *)t, q.x, q.y, c.timestamp);
    }
    const CGPoint p = [t locationInView:self];
    IOSTouchCore_TouchMoved((__bridge const void *)t, p.x, p.y, t.timestamp);
  }
  [self refresh];
}

- (void)endTouches:(NSSet<UITouch *> *)touches cancelled:(int)bCancelled
{
  for (UITouch *t in touches) {
    const CGPoint p = [t locationInView:self];
    IOSTouchCore_TouchEnded((__bridge const void *)t, p.x, p.y, t.timestamp, bCancelled);
  }
  [self refresh];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self endTouches:touches cancelled:0]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self endTouches:touches cancelled:1]; }

@end

/* ---------------------------------------------------------------- C API */
static IOSTouchOverlay *_pOverlay = nil;

void IOSTouch_DrawInfo(CGContextRef c, CGFloat w, CGFloat h) { [_pOverlay drawInfoInContext:c width:w height:h]; }

void IOSTouch_CameraFeedback(int bLight)
{
  [_pOverlay cameraFeedback:bLight];
}

static UIView *HostView(SDL_Window *pWindow)
{
  SDL_SysWMinfo info;
  SDL_VERSION(&info.version);
  if (!pWindow || !SDL_GetWindowWMInfo(pWindow, &info) || info.subsystem != SDL_SYSWM_UIKIT) return nil;
  UIWindow *w = info.info.uikit.window;
  if (!w) return nil;
  return w.rootViewController.view ? w.rootViewController.view : w;
}

static void SetMode(int iMode)
{
  IOSTouchCore_SetMode(iMode, CACurrentMediaTime());
  if (_pOverlay) {
    /* hidden: SDL gets the touches (as mouse clicks); the menus: all but BACK's (hitTest) */
    _pOverlay.hidden = (iMode == IOSTOUCH_HIDDEN);
    [_pOverlay refresh];
  }
}

static unsigned int UpdateOverlay(void *pSDLWindow, int iMode, const IOSTouchHud *pHud, unsigned int ulFramesDrawn)
{
  UIView *host = HostView((SDL_Window *)pSDLWindow);
  const int bRelayout = IOSTouchCore_SetHud(pHud);
  if (!_pOverlay) {
    if (iMode == IOSTOUCH_HIDDEN || !host) {
      SetMode(IOSTOUCH_HIDDEN);
      return IOSTouchCore_Tick(CACurrentMediaTime(), ulFramesDrawn);
    }
    _pOverlay = [[IOSTouchOverlay alloc] initWithFrame:host.bounds];
    _pOverlay.hidden = YES;
    [host addSubview:_pOverlay];
    [_pOverlay setNeedsLayout];
    [_pOverlay layoutIfNeeded];
  }
  else if (host && _pOverlay.superview != host) {
    /* SDL's window was made again: move across */
    [_pOverlay removeFromSuperview];
    _pOverlay.frame = host.bounds;
    [host addSubview:_pOverlay];
    IOSTouchCore_SetMode(IOSTOUCH_HIDDEN, CACurrentMediaTime()); /* (touches on the old one never end) */
  }
  /* on top of anything SDL adds later (its text field for the keyboard) */
  if (_pOverlay.superview && _pOverlay.superview.subviews.lastObject != _pOverlay) {
    [_pOverlay.superview bringSubviewToFront:_pOverlay];
  }
  if (iMode != IOSTouchCore_Get()->iMode || _pOverlay.hidden != (iMode == IOSTOUCH_HIDDEN)) SetMode(iMode);
  if (bRelayout) {
    [_pOverlay setNeedsLayout];
    [_pOverlay layoutIfNeeded];
  }
  /* Photos access asked once the camera icon shows in play (if iOS never asked) */
  static int bPhotosAsked = 0;
  if (!bPhotosAsked && iMode == IOSTOUCH_GAMEPLAY && IOSTouchCore_Get()->bShowCamera) {
    bPhotosAsked = 1;
    IOSPhotos_AskAccess(NULL);
  }


  const unsigned int ul = IOSTouchCore_Tick(CACurrentMediaTime(), ulFramesDrawn);
  if (!_pOverlay.hidden) [_pOverlay refresh];
  return ul;
}

/* These run in the game's own loop, where no autorelease pool is drained */
unsigned int IOSTouch_Update(void *pSDLWindow, int iMode, const IOSTouchHud *pHud, unsigned int ulFramesDrawn)
{
  unsigned int ul;
  @autoreleasepool {
    ul = UpdateOverlay(pSDLWindow, iMode, pHud, ulFramesDrawn);
  }
  return ul;
}

void IOSTouch_ReadInput(IOSTouchInput *pInput) { IOSTouchCore_ReadInput(pInput); }

void IOSTouch_SetWeapons(const IOSTouchWeapons *pWeapons)
{
  IOSTouchCore_SetWeapons(pWeapons);
  /* icons of slices the wheel no longer has (the game sends them all again when the count changes) */
  static int ctWas = -1;
  const int ct = IOSTouchCore_WheelSlices();
  if (ct != ctWas) {
    for (int i = ct; i < IOSTOUCH_WPN_MAX; i++) {
      for (int st = 0; st < 3; st++) _aIconImages[i][st] = nil;
    }
    _uIconGen++;
    ctWas = ct;
  }
}

void IOSTouch_SetWeaponIcon(int iSlice, const unsigned char *pubRGBA, int iWidth, int iHeight)
{
  /* (any slice index: the game may send the icons before the new count; the wheel draws only its
     ctWeapons slices, and a count change drops the icons past it -- IOSTouch_SetWeapons) */
  if (iSlice < 0 || iSlice >= IOSTOUCH_WPN_MAX) return;
  @autoreleasepool {
    for (int st = 0; st < 3; st++) _aIconImages[iSlice][st] = nil;
    _uIconGen++;
    if (!pubRGBA || iWidth <= 0 || iHeight <= 0 || iWidth > 256 || iHeight > 256) return; /* (its name shows instead) */
    const int n = iWidth * iHeight;
    unsigned char *tmp = (unsigned char *)malloc((size_t)n * 4);
    if (!tmp) return;
    for (int st = WSTATE_READY; st <= WSTATE_NOTFOUND; st++) {
      IOSTouchCore_TintIcon(pubRGBA, n, st, tmp);
      _aIconImages[iSlice][st] = CFBridgingRelease(MakeImageRGBA(tmp, iWidth, iHeight));
    }
    free(tmp);
  }
}

int IOSTouch_HoldsGame(void) { return IOSTouchCore_HoldsGame(); }

int IOSTouch_CrosshairMode(void) { return IOSTouchCore_CrosshairMode(); }

void IOSTouch_ShowMessage(const char *pszText, double fSeconds)
{
  IOSTouchCore_ShowMessage(pszText, fSeconds, CACurrentMediaTime());
}

void IOSTouch_SetLevels(const char *const *ppszNames, int ctLevels) { IOSTouchCore_SetLevels(ppszNames, ctLevels); }

int IOSTouch_TakeLevelPick(void) { return IOSTouchCore_TakeLevelPick(); }
