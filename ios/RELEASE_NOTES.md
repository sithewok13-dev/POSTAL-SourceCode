<!--
  The GitHub release text for a release run of .github/workflows/ios.yml: a
  manual run of branch ios with "release" set to a tag such as ios-v0.1. The
  workflow publishes this file, as it is in the commit the run builds, as the
  release body (body_path). Update it before each release: the run stops
  before building unless this file has a "### What's in <tag>" heading line
  for that tag (for example "### What's in ios-v0.1"), written exactly like
  that and on a line of its own. A '-' in the version after "ios-"
  (ios-v0.2-beta1) makes a prerelease; without one (ios-v0.1) the release is
  marked as the latest release. Only the .ipa files named in RELEASE_IPAS in
  ios.yml are attached (postal-ios.ipa). The release run also adds the
  release to the AltStore / SideStore source (ios/altstore-source.json),
  using the list under "What's in <tag>" as the short "what's new" text.
  Links must be absolute: relative links don't resolve on a release page.
  Keep each paragraph and list item on one line: a release page turns every
  line break into a visible one.
-->

**POSTAL for iOS v0.1**: an unofficial iPhone port of **POSTAL** (1997), the isometric shooter from Running With Scissors, built from the [POSTAL source code](https://github.com/RWS-Studios/POSTAL-SourceCode) they released to their fans, with on-screen touch controls made for it.

**You need your own copy of POSTAL: Classic and Uncut; no game files are included.** Buy it on [GOG](https://www.gog.com/game/postal_classic_and_uncut) or [Steam](https://store.steampowered.com/app/232770/POSTAL/), then copy its `res` folder onto your iPhone (see *Install*).

**One app:** **POSTAL** (`postal-ios.ipa`). It plays every level of POSTAL: Classic and Uncut, Special Delivery and Super Postal included.

**New here?** *Known limitations*, *Requirements* and *Install* are near the bottom of this page, just above the download.

### What's in ios-v0.1

The first numbered release. Everything is new:

- **Twin-stick touch controls:** your left thumb moves (push to the edge to run), your right thumb aims, and pushing it all the way fires. FIRE and DUCK sit bottom right, and EXECUTE shows up above FIRE only when it can do something.
- **The whole screen:** POSTAL draws its own wider view to fit your iPhone, so nothing is stretched. The game's status line, health and weapon are drawn clear of the notch and the home bar.
- **Weapon wheel:** slide NEXT WPN or PREV WPN and every weapon is there at once, with the game's own icons and ammo counts.
- **Quick save and quick load:** hold SAVE or LOAD.
- **A cheat button** (a hand grenade): you can't die, you get every weapon with endless ammo, and the secret Deathwad.
- **Jump to any level:** with the cheat on, LEVEL lists all 22 levels.
- **NEXT LEVEL:** once you've killed enough to finish a level, a gold NEXT LEVEL button appears under the status line. Tap it to go on, as F1 does on PC.
- **A crosshair** shows where your shots will go: it locks onto whoever you'd hit, or stays ahead of you, in four sizes down to a small dot. It starts as a small dot that locks on.
- **Camera button:** one tap saves a screenshot to your Photos.
- **Multiplayer over Wi-Fi:** co-op and deathmatch, as the game offers them, with friends on the same Wi-Fi. New and untested on iPhone; see below.
- **Tap the game's menus**, with a BACK button, and type the game's own cheat codes on the iPhone keyboard.
- **Install and update from SideStore or AltStore** with the app's own source.

Thank you to Running With Scissors for giving POSTAL's source code to the fans; see *Credits* at the bottom.

---

### How to play: every control explained

```
NEXT PREV gren status cam SAVE LOAD MENU
WPN  WPN    NEXT LEVEL

  move              aim         EXECUTE
  stick             stick
                           DUCK   FIRE
health armor      weapon ammo
```

*gren* is the cheat's grenade button and *cam* the camera button (each only while shown). The two sticks appear wherever your thumbs land. Hold MENU for the tray of extra buttons.

**Moving.** Put your left thumb down anywhere on the left part of the screen: a stick appears where it lands. Push a little to walk, push to the edge to run. Lift your thumb and the stick goes away.

**Aiming and firing.** Put your right thumb down anywhere on the right that isn't a button: a second stick appears there. The Postal Dude turns to face the way you push it. Push it all the way out (a red ring shows where) and he fires too, as long as you hold it there. Or hold **FIRE**; a drag on FIRE also aims.

**DUCK** crouches while you hold it. **EXECUTE** appears above FIRE only when someone wounded is lying within reach and you have the machine gun; hold it to finish them off, as in the PC game.

**Changing weapons.** Tap **NEXT WPN** or **PREV WPN** for the next or previous weapon. Slide either one a little, or hold it for 0.3 seconds, to open the **weapon wheel**: one slice per weapon, with the game's own icon and the ammo you have. Slide toward a weapon and lift to take it (or, if you held it open, tap one). Weapons you haven't found yet are faint, and ones out of ammo are grey. The gap at the bottom cancels. The game holds still while the wheel is open.

**Saving.** Tap **SAVE** for the game's save screen, or hold it for 0.3 seconds (a ring fills) for a **quick save**. Tap **LOAD** for the load screen, or hold it for a **quick load**. Slide off before the ring fills to cancel. A POSTAL save keeps the level you're on with your health, weapons and ammo; loading one starts that level again from its beginning, as on PC.

**MENU.** Tap it for the game's own menu. Hold it for 0.45 seconds to open the **tray**, a row of extra buttons under it, from left to right:

- **LEVEL** (only while the cheat is on) opens a list of all 22 levels; tap one to go there. The game holds still while the list is open.
- **CHEAT** shows the grenade button in the top row and switches the cheat on (you'll hear a laugh). Tap the grenade to switch the cheat on or off. CHEAT in the tray again hides the grenade and switches the cheat off.
- The **camera** icon shows or hides the camera button.
- **AIM** opens a small panel under the tray for the crosshair. **MODE**: TARGET (it jumps onto whoever your shots would hit, and its ring tightens), FIXED (always a set distance ahead of the Postal Dude) or OFF. **SIZE**: LARGE, MEDIUM, SMALL or DOT (a small white dot with a dark edge, so it shows on snow; the default). Tap a choice and it changes at once. Tap MODE or SIZE to put that row back to its default. Hold AIM for half a second to put everything back (TARGET, DOT, the defaults). AIM shows the mode you're on; it's lit while the panel is open. Tap anywhere else to close the panel and the tray.
- **FPS** shows or hides a frame rate readout.
- The **keyboard** icon opens the iPhone keyboard, so you can type the game's own cheat codes.

**Multiplayer.** Everyone needs the app and the game files, on the same Wi-Fi. From the main menu choose **START**, then **MULTIPLAYER**: **OPTIONS** sets your name (tap NAME and the keyboard comes up) and coat color. One player picks **HOST GAME**, chooses co-op or deathmatch and the level, and waits; the others pick **JOIN GAME**, then **BROWSE** to find the game on the Wi-Fi and tap it, or **CONNECT TO** and type the host's address. The host taps **START** when everyone's in. The first time, iOS asks to let POSTAL find devices on your local network: say yes, or it can't find anyone. In a network game the game never holds still, so the weapon wheel, camera and AIM panel don't pause it; there's no saving, no cheat and no LEVEL list, and only the host gets NEXT LEVEL (as on PC). MENU still opens the game's menu, where you can leave the game. Kid mode is off and Pain Frequency is at its default for everyone in a network game, so every phone's game stays the same.

**The cheat.** While it's on, you can't die, you have every weapon with full ammo (kept full) and armor, and you get the Deathwad, a secret weapon that only cheats give. Switching it off keeps the weapons you have, but the Deathwad goes. The cheat starts off each time you open the app.

**The camera button** (top row): tap it for a screenshot of the game without the buttons. It goes to your Photos app (the first time, iOS asks; the app can only add photos, never see them). If you say no, it goes to Files > On My iPhone > POSTAL > Screenshots.

**On screen.** The top row shows the game's status line (how many people are left, how many hostiles, and how many you have to kill to finish the level), and the level's goal at the start. Once you've killed enough to finish the level, a gold **NEXT LEVEL** button appears just under it: tap it to go on to the next level, with your score, as F1 does on PC. It only shows when it would work. Bottom left: your health (red when it's low) and armor. Bottom centre: your weapon and its ammo.

**Dying.** "You died: tap the screen to restart" appears. Tap anywhere, or let go of FIRE and press it again, to start the level again.

**Menus.** Tap a menu item to choose it. In every menu but the title screen, a **BACK** button top left does what Escape does on PC.

**Small print.** The app remembers whether the camera button and the FPS readout are shown, and the crosshair's mode and size.

### Known limitations

**Sorry about the bugs.** This is an unofficial beta, made by a fan. Expect bugs, and back up your saves.

- **Multiplayer hasn't been tried on an iPhone yet.** Two copies played co-op and deathmatch together on a computer, finding each other the way they will on Wi-Fi, but never two iPhones. If you try it, please open an issue and tell us how it went, good or bad: https://github.com/sithewok13-dev/POSTAL-SourceCode/issues
- **Testing:** the touch controls and every feature above were tested with the app's game code running on a computer, with real game data and a stand-in for the iPhone's screen. The app has had little testing on a real iPhone so far, and none on an iPad.
- **Game controllers and keyboards:** the game has its own controller support, but it hasn't been tried on iPhone.
- **Saves** restart the level you saved on (that's how POSTAL saves work).
- **Steam copies** should have the same `res` folder as GOG's, but only the GOG version has been tried.
- The level editor isn't included.

### Requirements

- An iPhone (or iPad) with **iOS 15 or newer**. iPads have never been tried.
- Your own copy of **POSTAL: Classic and Uncut** (GOG, or Steam untried). The app needs its `res` folder, with `res/shell/shell.sak` inside. It isn't POSTAL Redux, which is a different game.
- A way to sideload an `.ipa`: **SideStore** (https://sidestore.io) or **AltStore Classic** (https://altstore.io), which both work with a free Apple ID (apps stay signed for 7 days and SideStore or AltStore can refresh them for you; only 3 sideloaded apps can be active at once), or **Feather**, **Sideloadly** (https://sideloadly.io) or a paid signing service. AltStore PAL can't install it.

### Install

1. **Get the app.** Easiest: in SideStore, AltStore or Feather, add the source https://raw.githubusercontent.com/sithewok13-dev/POSTAL-SourceCode/ios/ios/altstore-source.json (*Sources*, then **+**) and install POSTAL from it; updates come the same way. Or download `postal-ios.ipa` (under *Assets* at the bottom of this page) and sign it with your sideloading tool or signing service.
2. **Open POSTAL once.** It says "POSTAL: game files not found" and tells you where they go. That's expected: it has just made its folder.
3. **Find your game files.** On your PC, open the folder POSTAL: Classic and Uncut is installed in (with GOG Galaxy or Steam: *Manage*, then *Show folder* or *Browse local files*). Inside is a folder called `res`.
4. **Copy the `res` folder** to your iPhone, into **Files > On My iPhone > POSTAL** (for example with iCloud Drive, AirDrop, a USB stick, or Finder or iTunes file sharing). You should end up with `POSTAL/res/shell/shell.sak`. Copy the whole folder, not what's inside it.
5. **Open POSTAL again.** The game starts.
6. **Updating** keeps your files and saves, as long as you update with the same tool and Apple ID you installed with.
7. **Saves** are in Files > On My iPhone > POSTAL > `savegame`. Copy that folder somewhere safe before you delete or reinstall the app: deleting the app deletes its folder.

Found a bug? Please report it here, not to Running With Scissors, and say you're on **ios-v0.1** (the app shows its version under the open MENU tray: v0.1 and the build number, for example v0.1.52): https://github.com/sithewok13-dev/POSTAL-SourceCode/issues

---

### Credits

- **Running With Scissors** made POSTAL and gave its source code to the fans. Thank you to Vince Desi, Mike Riedel, Jeff Diamond, Bill Harman, Jonathan Isabelle, Randy Briley and the whole team named in the game's credits: https://runningwithscissors.com
- **Ryan C. Gordon** (icculus) moved POSTAL to SDL for Linux and Mac in the 2013 update; this port is built on that work: https://icculus.org
- **Emile Belanger** made the Android port, whose tap-to-choose menu code the iPhone app uses; **Lana Foltz** and Emile did the 2015 update.
- **Mystyle-48** brought the newest open-source changes into the source repository, and **OtterCodes101** fixed the credits: https://github.com/RWS-Studios/POSTAL-SourceCode
- **SDL** runs the game's window, sound and input: https://www.libsdl.org

**Licences:** the POSTAL source code is under the GNU General Public License v2: https://github.com/sithewok13-dev/POSTAL-SourceCode/blob/ios/LICENSE. The source code, iOS changes included, is the `ios` branch: https://github.com/sithewok13-dev/POSTAL-SourceCode/tree/ios (this release is the tag `ios-v0.1`: https://github.com/sithewok13-dev/POSTAL-SourceCode/tree/ios-v0.1). SDL2 is under the zlib licence: https://github.com/libsdl-org/SDL/blob/release-2.30.8/LICENSE.txt. The game's data (everything in `res`) belongs to Running With Scissors and isn't part of this app.

Not affiliated with or endorsed by Running With Scissors.
