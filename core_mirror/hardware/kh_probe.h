/* M18 PROBE: I/O 포트 읽기/쓰기 빈도·시계열 바늘 (동작 불변, 로그만). */
/* 사용: 각 핸들러 첫머리·slow path에 KH_PROBE(rw,port,val) 한 줄 추가만. */
/* 비-ZZDIAG 빌드에서는 매크로가 완전히 사라진다(선언·호출 모두 없음). */
#ifndef KH_PROBE_H
#define KH_PROBE_H
#ifdef KH_ZZDIAG
#ifdef __cplusplus
extern "C" {
#endif
void kh_probe_log(unsigned rw, unsigned port, unsigned val);
int kh_probe_port_ok(unsigned port);
int kh_probe_active(void);
void kh_probe_set(int on);
void kh_probe_dump(void);
#ifdef __cplusplus
}
#endif
#define KH_PROBE(rw,port,val) do { if (kh_probe_active() && kh_probe_port_ok((unsigned)(port))) kh_probe_log((unsigned)(rw),(unsigned)(port),(unsigned)(val)); } while (0)
#define KH_PROBE_NOVAL(rw,port) do { if (kh_probe_active() && kh_probe_port_ok((unsigned)(port))) kh_probe_log((unsigned)(rw),(unsigned)(port),0x100u); } while (0)
#else
#define KH_PROBE(rw,port,val) do { } while (0)
#define KH_PROBE_NOVAL(rw,port) do { } while (0)
#endif
#endif
