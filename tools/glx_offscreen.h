// glx_offscreen.h - an OpenGL 3.3 context without a window (Linux: X11 + GLX, also under Xvfb) for the batch picture tools
#pragma once
#include "../editor/gl_loader.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>

using Proc = void (*)();
using GetProc = Proc (*)(const unsigned char*);
static GetProc gGet;
static void* getProc(const char* n) { return reinterpret_cast<void*>(gGet(reinterpret_cast<const unsigned char*>(n))); }

static bool makeContext() {
    void* gl = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!gl) return false;
    gGet = reinterpret_cast<GetProc>(dlsym(gl, "glXGetProcAddressARB"));
    Display* d = XOpenDisplay(nullptr);
    if (!d || !gGet) return false;
    using Choose = void** (*)(Display*, int, const int*, int*);
    using Create = void* (*)(Display*, void*, void*, int, const int*);
    using PB = XID (*)(Display*, void*, const int*);
    using Cur = int (*)(Display*, XID, XID, void*);
    auto choose = reinterpret_cast<Choose>(getProc("glXChooseFBConfig"));
    auto create = reinterpret_cast<Create>(getProc("glXCreateContextAttribsARB"));
    auto pbuf = reinterpret_cast<PB>(getProc("glXCreatePbuffer"));
    auto cur = reinterpret_cast<Cur>(getProc("glXMakeContextCurrent"));
    const int want[] = {0x8010, 0x0004, 0x8011, 0x0001, 8, 8, 9, 8, 10, 8, 0};   // DRAWABLE_TYPE pbuffer, RENDER_TYPE rgba, r g b 8
    int n = 0; void** fb = choose(d, DefaultScreen(d), want, &n);
    if (!fb || !n) return false;
    const int ctx[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};                      // 3.3 core
    void* c = create(d, fb[0], nullptr, 1, ctx);
    const int sz[] = {0x8041, 16, 0x8040, 16, 0};
    XID p = pbuf(d, fb[0], sz);
    return c && cur(d, p, p, c);
}
static bool offscreenContext() { if (!makeContext()) return false; vglLoad(getProc); return true; }
