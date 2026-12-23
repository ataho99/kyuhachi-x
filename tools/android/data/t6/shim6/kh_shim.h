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
off_t lseek(int, off_t, int); int ftruncate(int, off_t); int rmdir(const char *); int chdir(const char *); int unlink(const char *); ssize_t read(int, void *, size_t); ssize_t write(int, const void *, size_t); int access(const char *, int); int fsync(int); pid_t getpid(void); ssize_t readlink(const char *, char *, size_t); int symlink(const char *, const char *); int link(const char *, const char *); int chown(const char *, uid_t, gid_t); uid_t getuid(void); int execlp(const char *, const char *, ...);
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
#endif
