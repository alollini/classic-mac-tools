/* stub de test : Gestalt (Classic présent ou non, réglé par le test) */
#ifndef STUB_GESTALT
#define STUB_GESTALT
#ifndef noErr
#define noErr 0
#endif
enum { gestaltMacOSCompatibilityBoxAttr = 0x62626F78 /* 'bbox' */, gestaltMacOSCompatibilityBoxPresent = 0 };
short Gestalt(unsigned long selecteur, long *reponse);
#endif
