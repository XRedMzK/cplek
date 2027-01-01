// Shared by the compiler's constant evaluator and the generated program.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// 128 x 128 unsigned bits plus a sign. No intermediate can overflow here.
typedef signed _BitInt(257) Wide;

typedef struct {
    const char *file;
    unsigned line, column;
} Site;

typedef struct {
    const char *name, *type;
    Site declaration;
} Origin;

typedef struct {
    Origin operand[2];
} Sources;

typedef struct {
    const char *name;
    int bits;
    bool sign;
} IntType;

typedef struct {
    IntType type;
    char op;
    Wide a, b, result;
    bool zero;
} Arithmetic;

typedef struct {
    Site at;
    const char *code, *error, *message, *suggestion;
    const char *expected, *received;
    const char *function, *contract;
    Site call, return_site;
    const Arithmetic *math;
    Sources sources;
} Diagnostic;

#ifdef PLEKC_DRIVER
extern bool p_json;
extern unsigned p_level;
#else
#include <sys/resource.h>
static bool p_json;
static unsigned p_level = 1;
static unsigned p_depth;
static uintptr_t p_stack_floor;

static void p_stack_start(uintptr_t base) {
    struct rlimit limit;
    uintptr_t budget = 262144;
    if (!getrlimit(RLIMIT_STACK, &limit))
        budget = limit.rlim_cur > 16777216 ? 8388608 : limit.rlim_cur / 2;
    p_stack_floor = base > budget ? base - budget : 0;
}
#endif

static inline Wide p_min(IntType t) {
    return t.sign ? -((Wide)1 << (t.bits - 1)) : 0;
}

static inline Wide p_max(IntType t) {
    return ((Wide)1 << (t.bits - t.sign)) - 1;
}

// Requires space for 78 decimal digits, a sign and a terminator.
static inline char *p_decimal(char buf[80], Wide n) {
    char *end = buf + 79;
    *end = 0;
    bool negative = n < 0;
    if (negative) n = -n;
    do {
        *--end = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    if (negative) *--end = '-';
    return end;
}

static inline void p_quote(FILE *out, const char *s) {
    fputc('"', out);
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') fprintf(out, "\\%c", c);
        else if (c < 32) fprintf(out, "\\u%04x", c);
        else fputc(c, out);
    }
    fputc('"', out);
}

static inline void p_detail(const char *key, const char *value) {
    if (!value) return;
    if (p_json) {
        fprintf(stderr, ",\"%s\":", key);
        p_quote(stderr, value);
    } else {
        fprintf(stderr, "  %s: %s\n", key, value);
    }
}

static inline void p_sources(const Sources *sources) {
    bool first = true;
    for (unsigned i = 0; i < 2; ++i) {
        const Origin *o = &sources->operand[i];
        if (!o->name) continue;
        Site at = o->declaration;
        if (p_json) {
            fputs(first ? ",\"sources\":[" : ",", stderr);
            fprintf(stderr, "{\"operand\":%u,\"name\":\"%s\",\"type\":\"%s\",\"file\":",
                    i, o->name, o->type);
            p_quote(stderr, at.file);
            fprintf(stderr, ",\"line\":%u,\"column\":%u}", at.line, at.column);
        } else {
            fprintf(stderr, "  %s: %s (%s:%u:%u)\n", o->name, o->type, at.file, at.line, at.column);
        }
        first = false;
    }
    if (p_json && !first) fputc(']', stderr);
}

static inline void p_math_details(const Arithmetic *m) {
    char buf[5][80];
    const char *lo = p_decimal(buf[0], p_min(m->type));
    const char *hi = p_decimal(buf[1], p_max(m->type));
    const char *a = p_decimal(buf[2], m->a);
    const char *b = p_decimal(buf[3], m->b);
    const char *result = p_decimal(buf[4], m->result);
    Wide n = m->result < 0 ? ~m->result : m->result;
    int bits = m->type.sign || m->result < 0;
    while (n) {
        n >>= 1;
        ++bits;
    }
    if (!bits) bits = 1;
    p_detail("target", m->type.name);
    if (p_json) {
        fprintf(stderr, ",\"operator\":\"%c\",\"operands\":[%s", m->op, a);
        if (m->op != '=') fprintf(stderr, ",%s", b);
        fprintf(stderr, "],\"min\":%s,\"max\":%s,\"write_blocked\":true", lo, hi);
        if (!m->zero)
            fprintf(stderr, ",\"result\":%s,\"required_bits\":%d", result, bits);
    } else {
        if (m->op == '=') fprintf(stderr, "  value: %s\n", a);
        else fprintf(stderr, "  expression: %s %c %s\n", a, m->op, b);
        if (!m->zero) fprintf(stderr, "  result: %s (%d bits)\n", result, bits);
        fprintf(stderr, "  range: [%s, %s]\n  write_blocked: true\n", lo, hi);
    }
}

static inline void p_related(const char *key, Site at) {
    if (!at.file) return;
    if (p_json) {
        fprintf(stderr, ",\"%s\":{\"file\":", key);
        p_quote(stderr, at.file);
        fprintf(stderr, ",\"line\":%u,\"column\":%u}", at.line, at.column);
    } else {
        fprintf(stderr, "  %s: %s:%u:%u\n", key, at.file, at.line, at.column);
    }
}

[[noreturn]] static inline void p_fail(Diagnostic d) {
    if (p_json) {
        fprintf(stderr, "{\"code\":\"%s\",\"error\":\"%s\",\"file\":", d.code, d.error);
        p_quote(stderr, d.at.file);
        fprintf(stderr, ",\"line\":%u,\"column\":%u", d.at.line, d.at.column);
    } else {
        fprintf(stderr, "%s:%u:%u: %s %s\n", d.at.file, d.at.line, d.at.column, d.code, d.error);
    }
    if (p_level >= 1) {
        p_detail("message", d.message);
        p_detail("expected", d.expected);
        p_detail("received", d.received);
        p_detail("function", d.function);
        p_detail("contract", d.contract);
        p_detail("suggestion", d.suggestion);
    }
    if (p_level >= 2) {
        p_related("call", d.call);
        p_related("return_site", d.return_site);
        p_sources(&d.sources);
        if (d.math) p_math_details(d.math);
    }
    if (p_json) fputs("}\n", stderr);
    exit(1);
}

[[noreturn]] static inline void p_precondition(Site at, const char *fn, const char *text, Site call) {
    p_fail((Diagnostic){.at = at, .code = "E0401", .error = "PRECONDITION_FAILED",
        .message = "Нарушено предусловие функции.", .function = fn, .contract = text,
        .suggestion = "Проверьте аргументы вызова и условие requires.", .call = call});
}

[[noreturn]] static inline void p_postcondition(Site at, const char *fn, const char *text, Site returned_at) {
    p_fail((Diagnostic){.at = at, .code = "E0402", .error = "POSTCONDITION_FAILED",
        .message = "Нарушено постусловие функции.", .function = fn, .contract = text,
        .suggestion = "Проверьте возвращаемое значение и условие ensures.", .return_site = returned_at});
}

enum { P_CHECKED, P_WRAP, P_SATURATE };

#ifndef PLEKC_DRIVER
[[noreturn, gnu::noinline, gnu::cold]]
static void p_stack_failure(Site at, bool depth) {
    p_fail((Diagnostic){.at = at, .code = depth ? "E0205" : "E0206",
        .error = depth ? "CALL_DEPTH_EXCEEDED" : "STACK_LIMIT_EXCEEDED",
        .message = depth ? "Call depth exceeds 4096 active functions." : "The function exceeded the stack budget.",
        .suggestion = depth ? "Check the stopping condition or use a loop." : "Reduce local storage or use a loop."});
}
#endif

// Keep decimal buffers and diagnostic payloads out of every live call frame.
[[noreturn, gnu::noinline, gnu::cold]]
static void p_math_failure(Site at, IntType type, char op, Wide a, Wide b, Wide r, bool zero, Sources sources) {
    Arithmetic detail = {type, op, a, b, r, zero};
    char message[256], buf[80];
    if (zero)
        snprintf(message, sizeof message, "Делитель равен нулю.");
    else
        snprintf(message, sizeof message, "Значение %s вне диапазона %.80s.", p_decimal(buf, r), type.name);
    const char *fix = "Выберите тип с подходящим диапазоном и явно преобразуйте операнды до операции.";
    if (zero) fix = "Проверьте делитель перед операцией.";
    else if (!type.sign && r < 0) fix = "Для отрицательного результата используйте знаковый тип.";
    else if (op == '+') fix = "Расширьте операнды до сложения или выберите wrapping_add либо saturating_add.";
    p_fail((Diagnostic){.at = at, .code = zero ? "E0202" : "E0201",
        .error = zero ? "DIVISION_BY_ZERO" : "INTEGER_OVERFLOW",
        .message = message, .suggestion = fix, .math = &detail, .sources = sources});
}

static inline Wide p_math(Site at, IntType type, char op, int mode, Wide a, Wide b, Sources sources) {
    Wide r = a;
    bool zero = (op == '/' || op == '%') && !b;
    if (!zero) {
        switch (op) {
        case '+': r = a + b; break;
        case '-': r = a - b; break;
        case '*': r = a * b; break;
        case '/': r = a / b; break;
        case '%': r = a % b; break;
        case '=': break; // Range check on a literal or conversion
        default: abort();
        }
        Wide lo = p_min(type), hi = p_max(type);
        if (r >= lo && r <= hi) return r;
        if (mode == P_SATURATE) return r < lo ? lo : hi;
        if (mode == P_WRAP) {
            Wide range = (Wide)1 << type.bits;
            return r < lo ? r + range : r - range;
        }
    }

    p_math_failure(at, type, op, a, b, r, zero, sources);
}

typedef struct {
    const uint32_t *chars;
    size_t length;
} PString;

static inline size_t p_index(Site at, int32_t index, size_t length) {
    if (index >= 0 && (size_t)index < length) return (size_t)index;
    char message[160];
    snprintf(message, sizeof message, "Индекс %d вне диапазона при длине %zu.", index, length);
    p_fail((Diagnostic){.at = at, .code = "E0204", .error = "INDEX_OUT_OF_BOUNDS",
        .message = message, .suggestion = "Проверьте, что 0 <= индекс < длина."});
}

static inline int32_t p_read_byte(Site at) {
    int byte = getchar();
    if (byte != EOF) return byte;
    if (feof(stdin)) return -1;
    p_fail((Diagnostic){.at = at, .code = "E0304", .error = "STREAM_IO",
        .message = "Не удалось прочитать байт."});
}

static inline unsigned p_byte(Site at, int32_t value) {
    return (unsigned)p_math(at, (IntType){"u8", 8, false}, '=', P_CHECKED, value, 0, (Sources){0});
}

static inline void p_write_byte(Site at, FILE *out, int32_t value) {
    if (fputc((int)p_byte(at, value), out) == EOF || fflush(out))
        p_fail((Diagnostic){.at = at, .code = "E0304", .error = "STREAM_IO",
            .message = "Не удалось записать байт."});
}

static inline int32_t p_code_at(Site at, PString s, int32_t index) {
    return (int32_t)s.chars[p_index(at, index, s.length)];
}

static inline void p_print_char(uint32_t c) {
    if (c < 0x80) {
        putchar((int)c);
        return;
    }
    if (c < 0x800) putchar(0xc0 | (int)(c >> 6));
    else {
        if (c < 0x10000) putchar(0xe0 | (int)(c >> 12));
        else {
            putchar(0xf0 | (int)(c >> 18));
            putchar(0x80 | (int)((c >> 12) & 63));
        }
        putchar(0x80 | (int)((c >> 6) & 63));
    }
    putchar(0x80 | (int)(c & 63));
}

static inline void p_print_str(PString s) {
    for (size_t i = 0; i < s.length; ++i) p_print_char(s.chars[i]);
    putchar('\n');
}

static inline void p_print_int(Wide value) {
    char buf[80];
    puts(p_decimal(buf, value));
}

static inline void p_print_float(double x, int bits) {
    char text[64];
    int digits = bits == 32 ? 7 : 15;
    for (;;) {
        snprintf(text, sizeof text, "%.*g", digits, x);
        if (digits >= 17 || (bits == 32 ? strtof(text, NULL) : strtod(text, NULL)) == x)
            break;
        ++digits;
    }
    puts(text);
}
