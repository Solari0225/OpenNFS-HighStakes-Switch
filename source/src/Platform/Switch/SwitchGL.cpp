#include <GL/glew.h>
#include <EGL/egl.h>
#include <switch.h>
#include <cstdio>
#include <cstring>

extern "C" {
GLboolean glewExperimental = GL_TRUE;

PFNGLACTIVETEXTUREPROC onfs_glActiveTexture = nullptr;
PFNGLATTACHSHADERPROC onfs_glAttachShader = nullptr;
PFNGLBINDATTRIBLOCATIONPROC onfs_glBindAttribLocation = nullptr;
PFNGLBINDBUFFERPROC onfs_glBindBuffer = nullptr;
PFNGLBINDFRAMEBUFFERPROC onfs_glBindFramebuffer = nullptr;
PFNGLBINDRENDERBUFFERPROC onfs_glBindRenderbuffer = nullptr;
PFNGLBINDSAMPLERPROC onfs_glBindSampler = nullptr;
PFNGLBINDTEXTUREPROC onfs_glBindTexture = nullptr;
PFNGLBINDVERTEXARRAYPROC onfs_glBindVertexArray = nullptr;
PFNGLBLENDEQUATIONPROC onfs_glBlendEquation = nullptr;
PFNGLBLENDEQUATIONSEPARATEPROC onfs_glBlendEquationSeparate = nullptr;
PFNGLBLENDFUNCPROC onfs_glBlendFunc = nullptr;
PFNGLBLENDFUNCSEPARATEPROC onfs_glBlendFuncSeparate = nullptr;
PFNGLBUFFERDATAPROC onfs_glBufferData = nullptr;
PFNGLBUFFERSUBDATAPROC onfs_glBufferSubData = nullptr;
PFNGLCHECKFRAMEBUFFERSTATUSPROC onfs_glCheckFramebufferStatus = nullptr;
PFNGLCLEARPROC onfs_glClear = nullptr;
PFNGLCLEARCOLORPROC onfs_glClearColor = nullptr;
PFNGLCLIPCONTROLPROC onfs_glClipControl = nullptr;
PFNGLCOMPILESHADERPROC onfs_glCompileShader = nullptr;
PFNGLCREATEPROGRAMPROC onfs_glCreateProgram = nullptr;
PFNGLCREATESHADERPROC onfs_glCreateShader = nullptr;
PFNGLCULLFACEPROC onfs_glCullFace = nullptr;
PFNGLDELETEBUFFERSPROC onfs_glDeleteBuffers = nullptr;
PFNGLDELETEFRAMEBUFFERSPROC onfs_glDeleteFramebuffers = nullptr;
PFNGLDELETEPROGRAMPROC onfs_glDeleteProgram = nullptr;
PFNGLDELETERENDERBUFFERSPROC onfs_glDeleteRenderbuffers = nullptr;
PFNGLDELETESAMPLERSPROC onfs_glDeleteSamplers = nullptr;
PFNGLDELETESHADERPROC onfs_glDeleteShader = nullptr;
PFNGLDELETETEXTURESPROC onfs_glDeleteTextures = nullptr;
PFNGLDELETEVERTEXARRAYSPROC onfs_glDeleteVertexArrays = nullptr;
PFNGLDEPTHFUNCPROC onfs_glDepthFunc = nullptr;
PFNGLDEPTHMASKPROC onfs_glDepthMask = nullptr;
PFNGLDETACHSHADERPROC onfs_glDetachShader = nullptr;
PFNGLDISABLEPROC onfs_glDisable = nullptr;
PFNGLDISABLEVERTEXATTRIBARRAYPROC onfs_glDisableVertexAttribArray = nullptr;
PFNGLDRAWARRAYSPROC onfs_glDrawArrays = nullptr;
PFNGLDRAWBUFFERPROC onfs_glDrawBuffer = nullptr;
PFNGLDRAWBUFFERSPROC onfs_glDrawBuffers = nullptr;
PFNGLDRAWELEMENTSPROC onfs_glDrawElements = nullptr;
PFNGLDRAWELEMENTSBASEVERTEXPROC onfs_glDrawElementsBaseVertex = nullptr;
PFNGLENABLEPROC onfs_glEnable = nullptr;
PFNGLENABLEVERTEXATTRIBARRAYPROC onfs_glEnableVertexAttribArray = nullptr;
PFNGLFRAMEBUFFERRENDERBUFFERPROC onfs_glFramebufferRenderbuffer = nullptr;
PFNGLFRAMEBUFFERTEXTURE2DPROC onfs_glFramebufferTexture2D = nullptr;
PFNGLFRAMEBUFFERTEXTURELAYERPROC onfs_glFramebufferTextureLayer = nullptr;
PFNGLFRONTFACEPROC onfs_glFrontFace = nullptr;
PFNGLGENBUFFERSPROC onfs_glGenBuffers = nullptr;
PFNGLGENFRAMEBUFFERSPROC onfs_glGenFramebuffers = nullptr;
PFNGLGENRENDERBUFFERSPROC onfs_glGenRenderbuffers = nullptr;
PFNGLGENSAMPLERSPROC onfs_glGenSamplers = nullptr;
PFNGLGENTEXTURESPROC onfs_glGenTextures = nullptr;
PFNGLGENVERTEXARRAYSPROC onfs_glGenVertexArrays = nullptr;
PFNGLGENERATEMIPMAPPROC onfs_glGenerateMipmap = nullptr;
PFNGLGETATTRIBLOCATIONPROC onfs_glGetAttribLocation = nullptr;
PFNGLGETBOOLEANVPROC onfs_glGetBooleanv = nullptr;
PFNGLGETERRORPROC onfs_glGetError = nullptr;
PFNGLGETFLOATVPROC onfs_glGetFloatv = nullptr;
PFNGLGETINTEGERVPROC onfs_glGetIntegerv = nullptr;
PFNGLGETPROGRAMINFOLOGPROC onfs_glGetProgramInfoLog = nullptr;
PFNGLGETPROGRAMIVPROC onfs_glGetProgramiv = nullptr;
PFNGLGETSHADERINFOLOGPROC onfs_glGetShaderInfoLog = nullptr;
PFNGLGETSHADERIVPROC onfs_glGetShaderiv = nullptr;
PFNGLGETSTRINGPROC onfs_glGetString = nullptr;
PFNGLGETSTRINGIPROC onfs_glGetStringi = nullptr;
PFNGLGETTEXIMAGEPROC onfs_glGetTexImage = nullptr;
PFNGLGETUNIFORMLOCATIONPROC onfs_glGetUniformLocation = nullptr;
PFNGLGETVERTEXATTRIBPOINTERVPROC onfs_glGetVertexAttribPointerv = nullptr;
PFNGLGETVERTEXATTRIBIVPROC onfs_glGetVertexAttribiv = nullptr;
PFNGLISENABLEDPROC onfs_glIsEnabled = nullptr;
PFNGLISPROGRAMPROC onfs_glIsProgram = nullptr;
PFNGLLINEWIDTHPROC onfs_glLineWidth = nullptr;
PFNGLLINKPROGRAMPROC onfs_glLinkProgram = nullptr;
PFNGLPIXELSTOREIPROC onfs_glPixelStorei = nullptr;
PFNGLPOLYGONMODEPROC onfs_glPolygonMode = nullptr;
PFNGLPOLYGONOFFSETPROC onfs_glPolygonOffset = nullptr;
PFNGLREADBUFFERPROC onfs_glReadBuffer = nullptr;
PFNGLREADPIXELSPROC onfs_glReadPixels = nullptr;
PFNGLRENDERBUFFERSTORAGEPROC onfs_glRenderbufferStorage = nullptr;
PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC onfs_glRenderbufferStorageMultisample = nullptr;
PFNGLTEXIMAGE2DMULTISAMPLEPROC onfs_glTexImage2DMultisample = nullptr;
PFNGLBLITFRAMEBUFFERPROC onfs_glBlitFramebuffer = nullptr;
PFNGLSAMPLERPARAMETERIPROC onfs_glSamplerParameteri = nullptr;
PFNGLSCISSORPROC onfs_glScissor = nullptr;
PFNGLSHADERSOURCEPROC onfs_glShaderSource = nullptr;
PFNGLTEXIMAGE2DPROC onfs_glTexImage2D = nullptr;
PFNGLTEXIMAGE3DPROC onfs_glTexImage3D = nullptr;
PFNGLTEXPARAMETERFPROC onfs_glTexParameterf = nullptr;
PFNGLTEXPARAMETERFVPROC onfs_glTexParameterfv = nullptr;
PFNGLTEXPARAMETERIPROC onfs_glTexParameteri = nullptr;
PFNGLTEXSTORAGE3DPROC onfs_glTexStorage3D = nullptr;
PFNGLTEXSUBIMAGE2DPROC onfs_glTexSubImage2D = nullptr;
PFNGLTEXSUBIMAGE3DPROC onfs_glTexSubImage3D = nullptr;
PFNGLTEXTUREPARAMETERIPROC onfs_glTextureParameteri = nullptr;
PFNGLTEXTUREVIEWPROC onfs_glTextureView = nullptr;
PFNGLUNIFORM1FPROC onfs_glUniform1f = nullptr;
PFNGLUNIFORM1FVPROC onfs_glUniform1fv = nullptr;
PFNGLUNIFORM1IPROC onfs_glUniform1i = nullptr;
PFNGLUNIFORM1UIPROC onfs_glUniform1ui = nullptr;
PFNGLUNIFORM2FPROC onfs_glUniform2f = nullptr;
PFNGLUNIFORM3FPROC onfs_glUniform3f = nullptr;
PFNGLUNIFORM3FVPROC onfs_glUniform3fv = nullptr;
PFNGLUNIFORM4FPROC onfs_glUniform4f = nullptr;
PFNGLUNIFORMMATRIX3FVPROC onfs_glUniformMatrix3fv = nullptr;
PFNGLUNIFORMMATRIX4FVPROC onfs_glUniformMatrix4fv = nullptr;
PFNGLUSEPROGRAMPROC onfs_glUseProgram = nullptr;
PFNGLVERTEXATTRIBIPOINTERPROC onfs_glVertexAttribIPointer = nullptr;
PFNGLVERTEXATTRIBPOINTERPROC onfs_glVertexAttribPointer = nullptr;
PFNGLVIEWPORTPROC onfs_glViewport = nullptr;

const GLubyte *glewGetErrorString(GLenum error) {
    return reinterpret_cast<const GLubyte *>(error == GLEW_OK ? "No error" : "Switch EGL OpenGL load error");
}

GLenum glewInit(void) {
    int missing = 0;
    onfs_glActiveTexture = reinterpret_cast<PFNGLACTIVETEXTUREPROC>(eglGetProcAddress("glActiveTexture"));
    if (!onfs_glActiveTexture) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glActiveTexture\n"); ++missing; }
    onfs_glAttachShader = reinterpret_cast<PFNGLATTACHSHADERPROC>(eglGetProcAddress("glAttachShader"));
    if (!onfs_glAttachShader) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glAttachShader\n"); ++missing; }
    onfs_glBindAttribLocation = reinterpret_cast<PFNGLBINDATTRIBLOCATIONPROC>(eglGetProcAddress("glBindAttribLocation"));
    if (!onfs_glBindAttribLocation) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindAttribLocation\n"); ++missing; }
    onfs_glBindBuffer = reinterpret_cast<PFNGLBINDBUFFERPROC>(eglGetProcAddress("glBindBuffer"));
    if (!onfs_glBindBuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindBuffer\n"); ++missing; }
    onfs_glBindFramebuffer = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(eglGetProcAddress("glBindFramebuffer"));
    if (!onfs_glBindFramebuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindFramebuffer\n"); ++missing; }
    onfs_glBindRenderbuffer = reinterpret_cast<PFNGLBINDRENDERBUFFERPROC>(eglGetProcAddress("glBindRenderbuffer"));
    if (!onfs_glBindRenderbuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindRenderbuffer\n"); ++missing; }
    onfs_glBindSampler = reinterpret_cast<PFNGLBINDSAMPLERPROC>(eglGetProcAddress("glBindSampler"));
    if (!onfs_glBindSampler) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindSampler\n"); ++missing; }
    onfs_glBindTexture = reinterpret_cast<PFNGLBINDTEXTUREPROC>(eglGetProcAddress("glBindTexture"));
    if (!onfs_glBindTexture) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindTexture\n"); ++missing; }
    onfs_glBindVertexArray = reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(eglGetProcAddress("glBindVertexArray"));
    if (!onfs_glBindVertexArray) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBindVertexArray\n"); ++missing; }
    onfs_glBlendEquation = reinterpret_cast<PFNGLBLENDEQUATIONPROC>(eglGetProcAddress("glBlendEquation"));
    if (!onfs_glBlendEquation) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBlendEquation\n"); ++missing; }
    onfs_glBlendEquationSeparate = reinterpret_cast<PFNGLBLENDEQUATIONSEPARATEPROC>(eglGetProcAddress("glBlendEquationSeparate"));
    if (!onfs_glBlendEquationSeparate) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBlendEquationSeparate\n"); ++missing; }
    onfs_glBlendFunc = reinterpret_cast<PFNGLBLENDFUNCPROC>(eglGetProcAddress("glBlendFunc"));
    if (!onfs_glBlendFunc) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBlendFunc\n"); ++missing; }
    onfs_glBlendFuncSeparate = reinterpret_cast<PFNGLBLENDFUNCSEPARATEPROC>(eglGetProcAddress("glBlendFuncSeparate"));
    if (!onfs_glBlendFuncSeparate) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBlendFuncSeparate\n"); ++missing; }
    onfs_glBufferData = reinterpret_cast<PFNGLBUFFERDATAPROC>(eglGetProcAddress("glBufferData"));
    if (!onfs_glBufferData) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBufferData\n"); ++missing; }
    onfs_glBufferSubData = reinterpret_cast<PFNGLBUFFERSUBDATAPROC>(eglGetProcAddress("glBufferSubData"));
    if (!onfs_glBufferSubData) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBufferSubData\n"); ++missing; }
    onfs_glCheckFramebufferStatus = reinterpret_cast<PFNGLCHECKFRAMEBUFFERSTATUSPROC>(eglGetProcAddress("glCheckFramebufferStatus"));
    if (!onfs_glCheckFramebufferStatus) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glCheckFramebufferStatus\n"); ++missing; }
    onfs_glClear = reinterpret_cast<PFNGLCLEARPROC>(eglGetProcAddress("glClear"));
    if (!onfs_glClear) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glClear\n"); ++missing; }
    onfs_glClearColor = reinterpret_cast<PFNGLCLEARCOLORPROC>(eglGetProcAddress("glClearColor"));
    if (!onfs_glClearColor) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glClearColor\n"); ++missing; }
    onfs_glClipControl = reinterpret_cast<PFNGLCLIPCONTROLPROC>(eglGetProcAddress("glClipControl"));
    if (!onfs_glClipControl) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glClipControl\n"); ++missing; }
    onfs_glCompileShader = reinterpret_cast<PFNGLCOMPILESHADERPROC>(eglGetProcAddress("glCompileShader"));
    if (!onfs_glCompileShader) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glCompileShader\n"); ++missing; }
    onfs_glCreateProgram = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(eglGetProcAddress("glCreateProgram"));
    if (!onfs_glCreateProgram) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glCreateProgram\n"); ++missing; }
    onfs_glCreateShader = reinterpret_cast<PFNGLCREATESHADERPROC>(eglGetProcAddress("glCreateShader"));
    if (!onfs_glCreateShader) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glCreateShader\n"); ++missing; }
    onfs_glCullFace = reinterpret_cast<PFNGLCULLFACEPROC>(eglGetProcAddress("glCullFace"));
    if (!onfs_glCullFace) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glCullFace\n"); ++missing; }
    onfs_glDeleteBuffers = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(eglGetProcAddress("glDeleteBuffers"));
    if (!onfs_glDeleteBuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteBuffers\n"); ++missing; }
    onfs_glDeleteFramebuffers = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(eglGetProcAddress("glDeleteFramebuffers"));
    if (!onfs_glDeleteFramebuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteFramebuffers\n"); ++missing; }
    onfs_glDeleteProgram = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(eglGetProcAddress("glDeleteProgram"));
    if (!onfs_glDeleteProgram) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteProgram\n"); ++missing; }
    onfs_glDeleteRenderbuffers = reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(eglGetProcAddress("glDeleteRenderbuffers"));
    if (!onfs_glDeleteRenderbuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteRenderbuffers\n"); ++missing; }
    onfs_glDeleteSamplers = reinterpret_cast<PFNGLDELETESAMPLERSPROC>(eglGetProcAddress("glDeleteSamplers"));
    if (!onfs_glDeleteSamplers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteSamplers\n"); ++missing; }
    onfs_glDeleteShader = reinterpret_cast<PFNGLDELETESHADERPROC>(eglGetProcAddress("glDeleteShader"));
    if (!onfs_glDeleteShader) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteShader\n"); ++missing; }
    onfs_glDeleteTextures = reinterpret_cast<PFNGLDELETETEXTURESPROC>(eglGetProcAddress("glDeleteTextures"));
    if (!onfs_glDeleteTextures) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteTextures\n"); ++missing; }
    onfs_glDeleteVertexArrays = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(eglGetProcAddress("glDeleteVertexArrays"));
    if (!onfs_glDeleteVertexArrays) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDeleteVertexArrays\n"); ++missing; }
    onfs_glDepthFunc = reinterpret_cast<PFNGLDEPTHFUNCPROC>(eglGetProcAddress("glDepthFunc"));
    if (!onfs_glDepthFunc) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDepthFunc\n"); ++missing; }
    onfs_glDepthMask = reinterpret_cast<PFNGLDEPTHMASKPROC>(eglGetProcAddress("glDepthMask"));
    if (!onfs_glDepthMask) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDepthMask\n"); ++missing; }
    onfs_glDetachShader = reinterpret_cast<PFNGLDETACHSHADERPROC>(eglGetProcAddress("glDetachShader"));
    if (!onfs_glDetachShader) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDetachShader\n"); ++missing; }
    onfs_glDisable = reinterpret_cast<PFNGLDISABLEPROC>(eglGetProcAddress("glDisable"));
    if (!onfs_glDisable) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDisable\n"); ++missing; }
    onfs_glDisableVertexAttribArray = reinterpret_cast<PFNGLDISABLEVERTEXATTRIBARRAYPROC>(eglGetProcAddress("glDisableVertexAttribArray"));
    if (!onfs_glDisableVertexAttribArray) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDisableVertexAttribArray\n"); ++missing; }
    onfs_glDrawArrays = reinterpret_cast<PFNGLDRAWARRAYSPROC>(eglGetProcAddress("glDrawArrays"));
    if (!onfs_glDrawArrays) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDrawArrays\n"); ++missing; }
    onfs_glDrawBuffer = reinterpret_cast<PFNGLDRAWBUFFERPROC>(eglGetProcAddress("glDrawBuffer"));
    if (!onfs_glDrawBuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDrawBuffer\n"); ++missing; }
    onfs_glDrawBuffers = reinterpret_cast<PFNGLDRAWBUFFERSPROC>(eglGetProcAddress("glDrawBuffers"));
    if (!onfs_glDrawBuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDrawBuffers\n"); ++missing; }
    onfs_glDrawElements = reinterpret_cast<PFNGLDRAWELEMENTSPROC>(eglGetProcAddress("glDrawElements"));
    if (!onfs_glDrawElements) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDrawElements\n"); ++missing; }
    onfs_glDrawElementsBaseVertex = reinterpret_cast<PFNGLDRAWELEMENTSBASEVERTEXPROC>(eglGetProcAddress("glDrawElementsBaseVertex"));
    if (!onfs_glDrawElementsBaseVertex) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glDrawElementsBaseVertex\n"); ++missing; }
    onfs_glEnable = reinterpret_cast<PFNGLENABLEPROC>(eglGetProcAddress("glEnable"));
    if (!onfs_glEnable) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glEnable\n"); ++missing; }
    onfs_glEnableVertexAttribArray = reinterpret_cast<PFNGLENABLEVERTEXATTRIBARRAYPROC>(eglGetProcAddress("glEnableVertexAttribArray"));
    if (!onfs_glEnableVertexAttribArray) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glEnableVertexAttribArray\n"); ++missing; }
    onfs_glFramebufferRenderbuffer = reinterpret_cast<PFNGLFRAMEBUFFERRENDERBUFFERPROC>(eglGetProcAddress("glFramebufferRenderbuffer"));
    if (!onfs_glFramebufferRenderbuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glFramebufferRenderbuffer\n"); ++missing; }
    onfs_glFramebufferTexture2D = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DPROC>(eglGetProcAddress("glFramebufferTexture2D"));
    if (!onfs_glFramebufferTexture2D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glFramebufferTexture2D\n"); ++missing; }
    onfs_glFramebufferTextureLayer = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURELAYERPROC>(eglGetProcAddress("glFramebufferTextureLayer"));
    if (!onfs_glFramebufferTextureLayer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glFramebufferTextureLayer\n"); ++missing; }
    onfs_glFrontFace = reinterpret_cast<PFNGLFRONTFACEPROC>(eglGetProcAddress("glFrontFace"));
    if (!onfs_glFrontFace) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glFrontFace\n"); ++missing; }
    onfs_glGenBuffers = reinterpret_cast<PFNGLGENBUFFERSPROC>(eglGetProcAddress("glGenBuffers"));
    if (!onfs_glGenBuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenBuffers\n"); ++missing; }
    onfs_glGenFramebuffers = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(eglGetProcAddress("glGenFramebuffers"));
    if (!onfs_glGenFramebuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenFramebuffers\n"); ++missing; }
    onfs_glGenRenderbuffers = reinterpret_cast<PFNGLGENRENDERBUFFERSPROC>(eglGetProcAddress("glGenRenderbuffers"));
    if (!onfs_glGenRenderbuffers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenRenderbuffers\n"); ++missing; }
    onfs_glGenSamplers = reinterpret_cast<PFNGLGENSAMPLERSPROC>(eglGetProcAddress("glGenSamplers"));
    if (!onfs_glGenSamplers) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenSamplers\n"); ++missing; }
    onfs_glGenTextures = reinterpret_cast<PFNGLGENTEXTURESPROC>(eglGetProcAddress("glGenTextures"));
    if (!onfs_glGenTextures) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenTextures\n"); ++missing; }
    onfs_glGenVertexArrays = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(eglGetProcAddress("glGenVertexArrays"));
    if (!onfs_glGenVertexArrays) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenVertexArrays\n"); ++missing; }
    onfs_glGenerateMipmap = reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(eglGetProcAddress("glGenerateMipmap"));
    if (!onfs_glGenerateMipmap) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGenerateMipmap\n"); ++missing; }
    onfs_glGetAttribLocation = reinterpret_cast<PFNGLGETATTRIBLOCATIONPROC>(eglGetProcAddress("glGetAttribLocation"));
    if (!onfs_glGetAttribLocation) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetAttribLocation\n"); ++missing; }
    onfs_glGetBooleanv = reinterpret_cast<PFNGLGETBOOLEANVPROC>(eglGetProcAddress("glGetBooleanv"));
    if (!onfs_glGetBooleanv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetBooleanv\n"); ++missing; }
    onfs_glGetError = reinterpret_cast<PFNGLGETERRORPROC>(eglGetProcAddress("glGetError"));
    if (!onfs_glGetError) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetError\n"); ++missing; }
    onfs_glGetFloatv = reinterpret_cast<PFNGLGETFLOATVPROC>(eglGetProcAddress("glGetFloatv"));
    if (!onfs_glGetFloatv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetFloatv\n"); ++missing; }
    onfs_glGetIntegerv = reinterpret_cast<PFNGLGETINTEGERVPROC>(eglGetProcAddress("glGetIntegerv"));
    if (!onfs_glGetIntegerv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetIntegerv\n"); ++missing; }
    onfs_glGetProgramInfoLog = reinterpret_cast<PFNGLGETPROGRAMINFOLOGPROC>(eglGetProcAddress("glGetProgramInfoLog"));
    if (!onfs_glGetProgramInfoLog) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetProgramInfoLog\n"); ++missing; }
    onfs_glGetProgramiv = reinterpret_cast<PFNGLGETPROGRAMIVPROC>(eglGetProcAddress("glGetProgramiv"));
    if (!onfs_glGetProgramiv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetProgramiv\n"); ++missing; }
    onfs_glGetShaderInfoLog = reinterpret_cast<PFNGLGETSHADERINFOLOGPROC>(eglGetProcAddress("glGetShaderInfoLog"));
    if (!onfs_glGetShaderInfoLog) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetShaderInfoLog\n"); ++missing; }
    onfs_glGetShaderiv = reinterpret_cast<PFNGLGETSHADERIVPROC>(eglGetProcAddress("glGetShaderiv"));
    if (!onfs_glGetShaderiv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetShaderiv\n"); ++missing; }
    onfs_glGetString = reinterpret_cast<PFNGLGETSTRINGPROC>(eglGetProcAddress("glGetString"));
    if (!onfs_glGetString) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetString\n"); ++missing; }
    onfs_glGetStringi = reinterpret_cast<PFNGLGETSTRINGIPROC>(eglGetProcAddress("glGetStringi"));
    if (!onfs_glGetStringi) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetStringi\n"); ++missing; }
    onfs_glGetTexImage = reinterpret_cast<PFNGLGETTEXIMAGEPROC>(eglGetProcAddress("glGetTexImage"));
    if (!onfs_glGetTexImage) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetTexImage\n"); ++missing; }
    onfs_glGetUniformLocation = reinterpret_cast<PFNGLGETUNIFORMLOCATIONPROC>(eglGetProcAddress("glGetUniformLocation"));
    if (!onfs_glGetUniformLocation) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetUniformLocation\n"); ++missing; }
    onfs_glGetVertexAttribPointerv = reinterpret_cast<PFNGLGETVERTEXATTRIBPOINTERVPROC>(eglGetProcAddress("glGetVertexAttribPointerv"));
    if (!onfs_glGetVertexAttribPointerv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetVertexAttribPointerv\n"); ++missing; }
    onfs_glGetVertexAttribiv = reinterpret_cast<PFNGLGETVERTEXATTRIBIVPROC>(eglGetProcAddress("glGetVertexAttribiv"));
    if (!onfs_glGetVertexAttribiv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glGetVertexAttribiv\n"); ++missing; }
    onfs_glIsEnabled = reinterpret_cast<PFNGLISENABLEDPROC>(eglGetProcAddress("glIsEnabled"));
    if (!onfs_glIsEnabled) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glIsEnabled\n"); ++missing; }
    onfs_glIsProgram = reinterpret_cast<PFNGLISPROGRAMPROC>(eglGetProcAddress("glIsProgram"));
    if (!onfs_glIsProgram) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glIsProgram\n"); ++missing; }
    onfs_glLineWidth = reinterpret_cast<PFNGLLINEWIDTHPROC>(eglGetProcAddress("glLineWidth"));
    if (!onfs_glLineWidth) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glLineWidth\n"); ++missing; }
    onfs_glLinkProgram = reinterpret_cast<PFNGLLINKPROGRAMPROC>(eglGetProcAddress("glLinkProgram"));
    if (!onfs_glLinkProgram) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glLinkProgram\n"); ++missing; }
    onfs_glPixelStorei = reinterpret_cast<PFNGLPIXELSTOREIPROC>(eglGetProcAddress("glPixelStorei"));
    if (!onfs_glPixelStorei) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glPixelStorei\n"); ++missing; }
    onfs_glPolygonMode = reinterpret_cast<PFNGLPOLYGONMODEPROC>(eglGetProcAddress("glPolygonMode"));
    if (!onfs_glPolygonMode) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glPolygonMode\n"); ++missing; }
    onfs_glPolygonOffset = reinterpret_cast<PFNGLPOLYGONOFFSETPROC>(eglGetProcAddress("glPolygonOffset"));
    if (!onfs_glPolygonOffset) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glPolygonOffset\n"); ++missing; }
    onfs_glReadBuffer = reinterpret_cast<PFNGLREADBUFFERPROC>(eglGetProcAddress("glReadBuffer"));
    if (!onfs_glReadBuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glReadBuffer\n"); ++missing; }
    onfs_glReadPixels = reinterpret_cast<PFNGLREADPIXELSPROC>(eglGetProcAddress("glReadPixels"));
    if (!onfs_glReadPixels) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glReadPixels\n"); ++missing; }
    onfs_glRenderbufferStorage = reinterpret_cast<PFNGLRENDERBUFFERSTORAGEPROC>(eglGetProcAddress("glRenderbufferStorage"));
    if (!onfs_glRenderbufferStorage) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glRenderbufferStorage\n"); ++missing; }
    onfs_glRenderbufferStorageMultisample = reinterpret_cast<PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC>(eglGetProcAddress("glRenderbufferStorageMultisample"));
    if (!onfs_glRenderbufferStorageMultisample) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glRenderbufferStorageMultisample\n"); ++missing; }
    onfs_glTexImage2DMultisample = reinterpret_cast<PFNGLTEXIMAGE2DMULTISAMPLEPROC>(eglGetProcAddress("glTexImage2DMultisample"));
    if (!onfs_glTexImage2DMultisample) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexImage2DMultisample\n"); ++missing; }
    onfs_glBlitFramebuffer = reinterpret_cast<PFNGLBLITFRAMEBUFFERPROC>(eglGetProcAddress("glBlitFramebuffer"));
    if (!onfs_glBlitFramebuffer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glBlitFramebuffer\n"); ++missing; }
    onfs_glSamplerParameteri = reinterpret_cast<PFNGLSAMPLERPARAMETERIPROC>(eglGetProcAddress("glSamplerParameteri"));
    if (!onfs_glSamplerParameteri) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glSamplerParameteri\n"); ++missing; }
    onfs_glScissor = reinterpret_cast<PFNGLSCISSORPROC>(eglGetProcAddress("glScissor"));
    if (!onfs_glScissor) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glScissor\n"); ++missing; }
    onfs_glShaderSource = reinterpret_cast<PFNGLSHADERSOURCEPROC>(eglGetProcAddress("glShaderSource"));
    if (!onfs_glShaderSource) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glShaderSource\n"); ++missing; }
    onfs_glTexImage2D = reinterpret_cast<PFNGLTEXIMAGE2DPROC>(eglGetProcAddress("glTexImage2D"));
    if (!onfs_glTexImage2D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexImage2D\n"); ++missing; }
    onfs_glTexImage3D = reinterpret_cast<PFNGLTEXIMAGE3DPROC>(eglGetProcAddress("glTexImage3D"));
    if (!onfs_glTexImage3D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexImage3D\n"); ++missing; }
    onfs_glTexParameterf = reinterpret_cast<PFNGLTEXPARAMETERFPROC>(eglGetProcAddress("glTexParameterf"));
    if (!onfs_glTexParameterf) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexParameterf\n"); ++missing; }
    onfs_glTexParameterfv = reinterpret_cast<PFNGLTEXPARAMETERFVPROC>(eglGetProcAddress("glTexParameterfv"));
    if (!onfs_glTexParameterfv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexParameterfv\n"); ++missing; }
    onfs_glTexParameteri = reinterpret_cast<PFNGLTEXPARAMETERIPROC>(eglGetProcAddress("glTexParameteri"));
    if (!onfs_glTexParameteri) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexParameteri\n"); ++missing; }
    onfs_glTexStorage3D = reinterpret_cast<PFNGLTEXSTORAGE3DPROC>(eglGetProcAddress("glTexStorage3D"));
    if (!onfs_glTexStorage3D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexStorage3D\n"); ++missing; }
    onfs_glTexSubImage2D = reinterpret_cast<PFNGLTEXSUBIMAGE2DPROC>(eglGetProcAddress("glTexSubImage2D"));
    if (!onfs_glTexSubImage2D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexSubImage2D\n"); ++missing; }
    onfs_glTexSubImage3D = reinterpret_cast<PFNGLTEXSUBIMAGE3DPROC>(eglGetProcAddress("glTexSubImage3D"));
    if (!onfs_glTexSubImage3D) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTexSubImage3D\n"); ++missing; }
    onfs_glTextureParameteri = reinterpret_cast<PFNGLTEXTUREPARAMETERIPROC>(eglGetProcAddress("glTextureParameteri"));
    if (!onfs_glTextureParameteri) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTextureParameteri\n"); ++missing; }
    onfs_glTextureView = reinterpret_cast<PFNGLTEXTUREVIEWPROC>(eglGetProcAddress("glTextureView"));
    if (!onfs_glTextureView) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glTextureView\n"); ++missing; }
    onfs_glUniform1f = reinterpret_cast<PFNGLUNIFORM1FPROC>(eglGetProcAddress("glUniform1f"));
    if (!onfs_glUniform1f) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform1f\n"); ++missing; }
    onfs_glUniform1fv = reinterpret_cast<PFNGLUNIFORM1FVPROC>(eglGetProcAddress("glUniform1fv"));
    if (!onfs_glUniform1fv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform1fv\n"); ++missing; }
    onfs_glUniform1i = reinterpret_cast<PFNGLUNIFORM1IPROC>(eglGetProcAddress("glUniform1i"));
    if (!onfs_glUniform1i) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform1i\n"); ++missing; }
    onfs_glUniform1ui = reinterpret_cast<PFNGLUNIFORM1UIPROC>(eglGetProcAddress("glUniform1ui"));
    if (!onfs_glUniform1ui) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform1ui\n"); ++missing; }
    onfs_glUniform2f = reinterpret_cast<PFNGLUNIFORM2FPROC>(eglGetProcAddress("glUniform2f"));
    if (!onfs_glUniform2f) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform2f\n"); ++missing; }
    onfs_glUniform3f = reinterpret_cast<PFNGLUNIFORM3FPROC>(eglGetProcAddress("glUniform3f"));
    if (!onfs_glUniform3f) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform3f\n"); ++missing; }
    onfs_glUniform3fv = reinterpret_cast<PFNGLUNIFORM3FVPROC>(eglGetProcAddress("glUniform3fv"));
    if (!onfs_glUniform3fv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform3fv\n"); ++missing; }
    onfs_glUniform4f = reinterpret_cast<PFNGLUNIFORM4FPROC>(eglGetProcAddress("glUniform4f"));
    if (!onfs_glUniform4f) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniform4f\n"); ++missing; }
    onfs_glUniformMatrix3fv = reinterpret_cast<PFNGLUNIFORMMATRIX3FVPROC>(eglGetProcAddress("glUniformMatrix3fv"));
    if (!onfs_glUniformMatrix3fv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniformMatrix3fv\n"); ++missing; }
    onfs_glUniformMatrix4fv = reinterpret_cast<PFNGLUNIFORMMATRIX4FVPROC>(eglGetProcAddress("glUniformMatrix4fv"));
    if (!onfs_glUniformMatrix4fv) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUniformMatrix4fv\n"); ++missing; }
    onfs_glUseProgram = reinterpret_cast<PFNGLUSEPROGRAMPROC>(eglGetProcAddress("glUseProgram"));
    if (!onfs_glUseProgram) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glUseProgram\n"); ++missing; }
    onfs_glVertexAttribIPointer = reinterpret_cast<PFNGLVERTEXATTRIBIPOINTERPROC>(eglGetProcAddress("glVertexAttribIPointer"));
    if (!onfs_glVertexAttribIPointer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glVertexAttribIPointer\n"); ++missing; }
    onfs_glVertexAttribPointer = reinterpret_cast<PFNGLVERTEXATTRIBPOINTERPROC>(eglGetProcAddress("glVertexAttribPointer"));
    if (!onfs_glVertexAttribPointer) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glVertexAttribPointer\n"); ++missing; }
    onfs_glViewport = reinterpret_cast<PFNGLVIEWPORTPROC>(eglGetProcAddress("glViewport"));
    if (!onfs_glViewport) { std::fprintf(stderr, "[SwitchGL] Missing GL proc: glViewport\n"); ++missing; }
    char msg[512];
    int n = std::snprintf(msg, sizeof(msg), "[SwitchGL] Loaded %d GL procs (missing=%d)\n", 109, missing);
    if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
    if (onfs_glGetString) {
        const char *ver = reinterpret_cast<const char *>(onfs_glGetString(GL_VERSION));
        const char *ren = reinterpret_cast<const char *>(onfs_glGetString(GL_RENDERER));
        n = std::snprintf(msg, sizeof(msg), "[SwitchGL] GL_VERSION=%s | GL_RENDERER=%s\n", ver ? ver : "null", ren ? ren : "null");
        if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
    }
    return (onfs_glCreateShader && onfs_glBindVertexArray && onfs_glTexStorage3D) ? GLEW_OK : GLEW_ERROR_NO_GL_VERSION;
}
} // extern "C"
