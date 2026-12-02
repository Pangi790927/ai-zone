/**
 * @file glx_standin.cpp
 * This file defines the four names of glad's loader for GLX, the bond between OpenGL and the
 * X window system, that RecoilEngine's windowed flavour refers to. bar-like has no GLX: the
 * loader reports that nothing was loaded, and Recoil then leaves GLX alone. Recoil reaches the
 * loader only for a window of X, which bar-like never gives it. 01-12-2026
 */

#include <glad/glad_glx.h>

int GLAD_GLX_MESA_query_renderer = 0;

PFNGLXQUERYCURRENTRENDERERINTEGERMESAPROC glad_glXQueryCurrentRendererIntegerMESA = nullptr;

int gladLoadGLX(Display *, int) {
    return 0;
}

void gladUnloadGLX(void) {
}
