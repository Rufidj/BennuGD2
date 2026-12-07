/* libc++'s locale.cpp (std::locale / byname facets) gets linked in as soon as any C++ code uses iostreams
   (Jolt does, in its non-hot paths). Its references to the per-locale libc functions below are undefined on
   the PS5 libc. Only std::locale("name") reaches them and nothing here builds a named locale, so these are
   inert, weak stubs: they only let the link resolve. */
#define W __attribute__((weak))
/* Los de analisis/formato numerico NO son inertes: Mesa (zink) lee las constantes de los shaders con strtod_l/strtof_l y
   el locale "C", asi que devolver 0 hace que todos los literales GLSL valgan 0 (shaders vacios, pantalla negra). Delegan
   en la version sin locale de la libc de la PS5, que ya es la "C". */
extern double strtod(const char *, char **);
extern float strtof(const char *, char **);
extern long double strtold(const char *, char **);
extern long long strtoll(const char *, char **, int);
extern unsigned long long strtoull(const char *, char **, int);
extern int vsscanf(const char *, const char *, __builtin_va_list);
extern int vsnprintf(char *, unsigned long, const char *, __builtin_va_list);
extern int vasprintf(char **, const char *, __builtin_va_list);
W long newlocale(int m, const char *n, long b) { (void)m; (void)n; (void)b; return 0; }
W void freelocale(long l) { (void)l; }
W long strcoll_l(const char *a, const char *b, long l) { (void)a; (void)b; (void)l; return 0; }
W long wcscoll_l(const int *a, const int *b, long l) { (void)a; (void)b; (void)l; return 0; }
W unsigned long strxfrm_l(char *d, const char *s, unsigned long n, long l) { (void)d; (void)s; (void)n; (void)l; return 0; }
W unsigned long wcsxfrm_l(int *d, const int *s, unsigned long n, long l) { (void)d; (void)s; (void)n; (void)l; return 0; }
W long iswctype_l(int c, long t, long l) { (void)c; (void)t; (void)l; return 0; }
W long long strtoll_l(const char *s, char **e, int b, long l) { (void)l; return strtoll(s, e, b); }
W unsigned long long strtoull_l(const char *s, char **e, int b, long l) { (void)l; return strtoull(s, e, b); }
W double strtod_l(const char *s, char **e, long l) { (void)l; return strtod(s, e); }
W float strtof_l(const char *s, char **e, long l) { (void)l; return strtof(s, e); }
W long double strtold_l(const char *s, char **e, long l) { (void)l; return strtold(s, e); }
W unsigned long strftime_l(char *s, unsigned long n, const char *f, const void *t, long l) { (void)s; (void)n; (void)f; (void)t; (void)l; return 0; }
W unsigned long mbsrtowcs_l(int *d, const char **s, unsigned long n, void *st, long l) { (void)d; (void)s; (void)n; (void)st; (void)l; return (unsigned long)-1; }
W int sscanf_l(const char *s, long l, const char *f, ...) { (void)l; __builtin_va_list a; __builtin_va_start(a, f); int r = vsscanf(s, f, a); __builtin_va_end(a); return r; }
W int snprintf_l(char *s, unsigned long n, long l, const char *f, ...) { (void)l; __builtin_va_list a; __builtin_va_start(a, f); int r = vsnprintf(s, n, f, a); __builtin_va_end(a); return r; }
W int asprintf_l(char **s, long l, const char *f, ...) { (void)l; __builtin_va_list a; __builtin_va_start(a, f); int r = vasprintf(s, f, a); __builtin_va_end(a); return r; }
W const void *__runes_for_locale(long l, int *p) { (void)l; (void)p; return 0; }
W long catopen(const char *n, int f) { (void)n; (void)f; return -1; }
W char *catgets(long c, int s, int m, const char *d) { (void)c; (void)s; (void)m; return (char *)d; }
W int catclose(long c) { (void)c; return 0; }
W unsigned btowc_l(int c, long l) { (void)c; (void)l; return (unsigned)-1; }
W int wctob_l(unsigned c, long l) { (void)c; (void)l; return -1; }
W void *localeconv_l(long l) { (void)l; return 0; }
W unsigned long ___mb_cur_max_l(long l) { (void)l; return 1; }
W unsigned long mbrlen_l(const char *s, unsigned long n, void *st, long l) { (void)s; (void)n; (void)st; (void)l; return (unsigned long)-1; }
W unsigned long mbrtowc_l(int *w, const char *s, unsigned long n, void *st, long l) { (void)w; (void)s; (void)n; (void)st; (void)l; return (unsigned long)-1; }
W unsigned long mbsnrtowcs_l(int *d, const char **s, unsigned long nms, unsigned long n, void *st, long l) { (void)d; (void)s; (void)nms; (void)n; (void)st; (void)l; return (unsigned long)-1; }
W int mbtowc_l(int *w, const char *s, unsigned long n, long l) { (void)w; (void)s; (void)n; (void)l; return -1; }
W unsigned long wcrtomb_l(char *s, int w, void *st, long l) { (void)s; (void)w; (void)st; (void)l; return (unsigned long)-1; }
W unsigned long wcsnrtombs_l(char *d, const int **s, unsigned long nwc, unsigned long n, void *st, long l) { (void)d; (void)s; (void)nwc; (void)n; (void)st; (void)l; return (unsigned long)-1; }
W unsigned long ___runetype_l(int c, long l) { (void)c; (void)l; return 0; }
W int ___tolower_l(int c, long l) { (void)l; return c; }
W int ___toupper_l(int c, long l) { (void)l; return c; }
