/*
 * rd_gl1_rec.h  A frame's GL calls kept as a list and made later, on another thread (in rd_gl1.c)
 *
 * Recording puts these in the GL's place: each call's arguments go into the list, with the texels it was given, and a
 * draw's vertices and indices into two arrays that the replay sends as one buffer each. Nothing of rd_gl1's is read by
 * the replay, so the next frame can be made meanwhile. Only the calls a frame makes are here.
 */

typedef struct {
    uint32_t* cmd;
    uint8_t* vtx;
    GLushort* idx;
    int maxcmd, maxvtx, maxidx, ncmd, nvtx, nidx, failed;
} REC;

enum {
    R_VIEWPORT, R_CLEARCOLOR, R_CLEARDEPTH, R_CLEAR, R_ENABLE, R_DISABLE, R_HINT, R_DEPTHFUNC, R_DEPTHMASK, R_BLENDFUNC,
    R_ALPHAFUNC, R_SHADEMODEL, R_MATRIXMODE, R_LOADIDENTITY, R_LOADMATRIX, R_TEXENVI, R_TEXENVF, R_TEXENVFV, R_DELTEX,
    R_BINDTEX, R_TEXIMAGE, R_TEXSUB, R_TEXPARAM, R_PIXELSTORE, R_ACTIVE, R_CLIENTACTIVE, R_ENABLECS, R_DISABLECS,
    R_BINDFB, R_USEPROGRAM, R_POINTERS, R_ELEMENTS, R_ARRAYS
};

static REC recs[2], *rec;
static struct {
    const uint8_t* base;
    int stride, color, tex[4], client, sent, chunk;     /* chunk: where the vertices the pointers are at begin */
} rv;
static GLuint rec_name = 100000;    /* names the GL's own never reach: GL 1's need no glGenTextures */
static GLuint rec_vbo[2];
static void(GLCALL* rec_GenBuffers)(GLsizei, GLuint*);
static void(GLCALL* rec_BindBuffer)(GLenum, GLuint);
static void(GLCALL* rec_BufferData)(GLenum, ptrdiff_t, const void*, GLenum);

#define REC_SAVED(ret, name, args) static ret(GLCALL* real_##name) args;
GL_FUNCS(REC_SAVED)
static void(GLCALL* real_BindFramebuffer)(GLenum, GLuint);
static void(GLCALL* real_UseProgram)(GLuint);

static uint32_t* rec_put(int op, int n) {
    static uint32_t spare[64];
    uint32_t* p;
    if (rec->ncmd + n + 1 > rec->maxcmd) {
        int want = (rec->ncmd + n + 1) * 2 + 16384;
        uint32_t* q = realloc(rec->cmd, (size_t)want * 4);
        if (q == NULL) {
            rec->failed = 1;
            return n < 64 ? spare : NULL;
        }
        rec->cmd = q, rec->maxcmd = want;
    }
    p = &rec->cmd[rec->ncmd];
    rec->ncmd += n + 1;
    *p = (uint32_t)op;
    return p + 1;
}

static uint32_t rec_f(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

static float rep_f(uint32_t u) {
    float f;
    memcpy(&f, &u, 4);
    return f;
}

#define REC1(name, op, t) static void GLCALL rec_##name(t a) { rec_put(op, 1)[0] = (uint32_t)a; }
#define REC2(name, op, t, u) static void GLCALL rec_##name(t a, u b) { uint32_t* p = rec_put(op, 2); p[0] = (uint32_t)a, p[1] = (uint32_t)b; }
#define REC3(name, op) static void GLCALL rec_##name(GLenum a, GLenum b, GLint c) { uint32_t* p = rec_put(op, 3); p[0] = a, p[1] = b, p[2] = (uint32_t)c; }
REC1(Clear, R_CLEAR, GLbitfield)
REC1(Enable, R_ENABLE, GLenum)
REC1(Disable, R_DISABLE, GLenum)
REC1(DepthFunc, R_DEPTHFUNC, GLenum)
REC1(DepthMask, R_DEPTHMASK, GLboolean)
REC1(ShadeModel, R_SHADEMODEL, GLenum)
REC1(MatrixMode, R_MATRIXMODE, GLenum)
REC1(ActiveTexture, R_ACTIVE, GLenum)
REC1(EnableClientState, R_ENABLECS, GLenum)
REC1(DisableClientState, R_DISABLECS, GLenum)
REC1(UseProgram, R_USEPROGRAM, GLuint)
REC2(Hint, R_HINT, GLenum, GLenum)
REC2(BlendFunc, R_BLENDFUNC, GLenum, GLenum)
REC2(BindTexture, R_BINDTEX, GLenum, GLuint)
REC2(PixelStorei, R_PIXELSTORE, GLenum, GLint)
REC2(BindFramebuffer, R_BINDFB, GLenum, GLuint)
REC3(TexEnvi, R_TEXENVI)
REC3(TexParameteri, R_TEXPARAM)

static void GLCALL rec_LoadIdentity(void) {
    rec_put(R_LOADIDENTITY, 0);
}

static void GLCALL rec_ClientActiveTexture(GLenum u) {
    rv.client = (int)(u - GL_TEXTURE0);
    rec_put(R_CLIENTACTIVE, 1)[0] = u;
}

static void GLCALL rec_Viewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    uint32_t* p = rec_put(R_VIEWPORT, 4);
    p[0] = (uint32_t)x, p[1] = (uint32_t)y, p[2] = (uint32_t)w, p[3] = (uint32_t)h;
}

static void GLCALL rec_ClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    uint32_t* p = rec_put(R_CLEARCOLOR, 4);
    p[0] = rec_f(r), p[1] = rec_f(g), p[2] = rec_f(b), p[3] = rec_f(a);
}

static void GLCALL rec_ClearDepth(GLclampd d) {
    memcpy(rec_put(R_CLEARDEPTH, 2), &d, 8);
}

static void GLCALL rec_AlphaFunc(GLenum f, GLfloat ref) {
    uint32_t* p = rec_put(R_ALPHAFUNC, 2);
    p[0] = f, p[1] = rec_f(ref);
}

static void GLCALL rec_LoadMatrixf(const GLfloat* m) {
    memcpy(rec_put(R_LOADMATRIX, 16), m, 64);
}

static void GLCALL rec_TexEnvf(GLenum a, GLenum b, GLfloat c) {
    uint32_t* p = rec_put(R_TEXENVF, 3);
    p[0] = a, p[1] = b, p[2] = rec_f(c);
}

static void GLCALL rec_TexEnvfv(GLenum a, GLenum b, const GLfloat* c) {
    uint32_t* p = rec_put(R_TEXENVFV, 6);
    p[0] = a, p[1] = b;
    memcpy(&p[2], c, 16);
}

static void GLCALL rec_GenTextures(GLsizei n, GLuint* out) {
    while (n-- > 0) {
        *out++ = rec_name++;
    }
}

static void GLCALL rec_DeleteTextures(GLsizei n, const GLuint* name) {
    while (n-- > 0) {
        rec_put(R_DELTEX, 1)[0] = *name++;
    }
}

static int rec_texel_bytes(GLenum format, GLenum type) {
    return type != GL_UNSIGNED_BYTE ? 2 : format == GL_RGB ? 3 : format == GL_COLOR_INDEX ? 1 : 4;
}

/* the rows as rd_gl1 gives them: no padding (base_state's GL_UNPACK_ALIGNMENT 1) */
static void rec_texels(int op, const uint32_t* args, int nargs, GLsizei w, GLsizei h, GLenum format, GLenum type,
                       const void* data) {
    size_t size = data != NULL ? (size_t)w * h * rec_texel_bytes(format, type) : 0;
    int words = (int)((size + 3) / 4);
    uint32_t* p = rec_put(op, nargs + 1 + words);
    if (p != NULL) {
        memcpy(p, args, (size_t)nargs * 4);
        p[nargs] = rec->failed ? 0 : (uint32_t)words;
        if (size > 0 && !rec->failed) {
            memcpy(&p[nargs + 1], data, size);
        }
    }
}

static void GLCALL rec_TexImage2D(GLenum t, GLint k, GLint in, GLsizei w, GLsizei h, GLint border, GLenum format,
                                  GLenum type, const void* data) {
    uint32_t a[8] = { t, (uint32_t)k, (uint32_t)in, (uint32_t)w, (uint32_t)h, (uint32_t)border, format, type };
    rec_texels(R_TEXIMAGE, a, 8, w, h, format, type, data);
}

static void GLCALL rec_TexSubImage2D(GLenum t, GLint k, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format,
                                     GLenum type, const void* data) {
    uint32_t a[8] = { t, (uint32_t)k, (uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, format, type };
    rec_texels(R_TEXSUB, a, 8, w, h, format, type, data);
}

static void GLCALL rec_VertexPointer(GLint n, GLenum type, GLsizei stride, const void* p) {
    (void)n, (void)type;
    rv.base = p, rv.stride = stride, rv.sent = 0;
}

static void GLCALL rec_ColorPointer(GLint n, GLenum type, GLsizei stride, const void* p) {
    (void)n, (void)type, (void)stride;
    rv.color = (int)((const uint8_t*)p - rv.base), rv.sent = 0;
}

static void GLCALL rec_TexCoordPointer(GLint n, GLenum type, GLsizei stride, const void* p) {
    (void)n, (void)type, (void)stride;
    rv.tex[rv.client & 3] = (int)((const uint8_t*)p - rv.base), rv.sent = 0;
}

/* n vertices from first on copied; the first one's place after the pointers', -1 when there is no room */
static int rec_vertices(int first, int n) {
    int size = n * rv.stride, at;
    if (rec->nvtx + size > rec->maxvtx) {
        int want = (rec->nvtx + size) * 2 + 262144;
        uint8_t* q = realloc(rec->vtx, (size_t)want);
        if (q == NULL) {
            rec->failed = 1;
            return -1;
        }
        rec->vtx = q, rec->maxvtx = want;
    }
    if (!rv.sent || (rec->nvtx - rv.chunk) / rv.stride + n > 65535) {
        uint32_t* p = rec_put(R_POINTERS, 7);
        rv.chunk = rec->nvtx, rv.sent = 1;
        p[0] = (uint32_t)rv.chunk, p[1] = (uint32_t)rv.stride, p[2] = (uint32_t)rv.color, p[3] = (uint32_t)rv.tex[0];
        p[4] = (uint32_t)rv.tex[1], p[5] = (uint32_t)rv.tex[2], p[6] = (uint32_t)rv.client;
    }
    at = (rec->nvtx - rv.chunk) / rv.stride;
    memcpy(rec->vtx + rec->nvtx, rv.base + (size_t)first * rv.stride, (size_t)size);
    rec->nvtx += size;
    return at;
}

static void GLCALL rec_DrawArrays(GLenum mode, GLint first, GLsizei n) {
    int at = rec_vertices(first, n);
    if (at >= 0) {
        uint32_t* p = rec_put(R_ARRAYS, 3);
        p[0] = mode, p[1] = (uint32_t)at, p[2] = (uint32_t)n;
    }
}

static void GLCALL rec_DrawElements(GLenum mode, GLsizei n, GLenum type, const void* from) {
    const GLushort* ix_from = from;
    GLushort* to;
    int lo = 65535, hi = 0, i, at;
    (void)type;
    if (n <= 0) {
        return;
    }
    for (i = 0; i < n; i++) {
        lo = ix_from[i] < lo ? ix_from[i] : lo;
        hi = ix_from[i] > hi ? ix_from[i] : hi;
    }
    if (rec->nidx + n > rec->maxidx) {
        int want = (rec->nidx + n) * 2 + 32768;
        GLushort* q = realloc(rec->idx, (size_t)want * sizeof *q);
        if (q == NULL) {
            rec->failed = 1;
            return;
        }
        rec->idx = q, rec->maxidx = want;
    }
    at = rec_vertices(lo, hi - lo + 1);
    if (at < 0) {
        return;
    }
    to = &rec->idx[rec->nidx];
    for (i = 0; i < n; i++) {
        to[i] = (GLushort)(ix_from[i] - lo + at);
    }
    {
        uint32_t* p = rec_put(R_ELEMENTS, 3);
        p[0] = mode, p[1] = (uint32_t)n, p[2] = (uint32_t)rec->nidx;
    }
    rec->nidx += n;
}

static GLenum GLCALL rec_GetError(void) {
    return 0;
}

/* no frame makes these */
static void GLCALL rec_ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void* p) {
    (void)x, (void)y, (void)w, (void)h, (void)f, (void)t, (void)p;
    rec->failed = 1;
}

static void GLCALL rec_GetIntegerv(GLenum e, GLint* v) {
    (void)e, (void)v;
    rec->failed = 1;
}

static const unsigned char* GLCALL rec_GetString(GLenum e) {
    (void)e;
    return NULL;
}

int rd_gl1_can_record(void) {
    if (pinedra || ord_on || clut_on || fbo == 0) {
        return 0;
    }
    if (rec_GenBuffers == NULL) {
        rec_GenBuffers = (void(GLCALL*)(GLsizei, GLuint*))gl_proc("glGenBuffers");
        rec_BindBuffer = (void(GLCALL*)(GLenum, GLuint))gl_proc("glBindBuffer");
        rec_BufferData = (void(GLCALL*)(GLenum, ptrdiff_t, const void*, GLenum))gl_proc("glBufferData");
    }
    return rec_GenBuffers != NULL && rec_BindBuffer != NULL && rec_BufferData != NULL;
}

void rd_gl1_record(int k) {
    rec = &recs[k];
    rec->ncmd = rec->nvtx = rec->nidx = rec->failed = 0;
    memset(&rv, 0, sizeof rv);
#define REC_ON(ret, name, args) real_##name = gl##name, gl##name = rec_##name;
    GL_FUNCS(REC_ON)
    real_BindFramebuffer = glBindFramebuffer, glBindFramebuffer = rec_BindFramebuffer;
    real_UseProgram = glUseProgram;
    if (glUseProgram != NULL) {
        glUseProgram = rec_UseProgram;
    }
}

int rd_gl1_recorded(void) {
#define REC_OFF(ret, name, args) gl##name = real_##name;
    GL_FUNCS(REC_OFF)
    glBindFramebuffer = real_BindFramebuffer;
    glUseProgram = real_UseProgram;
    return !rec->failed;
}

#define BUF(at) ((const void*)(uintptr_t)(at))


/* on the thread whose the context is: only real_ calls, for the gl ones may be recording the next frame */
void rd_gl1_replay(int k) {
    const REC* r = &recs[k];
    const uint32_t *p = r->cmd, *e = p + r->ncmd;
    if (rec_vbo[0] == 0) {
        rec_GenBuffers(2, rec_vbo);
    }
    rec_BindBuffer(0x8892, rec_vbo[0]);     /* GL_ARRAY_BUFFER, GL_ELEMENT_ARRAY_BUFFER, GL_STREAM_DRAW */
    rec_BufferData(0x8892, r->nvtx, r->vtx, 0x88E0);
    rec_BindBuffer(0x8893, rec_vbo[1]);
    rec_BufferData(0x8893, (ptrdiff_t)r->nidx * (ptrdiff_t)sizeof *r->idx, r->idx, 0x88E0);
    while (p < e) {
        uint32_t op = *p++;
        switch (op) {
        case R_VIEWPORT: real_Viewport((GLint)p[0], (GLint)p[1], (GLsizei)p[2], (GLsizei)p[3]); p += 4; break;
        case R_CLEARCOLOR: real_ClearColor(rep_f(p[0]), rep_f(p[1]), rep_f(p[2]), rep_f(p[3])); p += 4; break;
        case R_CLEARDEPTH: {
            GLclampd d;
            memcpy(&d, p, 8);
            real_ClearDepth(d);
            p += 2;
            break;
        }
        case R_CLEAR: real_Clear(*p++); break;
        case R_ENABLE: real_Enable(*p++); break;
        case R_DISABLE: real_Disable(*p++); break;
        case R_HINT: real_Hint(p[0], p[1]); p += 2; break;
        case R_DEPTHFUNC: real_DepthFunc(*p++); break;
        case R_DEPTHMASK: real_DepthMask((GLboolean)*p++); break;
        case R_BLENDFUNC: real_BlendFunc(p[0], p[1]); p += 2; break;
        case R_ALPHAFUNC: real_AlphaFunc(p[0], rep_f(p[1])); p += 2; break;
        case R_SHADEMODEL: real_ShadeModel(*p++); break;
        case R_MATRIXMODE: real_MatrixMode(*p++); break;
        case R_LOADIDENTITY: real_LoadIdentity(); break;
        case R_LOADMATRIX: real_LoadMatrixf((const GLfloat*)p); p += 16; break;
        case R_TEXENVI: real_TexEnvi(p[0], p[1], (GLint)p[2]); p += 3; break;
        case R_TEXENVF: real_TexEnvf(p[0], p[1], rep_f(p[2])); p += 3; break;
        case R_TEXENVFV: real_TexEnvfv(p[0], p[1], (const GLfloat*)&p[2]); p += 6; break;
        case R_DELTEX: real_DeleteTextures(1, (const GLuint*)p); p++; break;
        case R_BINDTEX: real_BindTexture(p[0], p[1]); p += 2; break;
        case R_TEXIMAGE:
            real_TexImage2D(p[0], (GLint)p[1], (GLint)p[2], (GLsizei)p[3], (GLsizei)p[4], (GLint)p[5], p[6], p[7],
                            p[8] != 0 ? &p[9] : NULL);
            p += 9 + p[8];
            break;
        case R_TEXSUB:
            real_TexSubImage2D(p[0], (GLint)p[1], (GLint)p[2], (GLint)p[3], (GLsizei)p[4], (GLsizei)p[5], p[6], p[7], &p[9]);
            p += 9 + p[8];
            break;
        case R_TEXPARAM: real_TexParameteri(p[0], p[1], (GLint)p[2]); p += 3; break;
        case R_PIXELSTORE: real_PixelStorei(p[0], (GLint)p[1]); p += 2; break;
        case R_ACTIVE: real_ActiveTexture(*p++); break;
        case R_CLIENTACTIVE: real_ClientActiveTexture(*p++); break;
        case R_ENABLECS: real_EnableClientState(*p++); break;
        case R_DISABLECS: real_DisableClientState(*p++); break;
        case R_BINDFB: real_BindFramebuffer(p[0], p[1]); p += 2; break;
        case R_USEPROGRAM: real_UseProgram(*p++); break;
        case R_POINTERS: {
            int u;
            real_VertexPointer(4, GL_FLOAT, (GLsizei)p[1], BUF(p[0]));
            real_ColorPointer(4, GL_UNSIGNED_BYTE, (GLsizei)p[1], BUF(p[0] + p[2]));
            for (u = 0; u < units && u < 3; u++) {
                real_ClientActiveTexture(GL_TEXTURE0 + (GLenum)u);
                real_TexCoordPointer(2, GL_FLOAT, (GLsizei)p[1], BUF(p[0] + p[3 + u]));
            }
            real_ClientActiveTexture(GL_TEXTURE0 + p[6]);
            p += 7;
            break;
        }
        case R_ELEMENTS:
            real_DrawElements(p[0], (GLsizei)p[1], GL_UNSIGNED_SHORT, BUF(p[2] * sizeof(GLushort)));
            p += 3;
            break;
        case R_ARRAYS: real_DrawArrays(p[0], (GLint)p[1], (GLsizei)p[2]); p += 3; break;
        default: p = e; break;
        }
    }
    rec_BindBuffer(0x8892, 0);
    rec_BindBuffer(0x8893, 0);
}

/* before the context goes */
static void rec_quit(void) {
    rec_vbo[0] = rec_vbo[1] = 0;    /* they go with it */
    rec_GenBuffers = NULL;
}
