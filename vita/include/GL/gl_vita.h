/* constantes y funciones de GL de escritorio que usa libmod_3d y vitaGL no tiene */
#ifndef BGD_GL_VITA_H
#define BGD_GL_VITA_H
#ifndef GL_TEXTURE_MAX_LEVEL
#define GL_TEXTURE_MAX_LEVEL        0x813D
#endif
#ifndef GL_TEXTURE_BASE_LEVEL
#define GL_TEXTURE_BASE_LEVEL       0x813C
#endif
#ifndef GL_TEXTURE_WRAP_R
#define GL_TEXTURE_WRAP_R           0x8072
#endif
#ifndef GL_CLAMP_TO_BORDER
#define GL_CLAMP_TO_BORDER          GL_CLAMP_TO_EDGE     /* sin borde: lo de fuera del mapa repite el ultimo texel */
#endif
#ifndef GL_TEXTURE_BORDER_COLOR
#define GL_TEXTURE_BORDER_COLOR     0x1004
#endif
#ifndef GL_R8
#define GL_R8                       0x8229
#endif
#ifndef GL_RG8
#define GL_RG8                      0x822B
#endif
#ifndef GL_RG16F
#define GL_RG16F                    0x822F
#endif
#ifndef GL_RGB16F
#define GL_RGB16F                   0x881B
#endif
#define GL_PATCHES                  0x000E
#define GL_PATCH_VERTICES           0x8E72
#define GL_TESS_EVALUATION_SHADER   0x8E87
#define GL_TESS_CONTROL_SHADER      0x8E88
#ifndef GL_TEXTURE_2D_ARRAY
#define GL_TEXTURE_2D_ARRAY         0x8C1A               /* el RHI la nombra; en Vita no se crean (sin texturas array) */
#endif
#ifndef GL_VERTEX_ARRAY_BINDING
#define GL_VERTEX_ARRAY_BINDING     0x85B5
#endif
#ifdef __cplusplus
extern "C" {
#endif
static inline void glPatchParameteri( GLenum p, GLint v ) { ( void ) p; ( void ) v; }                 /* sin teselacion */
static inline void glDispatchCompute( GLuint x, GLuint y, GLuint z ) { ( void ) x; ( void ) y; ( void ) z; }   /* sin compute */
static inline void glMemoryBarrier( GLbitfield b ) { ( void ) b; }
static inline void glUniform4uiv( GLint l, GLsizei n, const GLuint * v ) { ( void ) l; ( void ) n; ( void ) v; }
static inline void glTexSubImage3D( GLenum t, GLint lv, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei d, GLenum f, GLenum ty, const void * p )
    { ( void ) t; ( void ) lv; ( void ) x; ( void ) y; ( void ) z; ( void ) w; ( void ) h; ( void ) d; ( void ) f; ( void ) ty; ( void ) p; }   /* sin texturas array */
static inline void glFramebufferTextureLayer( GLenum t, GLenum a, GLuint tex, GLint lv, GLint ly ) { ( void ) t; ( void ) a; ( void ) tex; ( void ) lv; ( void ) ly; }
/* en gl_vita.c: no existen en vitaGL */
void glBindImageTexture( GLuint unit, GLuint texture, GLint level, GLboolean layered, GLint layer, GLenum access, GLenum format );
void glTexParameterfv( GLenum target, GLenum pname, const GLfloat * params );
void glGetUniformiv( GLuint program, GLint location, GLint * params );
void glGetUniformfv( GLuint program, GLint location, GLfloat * params );
void glGetQueryObjectuiv( GLuint id, GLenum pname, GLuint * params );
void glTexImage3D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const void * pixels );
void glGetTexParameteriv( GLenum target, GLenum pname, GLint * params );
void glGetTexImage( GLenum target, GLint level, GLenum format, GLenum type, void * pixels );
void glDetachShader( GLuint program, GLuint shader );
#ifdef __cplusplus
}
#endif
#endif
