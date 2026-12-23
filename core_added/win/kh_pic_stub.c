/* kh_pic_stub.c: 윈도 빌드 전용 — pic.cpp(진단 켠 안드로이드판)가 주는 진단 읽기 함수 4개. 미리 빌드한 윈도 pic(s9_pic.obj)에는 없고, iohandler 진단 로그(동작 불변)만 부른다. 0 을 돌려준다. */
unsigned kh_irq0_get(void) { return 0u; }
unsigned kh_imr_get(void) { return 0u; }
unsigned kh_imrs_get(void) { return 0u; }
unsigned kh_irqn_get(unsigned i) { (void)i; return 0u; }
