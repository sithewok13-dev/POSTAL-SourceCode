/* POSTAL for iOS: network games on the phone's Wi-Fi (from the Serious Sam port's IOSNet).
   iOS sends no broadcasts for apps without an entitlement that sideloaded apps can't
   get, so a LAN browse (NetBrowse.cpp) asks every address on the Wi-Fi in turn. */
#ifndef IOSNET_H
#define IOSNET_H

#ifdef __cplusplus
extern "C" {
#endif

/* The phone's address on its Wi-Fi (or on the Personal Hotspot it shares), as
   "192.168.1.23", into psz. 0 if it has none (no Wi-Fi). */
int IOSNet_LocalAddress(char *psz, int size);

/* Every address on the local networks the phone is on (Wi-Fi, the Personal Hotspot it
   shares, a wired adapter), in network byte order, at most ctMax; the best network first.
   A network bigger than 1022 addresses is searched only around the phone (its /24).
   Never mobile data, VPNs or the loopback. Returns how many.
   (The Linux test rig: $POSTAL_RIG_LAN, e.g. "127.0.0.0/24", searches there instead.) */
int IOSNet_LanTargets(unsigned int *aulAddr, int ctMax);

/* Sends one small packet onto the Wi-Fi, so iOS asks for Local Network access now (a
   browse starts, a game is hosted) rather than in the middle of someone joining. Until
   it's answered, everything sent there is dropped. */
void IOSNet_AskLocalNetwork(void);

#ifdef __cplusplus
}
#endif

#endif
