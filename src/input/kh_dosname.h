#pragma once
/* input/kh_dosname.h -- K-409: 도스 게임일 때는 같은 자리의 키를 도스 이름으로 보여 준다 (GRPH = Alt, ROLL UP = PageDown) */
namespace kbt {
static bool g_dos = false;
static const char * dosname(const char * s) {
    if (!g_dos || !s) return s;
    static const char * const m[][2] = { { "GRPH", "ALT" }, { "RLUP", "PGDN" }, { "RLDN", "PGUP" } };
    for (auto & e : m) { const char * a = s, * b = e[0]; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return e[1]; }
    return s;
}
}
