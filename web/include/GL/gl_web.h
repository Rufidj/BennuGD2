/* constantes y funciones de GL de escritorio que usa libmod_3d y no estan en ES 3 / WebGL 2 */
#define GL_CLAMP_TO_BORDER          GL_CLAMP_TO_EDGE     /* sin borde: lo de fuera del mapa repite el ultimo texel */
#define GL_TEXTURE_BORDER_COLOR     0x1004
#define GL_LINE                     0x1B01
#define GL_FILL                     0x1B02
#define GL_PATCH_VERTICES           0x8E72
#define GL_TESS_EVALUATION_SHADER   0x8E87
#define GL_TESS_CONTROL_SHADER      0x8E88
static inline void glPolygonMode(GLenum f, GLenum m) { (void)f; (void)m; }                 /* sin modo alambre */
static inline void glPatchParameteri(GLenum p, GLint v) { (void)p; (void)v; }              /* sin teselacion */
static inline void glGetTexImage(GLenum t, GLint l, GLenum f, GLenum ty, void *d) { (void)t; (void)l; (void)f; (void)ty; (void)d; }
