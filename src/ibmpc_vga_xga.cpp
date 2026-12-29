/* vga_xga.cpp as it is, but its save hooks write nothing on a PC-98 (the Windows app had empty stand-ins there; old states must keep their length). */
#define POD_Save_VGA_XGA kh_real_save_xga
#define POD_Load_VGA_XGA kh_real_load_xga
#define XGA_Write kh_real_xga_write
#include <vga_xga.cpp>
#undef POD_Save_VGA_XGA
#undef POD_Load_VGA_XGA
#undef XGA_Write
void POD_Save_VGA_XGA(std::ostream &s) { if (!IS_PC98_ARCH) kh_real_save_xga(s); }
void POD_Load_VGA_XGA(std::istream &s) { if (!IS_PC98_ARCH) kh_real_load_xga(s); }
/* The packed registers are 32 bits wide, but the original keeps only the low 16: in a 32-bit screen mode the red part of every plain fill was lost. */
void XGA_Write(Bitu port, Bitu val, Bitu len) {
    if (len == 4) switch (port) {
        case 0x8120: xga.backcolor = (uint32_t)val; return;
        case 0x8124: xga.forecolor = (uint32_t)val; return;
        case 0x8128: xga.writemask = (uint32_t)val; return;
        case 0x812C: xga.readmask = (uint32_t)val; return;
        default: break;
    }
    kh_real_xga_write(port, val, len);
}
