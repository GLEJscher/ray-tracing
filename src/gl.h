#pragma once
// 데스크톱(OpenGL 3.3)과 웹(WebGL2)의 차이를 여기서 흡수합니다.

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
inline bool loadGL(void* (*)(const char*)) { return true; }
#else
#include <cstddef>

#if defined(_WIN32)
#define GL_CALL __stdcall
#else
#define GL_CALL
#endif

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLboolean = unsigned char;
using GLchar = char;
using GLbitfield = unsigned int;

enum : GLenum {
    GL_TRIANGLES = 0x0004, GL_TEXTURE_2D = 0x0DE1, GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406,
    GL_RED = 0x1903, GL_RGB = 0x1907, GL_RGBA = 0x1908, GL_NEAREST = 0x2600, GL_LINEAR = 0x2601,
    GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801, GL_TEXTURE_WRAP_S = 0x2802,
    GL_TEXTURE_WRAP_T = 0x2803, GL_CLAMP_TO_EDGE = 0x812F, GL_R8 = 0x8229, GL_TEXTURE0 = 0x84C0,
    GL_RGBA32F = 0x8814, GL_RGBA32UI = 0x8D70, GL_RGBA_INTEGER = 0x8D99, GL_UNSIGNED_INT = 0x1405, GL_RGBA16F = 0x881A, GL_FRAGMENT_SHADER = 0x8B30, GL_VERTEX_SHADER = 0x8B31,
    GL_COMPILE_STATUS = 0x8B81, GL_LINK_STATUS = 0x8B82, GL_COLOR_ATTACHMENT0 = 0x8CE0,
    GL_FRAMEBUFFER = 0x8D40, GL_FRAMEBUFFER_COMPLETE = 0x8CD5, GL_PACK_ALIGNMENT = 0x0D05,
    GL_UNPACK_ALIGNMENT = 0x0CF5, GL_BLEND = 0x0BE2, GL_ONE = 1,
    GL_TEXTURE_2D_ARRAY = 0x8C1A, GL_RGBA8 = 0x8058, GL_LINEAR_MIPMAP_LINEAR = 0x2703, GL_REPEAT = 0x2901,
    GL_READ_FRAMEBUFFER = 0x8CA8, GL_DRAW_FRAMEBUFFER = 0x8CA9, GL_COLOR_BUFFER_BIT = 0x4000,
    GL_TIME_ELAPSED = 0x88BF, GL_QUERY_RESULT = 0x8866, GL_QUERY_RESULT_AVAILABLE = 0x8867, GL_NONE = 0,
};

// X(반환형, 이름, 인자): 실제로 쓰는 함수만 불러옵니다.
#define GL_FUNCTIONS(X)                                                                            \
    X(void, ActiveTexture, (GLenum))                                                               \
    X(void, AttachShader, (GLuint, GLuint))                                                        \
    X(void, BeginQuery, (GLenum, GLuint))                                                          \
    X(void, BlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(void, EndQuery, (GLenum))                                                                    \
    X(void, FramebufferTextureLayer, (GLenum, GLenum, GLuint, GLint, GLint))                       \
    X(void, GenQueries, (GLsizei, GLuint*))                                                        \
    X(void, GenerateMipmap, (GLenum))                                                              \
    X(void, GetQueryObjectuiv, (GLuint, GLenum, GLuint*))                                          \
    X(void, ReadBuffer, (GLenum))                                                                  \
    X(void, TexImage3D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(void, TexSubImage3D, (GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, BindFramebuffer, (GLenum, GLuint))                                                     \
    X(void, BindTexture, (GLenum, GLuint))                                                         \
    X(void, BindVertexArray, (GLuint))                                                             \
    X(void, BlendFunc, (GLenum, GLenum))                                                           \
    X(GLenum, CheckFramebufferStatus, (GLenum))                                                    \
    X(void, CompileShader, (GLuint))                                                               \
    X(GLuint, CreateProgram, ())                                                                   \
    X(GLuint, CreateShader, (GLenum))                                                              \
    X(void, DeleteFramebuffers, (GLsizei, const GLuint*))                                          \
    X(void, DeleteShader, (GLuint))                                                                \
    X(void, DeleteTextures, (GLsizei, const GLuint*))                                              \
    X(void, Disable, (GLenum))                                                                     \
    X(void, DrawArrays, (GLenum, GLint, GLsizei))                                                  \
    X(void, DrawBuffers, (GLsizei, const GLenum*))                                                 \
    X(void, Enable, (GLenum))                                                                      \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                         \
    X(void, GenFramebuffers, (GLsizei, GLuint*))                                                   \
    X(void, GenTextures, (GLsizei, GLuint*))                                                       \
    X(void, GenVertexArrays, (GLsizei, GLuint*))                                                   \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                               \
    X(void, GetProgramiv, (GLuint, GLenum, GLint*))                                                \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                                \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*))                                                 \
    X(GLint, GetUniformLocation, (GLuint, const GLchar*))                                          \
    X(void, LinkProgram, (GLuint))                                                                 \
    X(void, PixelStorei, (GLenum, GLint))                                                          \
    X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*))                   \
    X(void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*))                   \
    X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint))                                                \
    X(void, Uniform1f, (GLint, GLfloat))                                                           \
    X(void, Uniform1i, (GLint, GLint))                                                             \
    X(void, Uniform2f, (GLint, GLfloat, GLfloat))                                                  \
    X(void, Uniform3f, (GLint, GLfloat, GLfloat, GLfloat))                                         \
    X(void, Uniform3i, (GLint, GLint, GLint, GLint))                                               \
    X(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))                                \
    X(void, Uniform4i, (GLint, GLint, GLint, GLint, GLint))                                        \
    X(void, UseProgram, (GLuint))                                                                  \
    X(void, Viewport, (GLint, GLint, GLsizei, GLsizei))

#define GL_DECLARE(ret, name, args) extern ret(GL_CALL* gl##name) args;
GL_FUNCTIONS(GL_DECLARE)
#undef GL_DECLARE

bool loadGL(void* (*getProc)(const char*));
#endif
