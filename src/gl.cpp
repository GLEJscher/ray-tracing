#include "gl.h"

#ifndef __EMSCRIPTEN__
#define GL_DEFINE(ret, name, args) ret(GL_CALL* gl##name) args = nullptr;
GL_FUNCTIONS(GL_DEFINE)

bool loadGL(void* (*getProc)(const char*)) {
    bool ok = true;
#define GL_LOAD(ret, name, args)                              \
    gl##name = (ret(GL_CALL*) args)getProc("gl" #name); \
    ok = ok && gl##name;
    GL_FUNCTIONS(GL_LOAD)
    return ok;
}
#endif
