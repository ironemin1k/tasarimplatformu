// gl_loader.h - minimal OpenGL 3.3 core loader (functions resolved at runtime)
#pragma once
#include <GL/glcorearb.h>

#define VGL_FUNCS(X) \
  X(PFNGLGENBUFFERSPROC, GenBuffers) X(PFNGLBINDBUFFERPROC, BindBuffer) X(PFNGLBUFFERDATAPROC, BufferData) \
  X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
  X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
  X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) X(PFNGLCOMPILESHADERPROC, CompileShader) \
  X(PFNGLGETSHADERIVPROC, GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
  X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
  X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
  X(PFNGLUNIFORM1IPROC, Uniform1i) X(PFNGLUNIFORM1FPROC, Uniform1f) X(PFNGLUNIFORM2FPROC, Uniform2f) X(PFNGLUNIFORM3FPROC, Uniform3f) \
  X(PFNGLUNIFORM4FPROC, Uniform4f) X(PFNGLUNIFORM3FVPROC, Uniform3fv) X(PFNGLUNIFORM4FVPROC, Uniform4fv) X(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv) \
  X(PFNGLGENTEXTURESPROC, GenTextures) X(PFNGLBINDTEXTUREPROC, BindTexture) X(PFNGLTEXIMAGE2DPROC, TexImage2D) \
  X(PFNGLTEXPARAMETERIPROC, TexParameteri) X(PFNGLGENERATEMIPMAPPROC, GenerateMipmap) X(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
  X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
  X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
  X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, RenderbufferStorageMultisample) X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
  X(PFNGLBLITFRAMEBUFFERPROC, BlitFramebuffer) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) \
  X(PFNGLDRAWELEMENTSPROC, DrawElements) X(PFNGLDRAWARRAYSPROC, DrawArrays) X(PFNGLVIEWPORTPROC, Viewport) X(PFNGLCLEARPROC, Clear) \
  X(PFNGLCLEARCOLORPROC, ClearColor) X(PFNGLENABLEPROC, Enable) X(PFNGLDISABLEPROC, Disable) X(PFNGLBLENDFUNCPROC, BlendFunc) \
  X(PFNGLDEPTHMASKPROC, DepthMask) X(PFNGLCULLFACEPROC, CullFace) X(PFNGLFRONTFACEPROC, FrontFace) X(PFNGLREADPIXELSPROC, ReadPixels) \
  X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) X(PFNGLDELETETEXTURESPROC, DeleteTextures) \
  X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) X(PFNGLDELETERENDERBUFFERSPROC, DeleteRenderbuffers) \
  X(PFNGLDELETEPROGRAMPROC, DeleteProgram) X(PFNGLDELETESHADERPROC, DeleteShader) X(PFNGLGETERRORPROC, GetError) \
  X(PFNGLPIXELSTOREIPROC, PixelStorei) X(PFNGLDEPTHFUNCPROC, DepthFunc) X(PFNGLCOLORMASKPROC, ColorMask) \
  X(PFNGLPOLYGONOFFSETPROC, PolygonOffset) X(PFNGLSCISSORPROC, Scissor) X(PFNGLREADBUFFERPROC, ReadBuffer) X(PFNGLDRAWBUFFERSPROC, DrawBuffers) \
  X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) X(PFNGLTEXPARAMETERFPROC, TexParameterf) X(PFNGLCLEARDEPTHPROC, ClearDepth) \
  X(PFNGLGETINTEGERVPROC, GetIntegerv) X(PFNGLDRAWBUFFERPROC, DrawBuffer) X(PFNGLGETSTRINGPROC, GetString) \
  X(PFNGLTEXIMAGE2DMULTISAMPLEPROC, TexImage2DMultisample) X(PFNGLGENQUERIESPROC, GenQueries) X(PFNGLBEGINQUERYPROC, BeginQuery) \
  X(PFNGLENDQUERYPROC, EndQuery) X(PFNGLGETQUERYOBJECTIVPROC, GetQueryObjectiv) X(PFNGLGETQUERYOBJECTUI64VPROC, GetQueryObjectui64v)

#define VGL_DECL(T, N) extern T vgl##N;
VGL_FUNCS(VGL_DECL)
#undef VGL_DECL

bool vglLoad(void* (*getProc)(const char*));

#define glGenBuffers vglGenBuffers
#define glBindBuffer vglBindBuffer
#define glBufferData vglBufferData
#define glGenVertexArrays vglGenVertexArrays
#define glBindVertexArray vglBindVertexArray
#define glVertexAttribPointer vglVertexAttribPointer
#define glEnableVertexAttribArray vglEnableVertexAttribArray
#define glCreateShader vglCreateShader
#define glShaderSource vglShaderSource
#define glCompileShader vglCompileShader
#define glGetShaderiv vglGetShaderiv
#define glGetShaderInfoLog vglGetShaderInfoLog
#define glCreateProgram vglCreateProgram
#define glAttachShader vglAttachShader
#define glLinkProgram vglLinkProgram
#define glGetProgramiv vglGetProgramiv
#define glGetProgramInfoLog vglGetProgramInfoLog
#define glUseProgram vglUseProgram
#define glGetUniformLocation vglGetUniformLocation
#define glUniform1i vglUniform1i
#define glUniform1f vglUniform1f
#define glUniform2f vglUniform2f
#define glUniform3f vglUniform3f
#define glUniform4f vglUniform4f
#define glUniform3fv vglUniform3fv
#define glUniform4fv vglUniform4fv
#define glUniformMatrix4fv vglUniformMatrix4fv
#define glGenTextures vglGenTextures
#define glBindTexture vglBindTexture
#define glTexImage2D vglTexImage2D
#define glTexParameteri vglTexParameteri
#define glGenerateMipmap vglGenerateMipmap
#define glActiveTexture vglActiveTexture
#define glGenFramebuffers vglGenFramebuffers
#define glBindFramebuffer vglBindFramebuffer
#define glFramebufferTexture2D vglFramebufferTexture2D
#define glFramebufferRenderbuffer vglFramebufferRenderbuffer
#define glGenRenderbuffers vglGenRenderbuffers
#define glBindRenderbuffer vglBindRenderbuffer
#define glRenderbufferStorageMultisample vglRenderbufferStorageMultisample
#define glRenderbufferStorage vglRenderbufferStorage
#define glBlitFramebuffer vglBlitFramebuffer
#define glCheckFramebufferStatus vglCheckFramebufferStatus
#define glDrawElements vglDrawElements
#define glDrawArrays vglDrawArrays
#define glViewport vglViewport
#define glClear vglClear
#define glClearColor vglClearColor
#define glEnable vglEnable
#define glDisable vglDisable
#define glBlendFunc vglBlendFunc
#define glDepthMask vglDepthMask
#define glCullFace vglCullFace
#define glFrontFace vglFrontFace
#define glReadPixels vglReadPixels
#define glDeleteBuffers vglDeleteBuffers
#define glDeleteVertexArrays vglDeleteVertexArrays
#define glDeleteTextures vglDeleteTextures
#define glDeleteFramebuffers vglDeleteFramebuffers
#define glDeleteRenderbuffers vglDeleteRenderbuffers
#define glDeleteProgram vglDeleteProgram
#define glDeleteShader vglDeleteShader
#define glGetError vglGetError
#define glPixelStorei vglPixelStorei
#define glDepthFunc vglDepthFunc
#define glColorMask vglColorMask
#define glPolygonOffset vglPolygonOffset
#define glScissor vglScissor
#define glReadBuffer vglReadBuffer
#define glDrawBuffers vglDrawBuffers
#define glBlendFuncSeparate vglBlendFuncSeparate
#define glTexParameterf vglTexParameterf
#define glClearDepth vglClearDepth
#define glGetIntegerv vglGetIntegerv
#define glDrawBuffer vglDrawBuffer
#define glGetString vglGetString
#define glTexImage2DMultisample vglTexImage2DMultisample
#define glGenQueries vglGenQueries
#define glBeginQuery vglBeginQuery
#define glEndQuery vglEndQuery
#define glGetQueryObjectiv vglGetQueryObjectiv
#define glGetQueryObjectui64v vglGetQueryObjectui64v
