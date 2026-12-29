/* IBM PC mode, Windows: parts the IBM PC sound/video objects ask for but this app does not carry.
 * MIDI from the SB DSP, microphone, pass-through OPL cards, Pro Audio Spectrum, Game Blaster, S3 on PCI. */
#include <stdint.h>
typedef unsigned __int64 Bitu; class Section;
void CMS_Init(Section*) {} void CMS_ShutDown(Section*) {}
void HARDOPL_Init(Bitu, Bitu, bool) {} void HARDOPL_Cleanup(void) {}
bool PAS_FMSplit(void) { return false; } void PAS_Init(unsigned int, Bitu, Bitu, Bitu, bool) {} void PAS_ShutDown(void) {}
bool MIC_Initialize(void) { return false; } void MIC_Shutdown(void) {} bool MIC_IsAvailable(void) { return false; }
void MIC_GenerateInput(unsigned char*, Bitu, unsigned int, bool, bool) {} unsigned char MIC_GetDirectADCSample(void) { return 0x80; }
void MIDI_RawOutByte(uint8_t) {} bool MIDI_Available(void) { return false; }
void VOODOO_PCI_InitEnable(Bitu) {} void VOODOO_PCI_Enable(bool) {} void VOODOO_PCI_SetLFB(uint32_t) {}   /* no 3dfx card */
/* overlay drive: make a folder and the ones above it */
extern "C" __declspec(dllimport) int __stdcall CreateDirectoryW(const wchar_t *, void *);
int _wmkdir_p(const wchar_t *p) { wchar_t b[1024]; int i = 0, r = 0; for (; p[i] && i < 1023; i++) { if (i > 2 && (p[i] == L'\\' || p[i] == L'/')) { b[i] = 0; CreateDirectoryW(b, 0); } b[i] = p[i]; } b[i] = 0; r = CreateDirectoryW(b, 0); return r ? 0 : -1; }
uint8_t adlib_commandreg = 0; bool autofire = false; int joy1axes[8] = {0,1,2,3,4,5,6,7}; int joy2axes[8] = {0,1,2,3,4,5,6,7};
