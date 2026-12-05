/*
 * gl_vita.c - GL de libmod_3d sobre vitaGL (PS Vita).
 *
 * 1) Funciones de GL que libmod_3d llama y vitaGL no tiene: no hacen nada.
 * 2) Traductor de shaders: el motor escribe GLSL de escritorio ("#version 330/400 core") y vitaGL solo traduce a Cg el
 *    GLSL al estilo GLES2 (attribute/varying, texture2D, gl_FragColor). Se engancha con -Wl,--wrap=glShaderSource (y
 *    glAttachShader/glLinkProgram para los layout(location) de los atributos), sin tocar los fuentes del motor:
 *      - los bloques "out VS_OUT { ... } vs_out;" pasan a variables sueltas VS_OUT_x
 *      - in/out de nivel superior -> attribute/varying; la salida del fragment shader -> gl_FragColor
 *      - layout(location = N) in T a;  -> attribute T a; + glBindAttribLocation(N, "a") antes de enlazar
 *      - texture() -> texture2D() / textureCube(), textureLod() -> texture2DLod()
 * 3) El shader principal (PBR, 16 texturas) no cabe en la Vita: se cambia por uno ligero (textura, color, sol, ambiente,
 *    niebla) con los mismos uniforms.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <GL/gl.h>

/* ---------------------------------------------------------------- 1) lo que vitaGL no tiene */
void glBindImageTexture( GLuint unit, GLuint texture, GLint level, GLboolean layered, GLint layer, GLenum access, GLenum format ) {}   /* compute */
void glTexParameterfv( GLenum target, GLenum pname, const GLfloat * params ) {}                       /* color de borde */
void glGetUniformiv( GLuint program, GLint location, GLint * params ) { if ( params ) *params = 0; }
void glGetUniformfv( GLuint program, GLint location, GLfloat * params ) { if ( params ) *params = 0.0f; }
/* consultas de oclusion: siempre "visible y lista" (no se oculta nada por consulta) */
void glGetQueryObjectuiv( GLuint id, GLenum pname, GLuint * params ) { if ( params ) *params = 1; }
void glTexImage3D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border,
                   GLenum format, GLenum type, const void * pixels ) {}                                    /* sin texturas 3D */
void glGetTexParameteriv( GLenum target, GLenum pname, GLint * params ) { if ( params ) *params = 0; }
void glGetTexImage( GLenum target, GLint level, GLenum format, GLenum type, void * pixels ) {}
void glDetachShader( GLuint program, GLuint shader ) {}

/* ---------------------------------------------------------------- 4) sombra del sol: profundidad empaquetada en RGBA8 */
static const char * vita_shadow_vert =
    "attribute vec3 position;\n"
    "uniform mat4 uLightSpaceMatrix;\n"
    "uniform mat4 uModel;\n"
    "varying float vProf;\n"
    "void main() {\n"
    "    vec4 p = uLightSpaceMatrix * (uModel * vec4(position, 1.0));\n"
    "    gl_Position = p;\n"
    "    vProf = p.z * 0.5 + 0.5;\n"               /* la proyeccion del sol es ortografica: w = 1 */
    "}\n";
static const char * vita_shadow_frag =
    "varying float vProf;\n"
    "void main() {\n"
    "    vec3 e = fract(clamp(vProf, 0.0, 0.99999) * vec3(1.0, 255.0, 65025.0));\n"
    "    e.xy -= e.yz * (1.0 / 255.0);\n"
    "    gl_FragColor = vec4(e, 1.0);\n"
    "}\n";
/* Shaders principales. La GPU de la Vita no puede con la luz calculada por pixel a 960x544: aqui TODA la luz se calcula
   por vertice (color con sol y color en sombra, con la misma curva de tono aplicada sobre un gris medio) y el pixel solo
   lee la textura, mira la sombra con una muestra y mezcla la niebla. */
#define VITA_VERT(FARO_DECL, FARO_MAIN) \
    "attribute vec3 position;\n" \
    "attribute vec3 normal;\n" \
    "attribute vec2 texcoord;\n" \
    "uniform mat4 uModel;\n" \
    "uniform mat4 uView;\n" \
    "uniform mat4 uProjection;\n" \
    "uniform mat3 uNormalMatrix;\n" \
    "uniform mat4 uLightSpaceMatrix;\n" \
    "uniform vec3 uAlbedoColor;\n" \
    "uniform vec3 uEntityColor;\n" \
    "uniform vec3 uAmbientLight;\n" \
    "uniform float uAmbientIntensity;\n" \
    "uniform vec3 uLightDirection;\n" \
    "uniform vec3 uLightColor;\n" \
    "uniform float uLightIntensity;\n" \
    "uniform int uFogEnabled;\n" \
    "uniform vec3 uFogColor;\n" \
    "uniform float uFogStart;\n" \
    "uniform float uFogEnd;\n" \
    "uniform vec3 uCameraPosition;\n" \
    "uniform int uScreen;\n" \
    "uniform float uExposure;\n" \
    "varying vec2 VS_OUT_texcoord;\n" \
    "varying vec3 vLuz;\n" \
    "varying vec3 vOscuro;\n" \
    "varying vec4 vNiebla;\n" \
    "varying vec3 vSombra;\n" \
    "uniform float uMojado;\n" \
    FARO_DECL \
    "vec3 curva(vec3 c) {\n" \
    "    vec3 x = c * (0.5 * uExposure);\n" \
    "    return min((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14) * 1.65, vec3(1.12));\n" \
    "}\n" \
    "void main() {\n" \
    "    vec4 w = uModel * vec4(position, 1.0);\n" \
    "    vec3 n = normalize(uNormalMatrix * normal);\n" \
    "    gl_Position = uProjection * (uView * w);\n" \
    "    VS_OUT_texcoord = texcoord;\n" \
    "    vSombra = (uLightSpaceMatrix * vec4(w.xyz + n * 0.12, 1.0)).xyz * 0.5 + 0.5;\n" \
    "    float d = dot(n, normalize(-uLightDirection)) * 0.45 + 0.55;\n" \
    "    vec3 amb = uAmbientLight * uAmbientIntensity * (2.4 + 0.4 * n.y);\n" \
    "    vec3 sol = uLightColor * (uLightIntensity * 0.85 * d);\n" \
    "    vec3 tinte = uAlbedoColor * uEntityColor;\n" \
    "    vLuz = curva(amb + sol) * tinte;\n" \
    "    vOscuro = curva(amb * 0.68 + sol * 0.12) * tinte;\n" \
    "    float f = 0.0;\n" \
    "    if (uFogEnabled == 1) f = clamp((distance(w.xyz, uCameraPosition) - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);\n" \
    "    vNiebla = vec4(curva(uFogColor * 2.0) * 0.55, f);\n" \
    "    float mojado = 1.0 - 0.32 * uMojado * clamp(n.y, 0.0, 1.0);\n" \
    "    vLuz *= mojado; vOscuro *= mojado;\n" \
    FARO_MAIN \
    "    if (uScreen == 1) { vLuz = uAlbedoColor; vOscuro = uAlbedoColor; vNiebla.a = 0.0; }\n" \
    "}\n"

/* FAROS (variante de noche): el foco del kart. El vertice pasa su posicion en el sistema del haz (lado, alto, delante),
   que se interpola exacta, y el pixel calcula el cono: se ve redondo aunque los triangulos de la pista sean grandes.
   Ademas un resplandor suave alrededor del kart, por vertice. */
#define VITA_FARO_DECL \
    "uniform vec3 uFaroPos;\n" \
    "uniform vec3 uFaroDir;\n" \
    "uniform vec3 uFaroCol;\n" \
    "uniform vec4 uHalo;\n" \
    "uniform vec3 uHaloCol;\n" \
    "varying vec3 vFaro;\n" \
    "varying vec3 vFaroLuz;\n"
#define VITA_FARO_MAIN \
    "    vec3 r = w.xyz - uFaroPos;\n" \
    "    float z = dot(r, uFaroDir);\n" \
    "    vFaro = vec3(r.x * uFaroDir.z - r.z * uFaroDir.x, r.y - uFaroDir.y * z, z);\n" \
    "    float cara = clamp(0.55 * n.y - 0.45 * dot(n, uFaroDir) + 0.35, 0.0, 1.0);\n" \
    "    vFaroLuz = tinte * uFaroCol * cara;\n" \
    "    vec3 h = w.xyz - uHalo.xyz;\n" \
    "    vec3 halo = tinte * uHaloCol * max(1.0 - dot(h, h) * uHalo.w, 0.0);\n" \
    "    vLuz += halo; vOscuro += halo;\n"

static const char * vita_main_vert = VITA_VERT( "", "" );
static const char * vita_main_vert_faro = VITA_VERT( VITA_FARO_DECL, VITA_FARO_MAIN );

#define VITA_FRAG(RECORTE, FARO_DECL, FARO_SUMA) \
    "varying vec2 VS_OUT_texcoord;\n" \
    "varying vec3 vLuz;\n" \
    "varying vec3 vOscuro;\n" \
    "varying vec4 vNiebla;\n" \
    "varying vec3 vSombra;\n" \
    "uniform sampler2D uAlbedoTexture;\n" \
    "uniform sampler2D uShadowMap;\n" \
    "uniform int uCastShadow;\n" \
    "uniform float uOpacity;\n" \
    FARO_DECL \
    "void main() {\n" \
    "    vec4 texel = texture2D(uAlbedoTexture, VS_OUT_texcoord);\n" \
    RECORTE \
    "    float s = 0.0;\n" \
    "    if (uCastShadow == 1 && abs(vSombra.x - 0.5) < 0.495 && abs(vSombra.y - 0.5) < 0.495 && vSombra.z <= 1.0)\n" \
    "        s = step(dot(texture2D(uShadowMap, vSombra.xy).rgb, vec3(1.0, 1.0 / 255.0, 1.0 / 65025.0)), vSombra.z - 0.0006);\n" \
    "    vec3 col = texel.rgb * mix(vLuz, vOscuro, s);\n" \
    FARO_SUMA \
    "    gl_FragColor = vec4(mix(col, vNiebla.rgb, vNiebla.a), uOpacity);\n" \
    "}\n"
#define VITA_RECORTA "    if (texel.a < 0.5) discard;\n"
#define VITA_FARO_FDECL "varying vec3 vFaro;\n" "varying vec3 vFaroLuz;\n"
#define VITA_FARO_FSUMA \
    "    float z = vFaro.z;\n" \
    "    float cono = clamp(1.0 - (vFaro.x * vFaro.x + 2.0 * vFaro.y * vFaro.y) / (0.65 * z * z + 0.5), 0.0, 1.0);\n" \
    "    float lejos = clamp(1.0 - z * (1.0 / 90.0), 0.0, 1.0);\n" \
    "    col += texel.rgb * vFaroLuz * (cono * lejos * lejos * clamp(z * 0.35 - 0.25, 0.0, 1.0));\n"
static const char * vita_main_frag = VITA_FRAG( "", "", "" );
static const char * vita_main_frag_recorte = VITA_FRAG( VITA_RECORTA, "", "" );
static const char * vita_main_frag_faro = VITA_FRAG( "", VITA_FARO_FDECL, VITA_FARO_FSUMA );
static const char * vita_main_frag_faro_recorte = VITA_FRAG( VITA_RECORTA, VITA_FARO_FDECL, VITA_FARO_FSUMA );

/* cielo: degradado y sol, sin nubes volumetricas (28 pasos de ruido por pixel: imposible en la Vita) */
static const char * vita_sky_frag =
    "varying vec3 vDir;\n"
    "uniform vec3 uTopColor;\n"
    "uniform vec3 uHorizonColor;\n"
    "uniform vec3 uSunDir;\n"
    "uniform vec3 uSunColor;\n"
    "uniform sampler2D uPanorama;\n"
    "uniform int uHasTex;\n"
    "void main() {\n"
    "    vec3 d = normalize(vDir);\n"
    "    vec3 col;\n"
    "    if (uHasTex == 1) {\n"
    "        col = texture2D(uPanorama, vec2(atan(d.z, d.x) / 6.2831853 + 0.5, acos(clamp(d.y, -1.0, 1.0)) / 3.14159265)).rgb;\n"
    "    } else {\n"
    "        col = mix(uHorizonColor, uTopColor, sqrt(clamp(d.y * 0.5 + 0.5, 0.0, 1.0)));\n"
    "        float s = max(dot(d, uSunDir), 0.0);\n"
    "        s *= s; s *= s; s *= s;\n"
    "        col += uSunColor * (s * 0.15 + s * s * s * s * s * s * s * s * 0.8);\n"
    "    }\n"
    "    gl_FragColor = vec4(clamp((col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14), 0.0, 1.0), 1.0);\n"
    "}\n";

/* ---------------------------------------------------------------- 2) traductor */
typedef struct { char * p; size_t n, cap; } Buf;
static void bput( Buf * b, const char * s, size_t n ) {
    if ( b->n + n + 1 > b->cap ) { b->cap = ( b->n + n + 1 ) * 2; b->p = realloc( b->p, b->cap ); }
    memcpy( b->p + b->n, s, n ); b->n += n; b->p[ b->n ] = 0;
}
static void bputs( Buf * b, const char * s ) { bput( b, s, strlen( s ) ); }

static int es_id( int c ) { return isalnum( c ) || c == '_'; }

/* sustituye la palabra a (no dentro de otro identificador) por b; libera s */
static char * cambiar_palabra( char * s, const char * a, const char * b ) {
    Buf o = { 0 }; size_t la = strlen( a ); char * q = s, * p;
    while ( ( p = strstr( q, a ) ) ) {
        int antes = ( p > s ) && es_id( ( unsigned char ) p[ -1 ] ), despues = es_id( ( unsigned char ) p[ la ] );
        bput( &o, q, ( size_t ) ( p - q ) );
        if ( antes || despues ) bput( &o, a, la ); else bputs( &o, b );
        q = p + la;
    }
    bputs( &o, q ); free( s );
    return o.p;
}
/* sustituye todas las apariciones de a por b; libera s */
static char * cambiar( char * s, const char * a, const char * b ) {
    Buf o = { 0 }; size_t la = strlen( a ); char * q = s, * p;
    while ( ( p = strstr( q, a ) ) ) { bput( &o, q, ( size_t ) ( p - q ) ); bputs( &o, b ); q = p + la; }
    bputs( &o, q ); free( s );
    return o.p;
}

/* "out BLOQUE { T a; ... } inst;" -> una variable suelta BLOQUE_a por miembro; "inst." pasa a "BLOQUE_" (como en web/gl_web.c) */
static char * aplanar_bloques( char * s ) {
    char * p = s;
    while ( ( p = strchr( p, '{' ) ) ) {
        char * ini = p; while ( ini > s && ini[ -1 ] != '\n' ) ini--;
        char dir[ 8 ], nom[ 64 ], inst[ 64 ];
        if ( sscanf( ini, " %7s %63[A-Za-z0-9_] {", dir, nom ) != 2 || ( strcmp( dir, "in" ) && strcmp( dir, "out" ) ) ) { p++; continue; }
        char * fin = strchr( p, '}' );
        if ( !fin || sscanf( fin + 1, " %63[A-Za-z0-9_] ;", inst ) != 1 ) { p++; continue; }
        char * despues = strchr( fin, ';' ) + 1;
        Buf nuevo = { 0 }; char * m = p + 1;
        while ( m < fin ) {
            char tipo[ 32 ], var[ 64 ], l[ 200 ]; int usado = 0;
            if ( sscanf( m, " %31s %63[^;] ;%n", tipo, var, &usado ) < 2 || !usado || m + usado > fin ) break;
            snprintf( l, sizeof l, "%s %s %s_%s;\n", dir, tipo, nom, var ); bputs( &nuevo, l );
            m += usado;
        }
        Buf r = { 0 };
        bput( &r, s, ( size_t ) ( ini - s ) ); if ( nuevo.p ) bputs( &r, nuevo.p ); bputs( &r, despues );
        free( nuevo.p ); free( s ); s = r.p;
        char a[ 80 ], b[ 80 ]; snprintf( a, sizeof a, "%s.", inst ); snprintf( b, sizeof b, "%s_", nom );
        s = cambiar( s, a, b );
        p = s;
    }
    return s;
}

/* atributos con layout(location) de cada vertex shader, y el vertex shader de cada programa */
#define MAX_ATR 16
typedef struct { GLuint sh; int n; int loc[ MAX_ATR ]; char nom[ MAX_ATR ][ 48 ]; } Atr;
static Atr g_atr[ 512 ]; static int g_natr = 0;
typedef struct { GLuint prog, vs; } Prog;
static Prog g_prog[ 512 ]; static int g_nprog = 0;
static Atr * atr_de( GLuint sh, int crear ) {
    for ( int i = 0; i < g_natr; i++ ) if ( g_atr[ i ].sh == sh ) { if ( crear ) g_atr[ i ].n = 0; return &g_atr[ i ]; }
    if ( !crear ) return NULL;
    Atr * a = &g_atr[ g_natr < 512 ? g_natr++ : 511 ]; a->sh = sh; a->n = 0; return a;
}

/* Recorre las declaraciones de nivel superior (las que empiezan tras ; { } o salto de linea) */
static char * traducir( const char * src, int vertex, Atr * atr, char * salida_frag, size_t tam_sf ) {
    char * t = strdup( src );
    /* fuera #version y precision */
    { char * v = strstr( t, "#version" ); if ( v ) { char * e = strchr( v, '\n' ); memset( v, ' ', e ? ( size_t ) ( e - v ) : strlen( v ) ); } }
    t = aplanar_bloques( t );
    Buf o = { 0 }; const char * q = t; int inicio = 1;
    salida_frag[ 0 ] = 0;
    while ( *q ) {
        if ( inicio ) {
            const char * w = q; while ( *w == ' ' || *w == '\t' ) w++;
            const char * d = w; int loc = -1;
            if ( !strncmp( d, "layout", 6 ) ) {
                const char * par = strchr( d, '(' ), * cie = par ? strchr( par, ')' ) : NULL;
                if ( par && cie ) { const char * l = strstr( par, "location" ); if ( l && l < cie ) { l = strchr( l, '=' ); if ( l && l < cie ) loc = atoi( l + 1 ); } d = cie + 1; while ( *d == ' ' ) d++; }
            }
            for ( ;; ) {    /* calificadores que GLSL antiguo no tiene */
                if ( !strncmp( d, "flat ", 5 ) ) d += 5; else if ( !strncmp( d, "smooth ", 7 ) ) d += 7;
                else if ( !strncmp( d, "noperspective ", 14 ) ) d += 14; else if ( !strncmp( d, "centroid ", 9 ) ) d += 9; else break;
                while ( *d == ' ' ) d++;
            }
            int es_in = !strncmp( d, "in ", 3 ), es_out = !strncmp( d, "out ", 4 );
            const char * pc = strchr( d, ';' ), * pa = strchr( d, '(' );
            if ( ( es_in || es_out ) && pc && ( !pa || pa > pc ) ) {
                char tipo[ 32 ] = "", nom[ 64 ] = "";
                sscanf( d + ( es_in ? 3 : 4 ), " %31s %63[A-Za-z0-9_]", tipo, nom );
                if ( vertex && es_in ) {
                    bputs( &o, "attribute " ); bput( &o, d + 3, ( size_t ) ( pc - ( d + 3 ) ) + 1 );
                    if ( loc >= 0 && atr && atr->n < MAX_ATR ) { atr->loc[ atr->n ] = loc; snprintf( atr->nom[ atr->n ], 48, "%s", nom ); atr->n++; }
                } else if ( !vertex && es_out ) {
                    snprintf( salida_frag, tam_sf, "%s", nom );                     /* desaparece: es gl_FragColor */
                } else {
                    bputs( &o, "varying " ); bput( &o, d + ( es_in ? 3 : 4 ), ( size_t ) ( pc - ( d + ( es_in ? 3 : 4 ) ) ) + 1 );
                }
                q = pc + 1; inicio = 1;
                continue;
            }
            if ( !strncmp( d, "precision ", 10 ) && pc ) { q = pc + 1; inicio = 1; continue; }
        }
        char c = *q++;
        bput( &o, &c, 1 );
        if ( c == ';' || c == '{' || c == '}' || c == '\n' ) inicio = 1;
        else if ( c != ' ' && c != '\t' ) inicio = 0;
    }
    free( t ); t = o.p;
    if ( !vertex && salida_frag[ 0 ] ) t = cambiar_palabra( t, salida_frag, "gl_FragColor" );
    /* texturas: cubos por nombre */
    {
        char * p = t;
        Buf cubos = { 0 };
        while ( ( p = strstr( p, "samplerCube" ) ) ) {
            char nom[ 64 ]; if ( sscanf( p + 11, " %63[A-Za-z0-9_]", nom ) == 1 ) { bputs( &cubos, nom ); bputs( &cubos, "\n" ); }
            p += 11;
        }
        t = cambiar_palabra( t, "texture", "texture2D" );
        t = cambiar_palabra( t, "textureLod", "texture2DLod" );
        if ( cubos.p ) {
            char * c = cubos.p, * nl;
            while ( ( nl = strchr( c, '\n' ) ) ) {
                *nl = 0; char a[ 96 ], b[ 96 ];
                snprintf( a, sizeof a, "texture2D(%s", c ); snprintf( b, sizeof b, "textureCube(%s", c ); t = cambiar( t, a, b );
                snprintf( a, sizeof a, "texture2D( %s", c ); snprintf( b, sizeof b, "textureCube( %s", c ); t = cambiar( t, a, b );
                c = nl + 1;
            }
            free( cubos.p );
        }
    }
    return t;
}

static void registrar_error( GLuint s, const char * que ) {
    GLint ok = 1; glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
    if ( ok ) return;
    char log[ 1024 ] = ""; glGetShaderInfoLog( s, sizeof log, NULL, log );
    fprintf( stderr, "VITA: shader %u no compila (%.60s...): %s\n", s, que, log );
}

void __real_glShaderSource( GLuint s, GLsizei n, const GLchar * const * str, const GLint * len );
void __wrap_glShaderSource( GLuint s, GLsizei n, const GLchar * const * str, const GLint * len ) {
    if ( n == 1 && str && str[ 0 ] && ( !len || len[ 0 ] < 0 ) ) {
        const char * src = str[ 0 ], * v = strstr( src, "#version " );
        if ( v && ( !strncmp( v + 9, "330", 3 ) || !strncmp( v + 9, "400", 3 ) || !strncmp( v + 9, "300", 3 ) ) ) {
            int vertex = strstr( src, "gl_Position" ) != NULL;
            char fragout[ 64 ];
            char * t;
            if ( vertex && strstr( src, "uNormalMatrix" ) && strstr( src, "uView" ) && strstr( src, "VS_OUT" ) && !strstr( src, "uBones" ) && strstr( src, "vs_out.texcoord = texcoord;" ) ) {
                Atr * a = atr_de( s, 1 );                                                       /* vertex del PBR */
                static const char * nom[ 3 ] = { "position", "normal", "texcoord" };
                for ( a->n = 0; a->n < 3; a->n++ ) { a->loc[ a->n ] = a->n; snprintf( a->nom[ a->n ], 48, "%s", nom[ a->n ] ); }
                t = strdup( strstr( src, "VITA_FARO" ) ? vita_main_vert_faro : vita_main_vert );
            }
            else if ( vertex && strstr( src, "gl_Position = uLightSpaceMatrix * uModel * vec4(position, 1.0);" ) ) {
                Atr * a = atr_de( s, 1 ); a->n = 1; a->loc[ 0 ] = 0; snprintf( a->nom[ 0 ], 48, "position" );
                t = strdup( vita_shadow_vert );
            }
            else if ( !vertex && strstr( src, "Just output dummy color (not used in shadow pass)" ) ) t = strdup( vita_shadow_frag );
            else if ( !vertex && strstr( src, "uBiomeSnow" ) && strstr( src, "uAlbedoTexture" ) ) {   /* el PBR */
                FILE * f = fopen( "ux0:data/bennugd2/rojo", "r" );
                if ( f ) { fclose( f ); t = strdup( "void main() { gl_FragColor = vec4(1.0, 0.0, 0.0, 1.0); }\n" ); }
                else if ( strstr( src, "VITA_FARO" ) ) t = strdup( strstr( src, "VITA_RECORTE" ) ? vita_main_frag_faro_recorte : vita_main_frag_faro );
                else t = strdup( strstr( src, "VITA_RECORTE" ) ? vita_main_frag_recorte : vita_main_frag );
            }
            else if ( !vertex && strstr( src, "uCloudAmt" ) && strstr( src, "uPanorama" ) ) t = strdup( vita_sky_frag );
            else t = traducir( src, vertex, vertex ? atr_de( s, 1 ) : NULL, fragout, sizeof fragout );
            static int dump = -1; if ( dump < 0 ) { FILE * f = fopen( "ux0:data/bennugd2/shaderlog", "r" ); dump = f != NULL; if ( f ) fclose( f ); }
            if ( dump ) fprintf( stderr, "VITA: shader %u traducido:\n%s\n----\n", s, t );
            const char * p = t;
            __real_glShaderSource( s, 1, &p, NULL );
            free( t );
            return;
        }
    }
    __real_glShaderSource( s, n, str, len );
}

void __real_glCompileShader( GLuint s );
void __wrap_glCompileShader( GLuint s ) {
    __real_glCompileShader( s );
    registrar_error( s, "" );
}

void __real_glAttachShader( GLuint p, GLuint s );
void __wrap_glAttachShader( GLuint p, GLuint s ) {
    if ( atr_de( s, 0 ) ) {
        int i; for ( i = 0; i < g_nprog && g_prog[ i ].prog != p; i++ );
        if ( i == g_nprog && g_nprog < 512 ) g_nprog++;
        if ( i < 512 ) { g_prog[ i ].prog = p; g_prog[ i ].vs = s; }
    }
    __real_glAttachShader( p, s );
}

void __real_glLinkProgram( GLuint p );
void __wrap_glLinkProgram( GLuint p ) {
    for ( int i = 0; i < g_nprog; i++ ) if ( g_prog[ i ].prog == p ) {
        Atr * a = atr_de( g_prog[ i ].vs, 0 );
        if ( a ) for ( int k = 0; k < a->n; k++ ) glBindAttribLocation( p, ( GLuint ) a->loc[ k ], a->nom[ k ] );
    }
    __real_glLinkProgram( p );
    GLint ok = 1; glGetProgramiv( p, GL_LINK_STATUS, &ok );
    if ( !ok ) { char log[ 1024 ] = ""; glGetProgramInfoLog( p, sizeof log, NULL, log ); fprintf( stderr, "VITA: programa %u no enlaza: %s\n", p, log ); }
}
