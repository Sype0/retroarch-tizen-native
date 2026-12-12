/* Link-time stand-in for libEGL.so.1, which the Tizen rootstrap lacks.
 * Only its symbol names matter: the TV's real libEGL is used at run time.
 * Never shipped. */
#define S(name) void name(void) {}
S(eglChooseConfig) S(eglCopyBuffers) S(eglCreateContext) S(eglCreatePbufferSurface)
S(eglCreatePixmapSurface) S(eglCreateWindowSurface) S(eglDestroyContext)
S(eglDestroySurface) S(eglGetConfigAttrib) S(eglGetConfigs) S(eglGetCurrentDisplay)
S(eglGetCurrentSurface) S(eglGetDisplay) S(eglGetError) S(eglGetProcAddress)
S(eglInitialize) S(eglMakeCurrent) S(eglQueryContext) S(eglQueryString)
S(eglQuerySurface) S(eglSwapBuffers) S(eglTerminate) S(eglWaitGL) S(eglWaitNative)
S(eglBindTexImage) S(eglReleaseTexImage) S(eglSurfaceAttrib) S(eglSwapInterval)
S(eglBindAPI) S(eglQueryAPI) S(eglCreatePbufferFromClientBuffer) S(eglReleaseThread)
S(eglWaitClient) S(eglGetCurrentContext) S(eglCreateSync) S(eglDestroySync)
S(eglClientWaitSync) S(eglGetSyncAttrib) S(eglCreateImage) S(eglDestroyImage)
S(eglGetPlatformDisplay) S(eglCreatePlatformWindowSurface)
S(eglCreatePlatformPixmapSurface) S(eglWaitSync)
S(eglCreateImageKHR) S(eglDestroyImageKHR)
