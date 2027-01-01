// Direct Linux x86-64 backend for the bootstrap subset. Code and string data
// live in one RX segment. The second segment is zero-filled, writable storage.
#include "plekc.h"

enum { BASE = 0x400000, DATA = 0x10000000, HEADER = 64 + 2 * 56, LIMIT = 1 << 20 };
enum { OVERFLOW, DIV_ZERO, BOUNDS, STREAM, DEPTH, STACK, TRAPS };
enum { JO = 0x80, JAE = 0x83, JE = 0x84, JNE = 0x85, JS = 0x88 };

typedef struct Call {
    unsigned at, id;
    struct Call *next;
} Call;

typedef struct {
    uint8_t *image;
    unsigned pc, frame, print, trap[TRAPS];
    int *offset; // Symbol ID -> global address, frame offset or function PC
    Call *calls;
    Site site;
} Native;

[[noreturn]] static void unsupported(Site at, const char *reason) {
    error(at, "E0305", "UNSUPPORTED_NATIVE", reason,
          "Проверьте ограничения нативного подмножества или выберите --backend=c.");
}

static void type(Type *t, Site at) {
    if (t->kind != UNIT && t->kind != BOOL && t->kind != STR && !eq(t->name.text, "i32"))
        unsupported(at, "Нативная сборка поддерживает i32, bool и str.");
}

static void bytes(Native *g, const uint8_t *data, size_t n) {
    if (n > LIMIT - g->pc) unsupported(g->site, "Размер ELF превысил 1 МиБ.");
    memcpy(g->image + g->pc, data, n);
    g->pc += (unsigned)n;
}

#define OP(...) bytes(g, (uint8_t[]){__VA_ARGS__}, sizeof((uint8_t[]){__VA_ARGS__}))

static void patch(Native *g, unsigned at, uint32_t n) {
    for (unsigned i = 0; i < 4; ++i) g->image[at + i] = (uint8_t)(n >> (8 * i));
}

static unsigned word(Native *g, uint32_t n) {
    unsigned at = g->pc;
    OP(0, 0, 0, 0);
    patch(g, at, n);
    return at;
}

static void relative(Native *g, unsigned at, unsigned target) {
    patch(g, at, target - at - 4);
}

static void header(Native *g, unsigned globals) {
    // ELF64, little-endian, ET_EXEC, EM_X86_64. Upper halves of 64-bit
    // fields are zero, as are the unused section table fields.
    patch(g, 0, 0x464c457f);
    patch(g, 4, 0x010102);
    patch(g, 16, 2 | (62 << 16));
    patch(g, 20, 1);
    patch(g, 24, BASE + HEADER);
    patch(g, 32, 64);
    patch(g, 52, 64 | (56 << 16));
    patch(g, 56, 2);
    for (unsigned i = 0; i < 2; ++i) {
        unsigned at = 64 + i * 56;
        patch(g, at, 1); // PT_LOAD
        patch(g, at + 4, i ? 6 : 5);
        patch(g, at + 16, i ? DATA : BASE);
        patch(g, at + 24, i ? DATA : BASE);
        patch(g, at + 32, i ? 0 : g->pc);
        patch(g, at + 40, i ? globals + 4096 : g->pc);
        patch(g, at + 48, 4096);
    }
}

static void constant(Native *g, int value) {
    OP(0xb8); word(g, value); // mov eax, imm32
}

static void terminate(Native *g) {
    constant(g, 60);
    OP(0x0f, 0x05); // exit(edi)
}

static unsigned trap(Native *g, const char *message) {
    unsigned start = g->pc;
    bytes(g, (const uint8_t *)message, strlen(message));
    unsigned entry = g->pc;
    constant(g, 1);
    OP(0xbf); word(g, 2); // stderr
    OP(0xbe); word(g, BASE + start);
    OP(0xba); word(g, (unsigned)strlen(message));
    OP(0x0f, 0x05, 0xbf); word(g, 1);
    terminate(g);
    return entry;
}

static const char *codes[] = {"E0201", "E0202", "E0204", "E0304", "E0205", "E0206"};
static const char *errors[] = {"INTEGER_OVERFLOW", "DIVISION_BY_ZERO", "INDEX_OUT_OF_BOUNDS", "STREAM_IO",
                               "CALL_DEPTH_EXCEEDED", "STACK_LIMIT_EXCEEDED"};

static void guard(Native *g, int condition, int failure) {
    if (!p_json && (failure == DEPTH || failure == STACK)) {
        OP(0x0f, condition ^ 1);
        unsigned skip = word(g, 0);
        const char *msg = format("%s %s at line %u, column %u\n", codes[failure], errors[failure],
                                 g->site.line, g->site.column);
        OP(0xe9); word(g, (unsigned)strlen(msg));
        trap(g, msg);
        relative(g, skip, g->pc);
        return;
    }
    if (!p_json) {
        OP(0x0f, condition);
        word(g, g->trap[failure] - g->pc - 4);
        return;
    }
    // A JSON build records a D0 source location at each failing instruction.
    OP(0x0f, condition ^ 1);
    unsigned skip = word(g, 0);
    char *message = NULL;
    size_t size;
    FILE *stream = open_memstream(&message, &size);
    if (!stream) unsupported(g->site, "Недостаточно памяти для диагностики.");
    fprintf(stream, "{\"code\":\"%s\",\"error\":\"%s\",\"file\":", codes[failure], errors[failure]);
    p_quote(stream, g->site.file);
    fprintf(stream, ",\"line\":%u,\"column\":%u}\n", g->site.line, g->site.column);
    if (fclose(stream)) unsupported(g->site, "Ошибка создания диагностики.");
    if (size + 39 > LIMIT - g->pc) {
        free(message);
        unsupported(g->site, "Размер ELF превысил 1 МиБ.");
    }
    OP(0xe9); word(g, (unsigned)size);
    trap(g, message);
    free(message);
    relative(g, skip, g->pc);
}

// A small shared routine formats the signed value in eax backwards on the
// stack. Unsigned division also covers the magnitude of INT32_MIN.
static void print_integer(Native *g) {
    g->print = g->pc;
    OP(0x48, 0x83, 0xec, 0x10);             // sub rsp,16
    OP(0x48, 0x8d, 0x74, 0x24, 0x0f);       // lea rsi,[rsp+15]
    OP(0xc6, 0x06, 10);                     // newline
    OP(0x41, 0x89, 0xc0);                   // save sign in r8d
    OP(0x85, 0xc0, 0x79, 2, 0xf7, 0xd8);    // if negative, negate
    OP(0xb9); word(g, 10);
    unsigned loop = g->pc;
    OP(0x31, 0xd2, 0xf7, 0xf1);             // edx:eax / ecx
    OP(0x80, 0xc2, '0', 0x48, 0xff, 0xce, 0x88, 0x16);
    OP(0x85, 0xc0, 0x0f, JNE); word(g, loop - g->pc - 4);
    OP(0x45, 0x85, 0xc0, 0x79, 6);
    OP(0x48, 0xff, 0xce, 0xc6, 0x06, '-');
    OP(0x48, 0x8d, 0x54, 0x24, 0x10, 0x48, 0x29, 0xf2); // length
    constant(g, 1);
    OP(0x89, 0xc7, 0x0f, 0x05, 0x39, 0xd0); // write(1,rsi,rdx)
    guard(g, JNE, STREAM);
    OP(0x48, 0x83, 0xc4, 0x10, 0xc3);
}

static void limit(Native *g, unsigned length, int failure) {
    OP(0x3d); word(g, length);
    guard(g, JAE, failure); // Unsigned comparison includes negative indices.
}

static void stream_op(Native *g, int op) {
    if (op == READ_BYTE) {
        OP(0x6a, 0, 0x31, 0xc0, 0x31, 0xff); // push 0, read from stdin
    } else {
        limit(g, 256, OVERFLOW);
        if (op == EXIT_PROCESS) {
            OP(0x89, 0xc7);
            terminate(g);
            return;
        }
        OP(0x50); // push byte in eax
        constant(g, 1);
        OP(0xbf); word(g, op == WRITE_BYTE ? 1 : 2);
    }
    OP(0x48, 0x89, 0xe6, 0xba); word(g, 1); // rsi = rsp, edx = 1
    OP(0x0f, 0x05, 0x59); // syscall, pop rcx
    if (op == READ_BYTE) {
        OP(0x85, 0xc0);
        guard(g, JS, STREAM);
        OP(0x75, 5); constant(g, -1); // EOF
        OP(0x0f, 0x45, 0xc1); // cmovne eax,ecx
    } else {
        OP(0x83, 0xf8, 1);
        guard(g, JNE, STREAM);
    }
}

static void binary(Native *g, const char *op) {
    // Right operand in ecx, left operand in eax.
    OP(0x89, 0xc1, 0x58);
    if (eq(op, "+")) { OP(0x01, 0xc8); }
    else if (eq(op, "-")) { OP(0x29, 0xc8); }
    else if (eq(op, "*")) { OP(0x0f, 0xaf, 0xc1); }
    else if (*op == '/' || *op == '%') {
        OP(0x85, 0xc9);
        guard(g, JE, DIV_ZERO);
        // Divide in 64 bits so MIN % -1 is zero and MIN / -1 can be checked.
        OP(0x48, 0x98, 0x48, 0x63, 0xc9, 0x48, 0x99, 0x48, 0xf7, 0xf9);
        if (*op == '%') { OP(0x89, 0xd0); }
        else {
            OP(0x48, 0x63, 0xc8, 0x48, 0x39, 0xc1);
            guard(g, JNE, OVERFLOW);
        }
        return;
    } else {
        unsigned cmp = eq(op, "==") ? 0x94 : eq(op, "!=") ? 0x95 :
                       eq(op, "<") ? 0x9c : eq(op, ">=") ? 0x9d : eq(op, "<=") ? 0x9e : 0x9f;
        OP(0x39, 0xc8, 0x0f, cmp, 0xc0, 0x0f, 0xb6, 0xc0);
        return;
    }
    guard(g, JO, OVERFLOW);
}

static void call(Native *g, Function *f) {
    OP(0xe8);
    Call *fix = NEW(Call);
    *fix = (Call){word(g, 0), f->id, g->calls};
    g->calls = fix;
}

static void access_var(Native *g, Variable *v, bool store) {
    OP(store ? 0x89 : 0x8b);
    if (v->length) { OP(0x04, store ? 0x8d : 0x85); } // [rcx*4+base] or [rax*4+base]
    else if (v->global) { OP(0x04, 0x25); }
    else { OP(0x85); } // [rbp+disp32]
    word(g, g->offset[v->id]);
}

static void expression(Native *g, Expr *e) {
    Site at = e->token.at;
    g->site = at;
    type(e->type, at);
    switch (e->kind) {
    case LITERAL:
        if (e->type->kind == STR) {
            constant(g, BASE + g->pc + 10);
            OP(0xe9); word(g, 4 + 4 * (unsigned)e->token.length);
            word(g, (unsigned)e->token.length);
            for (size_t i = 0; i < e->token.length; ++i) word(g, e->token.chars[i]);
        } else if (e->type->kind == BOOL) constant(g, eq(e->token.text, "true"));
        else constant(g, (int)e->value);
        break;
    case INDEX:
        expression(g, e->left);
        g->site = at;
        limit(g, e->var->length, BOUNDS);
        access_var(g, e->var, false);
        break;
    case NAME: access_var(g, e->var, false); break;
    case LOGICAL_NOT:
        expression(g, e->left);
        OP(0x83, 0xf0, 0x01);
        break;
    case NEGATE:
        expression(g, e->left);
        g->site = at;
        OP(0xf7, 0xd8);
        guard(g, JO, OVERFLOW);
        break;
    case BINARY:
        if (e->mode != P_CHECKED || e->fn)
            unsupported(at, "Поддерживается только проверяемая арифметика i32.");
        expression(g, e->left);
        if (short_circuit(e)) {
            OP(0x85, 0xc0, 0x0f, eq(e->op, "||") ? JNE : JE);
            unsigned skip = word(g, 0);
            expression(g, e->right);
            relative(g, skip, g->pc);
            break;
        }
        OP(0x50);
        expression(g, e->right);
        g->site = at;
        binary(g, e->op);
        break;
    case CAST:
        expression(g, e->left); // Only i32 -> i32 can pass both type checks.
        break;
    case PRINT:
        if (e->left->type->kind != INTEGER) unsupported(at, "Нативный print принимает i32.");
        expression(g, e->left);
        OP(0xe8); word(g, g->print - g->pc - 4);
        break;
    case BUILTIN:
        if (e->left) expression(g, e->left);
        if (e->mode == CODE_AT) {
            OP(0x50);
            expression(g, e->left->next);
            g->site = at;
            OP(0x59, 0x3b, 0x01); // cmp eax,[rcx]
            guard(g, JAE, BOUNDS);
            OP(0x8b, 0x44, 0x81, 4); // mov eax,[rcx+rax*4+4]
        } else if (e->mode == STR_LEN) { OP(0x8b, 0x00); }
        else {
            g->site = at;
            stream_op(g, e->mode);
        }
        break;
    case CALL: {
        unsigned size = 0;
        for (Expr *a = e->left; a; a = a->next) {
            expression(g, a);
            OP(0x50);
            size += 8;
        }
        call(g, e->fn);
        if (size) { OP(0x48, 0x81, 0xc4); word(g, size); }
        break;
    }
    }
}

static void block(Native *g, Stmt *s) {
    for (; s; s = s->next) {
        switch (s->kind) {
        case LET:
            g->frame += 8;
            g->offset[s->var->id] = -(int)g->frame;
            expression(g, s->var->init);
            access_var(g, s->var, true);
            break;
        case ASSIGN:
            if (s->index) {
                expression(g, s->index);
                g->site = s->token.at;
                limit(g, s->var->length, BOUNDS);
                OP(0x50);
            }
            expression(g, s->expr);
            if (s->index) { OP(0x59); }
            access_var(g, s->var, true);
            break;
        case RETURN:
            if (s->expr) expression(g, s->expr);
            OP(0x41, 0xff, 0xc7, 0xc9, 0xc3); // restore call budget, leave, ret
            break;
        case EVAL: expression(g, s->expr); break;
        case IF: case WHILE: {
            unsigned start = g->pc;
            expression(g, s->expr);
            OP(0x85, 0xc0, 0x0f, JE);
            unsigned no = word(g, 0);
            block(g, s->body);
            if (s->kind == WHILE) {
                OP(0xe9); word(g, start - g->pc - 4);
            } else if (s->otherwise) {
                OP(0xe9);
                unsigned end = word(g, 0);
                relative(g, no, g->pc);
                block(g, s->otherwise);
                no = end;
            }
            relative(g, no, g->pc);
            break;
        }
        }
    }
}

void emit_native(FILE *out, Program *p) {
    Native state = {.image = allocate(LIMIT), .pc = HEADER, .site = p->main->name.at,
                    .offset = allocate((p->symbols + 1) * sizeof(int))};
    Native *g = &state;
    unsigned globals = 0;
    for (Variable *v = p->globals; v; v = v->next) {
        type(v->type, v->name.at);
        unsigned size = v->length ? v->length * 4 : 4;
        if (size > DATA - globals) unsupported(v->name.at, "Для глобальных данных доступно 256 МиБ.");
        g->offset[v->id] = DATA + globals;
        globals += size;
    }
    OP(0xe9);
    unsigned entry = word(g, 0);
    if (!p_json) {
        for (int i = 0; i < DEPTH; ++i) {
            g->trap[i] = trap(g, format("%s\n", codes[i]));
        }
    }
    print_integer(g);
    relative(g, entry, g->pc);
    // Keep r15d for call depth and r14 for the lowest allowed stack address.
    OP(0x41, 0xbf); word(g, 4096);
    OP(0x41, 0xbe); word(g, 262144); // fallback budget
    OP(0x48, 0x83, 0xec, 0x10, 0xbf); word(g, 3);
    OP(0x48, 0x89, 0xe6);
    constant(g, 97); // getrlimit(RLIMIT_STACK, rsp)
    OP(0x0f, 0x05, 0x85, 0xc0, 0x0f, JNE);
    unsigned fallback = word(g, 0);
    OP(0x4c, 0x8b, 0x34, 0x24, 0x49, 0x81, 0xfe); word(g, 16777216);
    OP(0x76, 6, 0x41, 0xbe); word(g, 16777216);
    OP(0x49, 0xd1, 0xee); // half the soft limit, up to 8 MiB
    relative(g, fallback, g->pc);
    OP(0x48, 0x83, 0xc4, 0x10, 0x49, 0xf7, 0xde, 0x49, 0x01, 0xe6);
    for (Variable *v = p->globals; v; v = v->next) {
        if (v->length) continue;
        expression(g, v->init);
        access_var(g, v, true);
    }
    call(g, p->main);
    OP(0x31, 0xff);
    terminate(g);
    for (Function *f = p->functions; f; f = f->next) {
        g->site = f->name.at;
        if (f->pre || f->post || f->owner)
            unsupported(g->site, "Контракты и пользовательские операторы пока требуют --backend=c.");
        type(f->result, g->site);
        g->offset[f->id] = (int)g->pc;
        int offset = 8;
        for (Variable *v = f->params; v; v = v->next) offset += 8;
        for (Variable *v = f->params; v; v = v->next) {
            type(v->type, v->name.at);
            g->offset[v->id] = offset;
            offset -= 8;
        }
        OP(0x41, 0xff, 0xcf); // dec r15d before reserving any locals
        guard(g, JS, DEPTH);
        OP(0x55, 0x48, 0x89, 0xe5, 0x48, 0x81, 0xec); // frame pointer, reserve locals
        g->frame = 0;
        unsigned frame = word(g, 0);
        OP(0x4c, 0x39, 0xf4); // cmp rsp,r14 before the first local store
        guard(g, 0x82, STACK);
        block(g, f->body);
        patch(g, frame, g->frame);
        OP(0x41, 0xff, 0xc7, 0xc9, 0xc3);
    }
    for (Call *c = g->calls; c; c = c->next) relative(g, c->at, g->offset[c->id]);
    header(g, globals);
    fwrite(g->image, 1, g->pc, out);
}
