/* kh88_api.h -- K-358: hooks from the QUASI88 engine to the Kyuhachi host.
 * bank: 0 = FM/SSG register write (sound_out_data), 2 = ADPCM register
 * write (sound2_out_data). pos = frame-relative engine clock, 0..65535. */
#ifndef KH88_API_H
#define KH88_API_H

typedef void (*kh88_opn_out_fn)(unsigned pos, int bank, int reg, int val);
typedef void (*kh88_beep_out_fn)(unsigned pos, int val);

extern kh88_opn_out_fn kh88_opn_cb;
extern kh88_beep_out_fn kh88_beep_cb;

#if defined(_WIN32) && defined(KH88_BUILD_DLL)
#define KH88_EXPORT __declspec(dllexport)
#elif defined(_WIN32) && defined(KH88_IMPORT_DLL)
#define KH88_EXPORT __declspec(dllimport)
#else
#define KH88_EXPORT
#endif

KH88_EXPORT void kh88_set_opn_out(kh88_opn_out_fn fn);
KH88_EXPORT void kh88_set_beep_out(kh88_beep_out_fn fn);

/* K-359: drive 0/1 = DRIVE_1/DRIVE_2. kh88_disk_name returns the filename
 * the engine currently has in that drive ("" when empty). */
KH88_EXPORT int kh88_disk_insert(int drive, const char *path);
KH88_EXPORT const char *kh88_disk_name(int drive);
KH88_EXPORT unsigned kh88_main_pc(void);
KH88_EXPORT unsigned kh88_frame_count(void);
KH88_EXPORT void kh88_poweron_reset(void);   /* K-364: VRAM・서브 RAM을 처음 켤 때처럼 비운다 */
KH88_EXPORT int kh88_disk_insert_ro(int drive, const char *path, int ro);   /* K-366: ro=1 쓰기 막음 */
KH88_EXPORT unsigned kh88_fdc_count(int drive);   /* K-366: 완료된 FDC 명령 수 (drive 0/1, 그 외는 합계) */
KH88_EXPORT int kh88_ext_get(unsigned char *o);   /* K-406: 저장에 덧붙일 엔진 값 14바이트 */
KH88_EXPORT void kh88_ext_set(const unsigned char *o, int n);   /* NULL = 비움(옛 저장) */
KH88_EXPORT int kh88_set_kanji1(const unsigned char *rom);   /* K-403: 게임별 한자 글꼴 128KB, NULL = 처음 것으로 */
extern unsigned kh88_fdc_cmd_count[2];
extern unsigned kh88_frame_counter;

unsigned kh88_frame_pos(void);

#endif /* KH88_API_H */
