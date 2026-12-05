/* WebGL 2 no tiene compute shaders. El motor lo detecta (glcaps) y no llega a llamar a estas, pero hay que enlazarlas. */
#include <GLES3/gl31.h>
void glDispatchCompute(GLuint x, GLuint y, GLuint z) { (void)x; (void)y; (void)z; }
void glMemoryBarrier(GLbitfield b) { (void)b; }
void glBindImageTexture(GLuint u, GLuint t, GLint l, GLboolean la, GLint ly, GLenum a, GLenum f) { (void)u; (void)t; (void)l; (void)la; (void)ly; (void)a; (void)f; }

/* Los shaders del motor son GLSL de escritorio ("#version 330 core"): aqui se pasan a GLSL ES 3.00.
   Se engancha con -Wl,--wrap=glShaderSource, sin tocar los fuentes del motor. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

/* sustituye todas las apariciones de a por b; libera s y devuelve la copia */
static char *cambiar(char *s, const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b), n = 0;
    char *p;
    for (p = s; (p = strstr(p, a)); p += la) n++;
    if (!n) return s;
    char *r = (char *)malloc(strlen(s) + n * lb + 1), *w = r, *q = s;
    while ((p = strstr(q, a))) { memcpy(w, q, p - q); w += p - q; memcpy(w, b, lb); w += lb; q = p + la; }
    strcpy(w, q); free(s);
    return r;
}

/* "out BLOQUE { T a; ... } inst;" no existe en ES 3.00: una variable suelta BLOQUE_a por miembro e "inst." pasa a "BLOQUE_" */
static char *aplanar_bloques(char *s) {
    char *p = s;
    while ((p = strchr(p, '{'))) {
        char *ini = p; while (ini > s && ini[-1] != '\n') ini--;
        char dir[8], nom[64], inst[64];
        if (sscanf(ini, " %7s %63[A-Za-z0-9_] {", dir, nom) != 2 || (strcmp(dir, "in") && strcmp(dir, "out"))) { p++; continue; }
        char *fin = strchr(p, '}');
        if (!fin || sscanf(fin + 1, " %63[A-Za-z0-9_] ;", inst) != 1) { p++; continue; }
        char *despues = strchr(fin, ';') + 1;
        char nuevo[2048]; size_t k = 0; char *m = p + 1;
        while (m < fin && k < sizeof nuevo - 200) {
            char tipo[32], var[64]; int usado = 0;
            if (sscanf(m, " %31s %63[^;] ;%n", tipo, var, &usado) < 2 || !usado || m + usado > fin) break;
            k += snprintf(nuevo + k, sizeof nuevo - k, "%s %s %s_%s;\n", dir, tipo, nom, var);
            m += usado;
        }
        nuevo[k] = 0;
        size_t pre = ini - s;
        char *r = (char *)malloc(pre + k + strlen(despues) + 1);
        memcpy(r, s, pre); memcpy(r + pre, nuevo, k); strcpy(r + pre + k, despues);
        free(s); s = r;
        char a[80], b[80]; snprintf(a, sizeof a, "%s.", inst); snprintf(b, sizeof b, "%s_", nom);
        s = cambiar(s, a, b);
        p = s;
    }
    return s;
}

void __real_glShaderSource(GLuint s, GLsizei n, const GLchar *const *str, const GLint *len);
void __wrap_glShaderSource(GLuint s, GLsizei n, const GLchar *const *str, const GLint *len) {
    static const char pre[] = "#version 300 es\n"
        "precision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DShadow;\n"
        "precision highp sampler3D; precision highp samplerCube; precision highp sampler2DArray; precision highp sampler2DArrayShadow;\n";
    if (n == 1 && !len && str && str[0]) {
        const char *src = str[0], *v = strstr(src, "#version ");
        if (v && (!strncmp(v + 9, "330", 3) || !strncmp(v + 9, "400", 3))) {
            const char *resto = strchr(v, '\n');
            if (resto) {
                char *t = strdup(resto + 1);
                t = aplanar_bloques(t);
                t = cambiar(t, "#define SMAA_GLSL_4 1", "#define SMAA_GLSL_3 1");        /* ES 3.00 no tiene textureGather ni fma */
                int viejo = strstr(t, "gl_FragColor") != NULL;
                if (viejo) t = cambiar(t, "gl_FragColor", "bgd_FragColor");
                const char *sal = viejo ? "out vec4 bgd_FragColor;\n" : "";
                char *todo = (char *)malloc(sizeof pre + strlen(sal) + strlen(t) + 1);
                strcpy(todo, pre); strcat(todo, sal); strcat(todo, t);
                const char *p = todo;
                __real_glShaderSource(s, 1, &p, NULL);
                free(todo); free(t);
                return;
            }
        }
    }
    __real_glShaderSource(s, n, str, len);
}

/* ES 3 es estricto con las texturas de profundidad: nada de formato sin tamano ni datos GL_FLOAT con 24 bits.
   (-Wl,--wrap=glTexImage2D) */
void __real_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *d);
void __wrap_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *d) {
    /* no se puede dibujar en RGB16F/RGB32F (la luz ambiental lo necesita): con una cuarta componente si */
    if (!d && f == GL_RGB && (i == GL_RGB16F || i == GL_RGB32F)) { i = i == GL_RGB16F ? GL_RGBA16F : GL_RGBA32F; f = GL_RGBA; }
    if (f == GL_DEPTH_COMPONENT && !d && (i == GL_DEPTH_COMPONENT || i == GL_DEPTH_COMPONENT24)) { i = GL_DEPTH_COMPONENT24; ty = GL_UNSIGNED_INT; }
    __real_glTexImage2D(t, l, i, w, h, b, f, ty, d);
}

#ifdef BGD_GLDEBUG
#include <emscripten.h>
void __real_glClear(GLbitfield m);
void __wrap_glClear(GLbitfield m) {
    static int n = 0;
    GLenum st = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE && n < 6) {
        GLint tipo = 0, nombre = 0; n++;
        glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &tipo);
        if (tipo) glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &nombre);
        printf("GLDEBUG: clear en framebuffer incompleto 0x%x (color 0x%x #%d)\n", st, tipo, nombre);
        emscripten_run_script("console.log(new Error().stack)");
    }
    __real_glClear(m);
}
#endif

/* capacidades que solo existen en GL de escritorio: pedirlas en WebGL llena la consola de errores cada fotograma */
static int solo_escritorio(GLenum c) { return c == 0x8642 || c == 0x884F || c == 0x809D || c == 0x8DB9 || c == 0x864F || c == 0x2848; }
void __real_glEnable(GLenum c);  void __wrap_glEnable(GLenum c)  { if (!solo_escritorio(c)) __real_glEnable(c); }
void __real_glDisable(GLenum c); void __wrap_glDisable(GLenum c) { if (!solo_escritorio(c)) __real_glDisable(c); }
