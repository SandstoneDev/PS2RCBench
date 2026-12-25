/* compiles BODY_FILE once per clone: function NM = ZP_f<NK>; then the table ZP_tab */
#define CAT2(a, b) a##b
#define CAT(a, b) CAT2(a, b)
#define NM CAT(ZN(f), NK)
#define NK 0
#include BODY_FILE
#undef NK
#define NK 1
#include BODY_FILE
#undef NK
#define NK 2
#include BODY_FILE
#undef NK
#define NK 3
#include BODY_FILE
#undef NK
#define NK 4
#include BODY_FILE
#undef NK
#define NK 5
#include BODY_FILE
#undef NK
#define NK 6
#include BODY_FILE
#undef NK
#define NK 7
#include BODY_FILE
#undef NK
