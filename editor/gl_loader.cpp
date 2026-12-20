#include "gl_loader.h"
#define VGL_DEF(T, N) T vgl##N = nullptr;
VGL_FUNCS(VGL_DEF)
#undef VGL_DEF
bool vglLoad(void* (*getProc)(const char*)) {
    bool ok = true;
#define VGL_LOAD(T, N) vgl##N = (T)getProc("gl" #N); if (!vgl##N) ok = false;
    VGL_FUNCS(VGL_LOAD)
#undef VGL_LOAD
    return ok;
}
