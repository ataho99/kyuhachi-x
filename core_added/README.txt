core_added = DOSBox-X 원본에 없는 우리 추가 파일(save_src 에서 복사, 바이트 그대로). 현재 빌드에서는 미리 빌드한 obj(r009 s9_*)로 링크되므로 이 소스는 아직 컴파일하지 않는다(S10 에서 소스 빌드로 전환).
sha256 앞 16자:
6554ae9db3d75a6e  pc98_fdc_state.cpp
dd92c3463e2b800c  pc98_fm_state_v3.cpp
984529a911f291c2  pc98_savestate_v3.cpp
b300f37c9864a74f  pc98_savestate_v3.h
2f10f5becaba90f4  pc98_sys_state.cpp
908ec62804196220  vga_pc98_state.cpp
win/ = 윈도 판이 링크하는 묶음 둘의 소스(복사, 바이트 그대로). fmtimer_C.c = DOSBox-X sound/fmtimer.c + 상태 저장용 함수 둘(s9_fmtimer.obj) · kh_pic_stub.c = 진단 읽기 함수 넷(kh_pic_stub.obj). 빌드는 여전히 미리 빌드한 obj 를 링크한다.
569ddacd5bfb880e  win/fmtimer_C.c
34d9373b6ca1329e  win/kh_pic_stub.c
