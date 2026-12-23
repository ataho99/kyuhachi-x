#ifndef KH_SHIM_H
#define KH_SHIM_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
/* 프로젝트 include 안의 unistd.h 스텁이 시스템 것을 가림 → POSIX 선언을 직접 */
#ifdef __cplusplus
}
extern "C" {
#endif
char *getcwd(char *, size_t); int isatty(int); int close(int); int gethostname(char *, size_t);
off_t lseek(int, off_t, int); int ftruncate(int, off_t); int rmdir(const char *); int chdir(const char *); int unlink(const char *); ssize_t read(int, void *, size_t); ssize_t write(int, const void *, size_t); int access(const char *, int);
#ifndef STDIN_FILENO
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#endif
#ifndef F_OK
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 1
#endif
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
/* SDL1 CD-ROM API 스텁 (안드로이드: CD 기능 없음). SDL.h 를 끌어오지 않음(config.h 보다 먼저 정의 충돌) */
#define CD_FPS 75
#define FRAMES_TO_MSF(f,M,S,F) { int value=(f); *(F)=value%CD_FPS; value/=CD_FPS; *(S)=value%60; value/=60; *(M)=value; }
#define MSF_TO_FRAMES(M,S,F) ((M)*60*CD_FPS+(S)*CD_FPS+(F))
#define SDL_AUDIO_TRACK 0x00
#define SDL_DATA_TRACK 0x04
#define SDL_MAX_TRACKS 99
typedef enum { CD_TRAYEMPTY, CD_STOPPED, CD_PLAYING, CD_PAUSED, CD_ERROR = -1 } CDstatus;
#define CD_INDRIVE(status) ((int)(status) > 0)
typedef struct { uint8_t id; uint8_t type; uint16_t unused; uint32_t length; uint32_t offset; } SDL_CDtrack;
typedef struct SDL_CD { int id; uint32_t status; int numtracks; int cur_track; int cur_frame; SDL_CDtrack track[SDL_MAX_TRACKS+1]; } SDL_CD;
static inline int SDL_CDNumDrives(void){return 0;}
static inline const char *SDL_CDName(int){return "";}
static inline SDL_CD *SDL_CDOpen(int){return 0;}
static inline CDstatus SDL_CDStatus(SDL_CD*){return CD_TRAYEMPTY;}
static inline int SDL_CDPlayTracks(SDL_CD*,int,int,int,int){return -1;}
static inline int SDL_CDPlay(SDL_CD*,int,int){return -1;}
static inline int SDL_CDPause(SDL_CD*){return -1;}
static inline int SDL_CDResume(SDL_CD*){return -1;}
static inline int SDL_CDStop(SDL_CD*){return -1;}
static inline int SDL_CDEject(SDL_CD*){return -1;}
static inline void SDL_CDClose(SDL_CD*){}
#endif
#endif
