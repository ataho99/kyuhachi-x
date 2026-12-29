/* vga_s3.cpp as it is, but its save hooks write nothing on a PC-98 (the Windows app had empty stand-ins there; old states must keep their length). */
#define POD_Save_VGA_S3 kh_real_save_s3
#define POD_Load_VGA_S3 kh_real_load_s3
#include <vga_s3.cpp>
#undef POD_Save_VGA_S3
#undef POD_Load_VGA_S3
void POD_Save_VGA_S3(std::ostream &s) { if (!IS_PC98_ARCH) kh_real_save_s3(s); }
void POD_Load_VGA_S3(std::istream &s) { if (!IS_PC98_ARCH) kh_real_load_s3(s); }
