#include "plekc.h"
#include <assert.h>
#include <math.h>

typedef struct Resolution {
    Site at;
    const char *op, *from;
    Type *type;
    struct Resolution *next;
} Resolution;

typedef struct {
    Program *program;
    Variable *scope;
    Function *fn;
    bool predicate;
    Type *unit, *i32, *fp64;
    unsigned next_id, depth;
    Resolution *events, **tail;
} Checker;

static void record(Checker *c, Expr *e, const char *op, const char *from) {
    if (!c->tail) return;
    Resolution *r = NEW(Resolution);
    *r = (Resolution){e->token.at, op, from, e->type, NULL};
    *c->tail = r;
    c->tail = &r->next;
}

static void report_success(Checker *c) {
    if (p_json) {
        fputs("{\"ok\":true", stdout);
        if (p_level >= 2) fputs(",\"resolution\":[", stdout);
    }
    for (Resolution *r = c->events; r; r = r->next) {
        Type *t = r->type;
        const char *storage = t->storage.text ? t->storage.text : t->name.text;
        if (p_json) {
            if (r != c->events) putchar(',');
            fputs("{\"file\":", stdout);
            p_quote(stdout, r->at.file);
            printf(",\"line\":%u,\"column\":%u,\"op\":\"%s\",\"type\":\"%s\",\"storage\":\"%s\"",
                   r->at.line, r->at.column, r->op, t->name.text, storage);
            if (r->from) printf(",\"from\":\"%s\"", r->from);
            putchar('}');
        } else {
            printf("%s:%u:%u  %s  %s%s%s [%s]\n", r->at.file, r->at.line, r->at.column,
                   r->op, r->from ? r->from : "", r->from ? " -> " : "", t->name.text, storage);
        }
    }
    if (p_json) puts(p_level >= 2 ? "]}" : "}");
    else puts("OK");
}

static Type *primitive(Program *p, const char *name, TypeKind kind, int bits, bool sign) {
    Type *t = NEW(Type);
    t->name.text = name;
    t->kind = kind;
    t->bits = bits;
    t->sign = sign;
    t->next = p->types;
    p->types = t;
    return t;
}

static Type *lookup(Checker *c, const char *name) {
    for (Type *t = c->program->types; t; t = t->next)
        if (eq(t->name.text, name)) return t;
    return NULL;
}

static Type *resolve(Checker *c, Token token) {
    Type *t = lookup(c, token.text);
    if (t) return t;
    const char *fix = "Укажите тип с фиксированной разрядностью или объявите object @имя.";
    if (eq(token.text, "bool")) fix = "Добавьте #import from <st-bool> *";
    else if (eq(token.text, "str") || eq(token.text, "char")) fix = "Добавьте #import from <st-string> *";
    else if (eq(token.text, "@int") || eq(token.text, "@float") || eq(token.text, "@double"))
        fix = "Добавьте #import from <st-numeric> *";
    error(token.at, "E0101", "UNKNOWN_TYPE", format("Тип %s не объявлен.", token.text), fix);
}

static Type *builtin(Checker *c, Site at, const char *name) {
    return resolve(c, (Token){.at = at, .text = name});
}

static bool numeric(const Type *t) { return t->kind == INTEGER || t->kind == FLOAT; }

[[noreturn]] static void duplicate(Token name) {
    error(name.at, "E0103", "DUPLICATE_NAME", format("Имя %s уже занято.", name.text),
          "Уберите повторное объявление или выберите другое имя.");
}

[[noreturn]] static void mismatch(Site at, Type *expected, Type *received, Sources operands) {
    const char *fix = "Используйте значение ожидаемого типа.";
    if (numeric(expected) && numeric(received))
        fix = "Приведите операнды к одному типу явно или задайте прямое правило convert для объекта.";
    p_fail((Diagnostic){.at = at, .code = "E0102", .error = "TYPE_MISMATCH",
            .expected = expected->name.text, .received = received->name.text,
            .message = "Типы не совпадают.", .suggestion = fix, .sources = operands});
}

static Rule *conversion(Type *to, Type *from) {
    for (Rule *r = to->rules; r; r = r->next)
        if (eq(r->source.text, from->name.text)) return r;
    return NULL;
}

static bool convertible(Type *to, Type *from) {
    if (!numeric(to) || !numeric(from)) return false;
    return from->kind == INTEGER || (to->kind == FLOAT && to->bits >= from->bits);
}

static void define_types(Checker *c) {
    Program *p = c->program;
    Type *objects = p->types;
    c->unit = NEW(Type);
    c->unit->name.text = "void";
    for (int bits = 8; bits <= 128; bits *= 2) {
        Type *i = primitive(p, format("i%d", bits), INTEGER, bits, true);
        if (bits == 32) c->i32 = i;
        primitive(p, format("u%d", bits), INTEGER, bits, false);
    }
    primitive(p, "fp32", FLOAT, 32, true);
    c->fp64 = primitive(p, "fp64", FLOAT, 64, true);
    if (p->boolean) primitive(p, "bool", BOOL, 1, false);
    if (p->string) {
        primitive(p, "str", STR, 0, false);
        primitive(p, "char", CHAR, 32, false);
    }
    for (Type *t = objects; t; t = t->next) {
        for (Type *other = t->next; other; other = other->next)
            if (eq(t->name.text, other->name.text)) duplicate(t->name);
        Type *base = resolve(c, t->storage);
        if (!numeric(base))
            error(t->storage.at, "E0109", "INVALID_STORAGE", "Ожидается числовой тип хранения.",
                  "Укажите целое число фиксированной ширины, fp32 или fp64.");
        t->kind = base->kind;
        t->bits = base->bits;
        t->sign = base->sign;
    }
    for (Type *t = objects; t; t = t->next) {
        for (Rule *r = t->rules; r; r = r->next) {
            Type *from = resolve(c, r->source);
            if (from == t || r != conversion(t, from))
                error(r->source.at, "E0108", "AMBIGUOUS_RULE", "Правило преобразования повторяется.",
                      "Оставьте один прямой путь между двумя типами.");
            if (!convertible(t, from))
                error(r->source.at, "E0110", "INVALID_CONVERSION", "Такое преобразование не поддерживается.",
                      "Проверьте тип хранения объекта и тип источника.");
            if (!r->checked && t->kind == INTEGER &&
                (p_min(int_type(from)) < p_min(int_type(t)) || p_max(int_type(from)) > p_max(int_type(t))))
                error(r->source.at, "E0110", "INVALID_CONVERSION", "Диапазон источника шире диапазона объекта.",
                      "Замените implicit на checked.");
        }
    }
}

static Function *find_function(Checker *c, const char *name) {
    for (Function *f = c->program->functions; f; f = f->next)
        if (!f->owner && eq(f->name.text, name)) return f;
    return NULL;
}

static bool intrinsic(const char *s) {
    return eq(s, "checked_add") || eq(s, "wrapping_add") || eq(s, "saturating_add");
}

static int builtin_id(const char *s) {
    static const char *names[] = {
        [READ_BYTE] = "read_byte", [WRITE_BYTE] = "write_byte",
        [WRITE_ERROR_BYTE] = "write_error_byte", [EXIT_PROCESS] = "exit_process",
        [STR_LEN] = "str_len", [CODE_AT] = "code_at"
    };
    for (int i = 0; i <= CODE_AT; ++i) if (eq(s, names[i])) return i;
    return -1;
}

[[noreturn]] static void impure(Site at) {
    error(at, "E0120", "INVALID_CONTRACT", "Условие контракта должно быть чистым.",
          "Используйте параметры, литералы и встроенные операции без побочных эффектов.");
}

static void signatures(Checker *c, const char *file) {
    for (Function *f = c->program->functions; f; f = f->next) {
        const char *name = f->name.text;
        if (!f->owner && (find_function(c, name) != f || lookup(c, name) ||
                          intrinsic(name) || builtin_id(name) >= 0 || eq(name, "print"))) duplicate(f->name);
        f->id = ++c->next_id;
        f->result = f->returns.text ? resolve(c, f->returns) : c->unit;
        for (Variable *v = f->params; v; v = v->next) v->type = resolve(c, v->annotation);
        if (eq(name, "main")) {
            if (f->params || f->result != c->unit)
                error(f->name.at, "E0111", "INVALID_MAIN", "Неверная сигнатура точки входа.",
                      "Используйте fn main() без параметров и возвращаемого значения.");
            c->program->main = f;
        }
        if (f->owner) {
            Variable *a = f->params;
            if (!a || !a->next || a->next->next || a->type != f->owner ||
                a->next->type != f->owner || f->result != f->owner)
                error(f->name.at, "E0112", "INVALID_OPERATOR", "Неверная сигнатура operator +.",
                      "Оба операнда и результат должны иметь тип объекта.");
        }
    }
    if (!c->program->main)
        error((Site){file, 1, 1}, "E0111", "MISSING_MAIN", "Нет точки входа.", "Добавьте fn main() { }.");
}

static void bind(Checker *c, Variable *v) {
    for (Variable *i = c->scope; i; i = i->outer)
        if (eq(v->name.text, i->name.text)) duplicate(v->name);
    if (lookup(c, v->name.text) || find_function(c, v->name.text) ||
        eq(v->name.text, "print") || intrinsic(v->name.text) ||
        builtin_id(v->name.text) >= 0) duplicate(v->name);
    v->id = ++c->next_id;
    v->outer = c->scope;
    c->scope = v;
}

static Variable *variable(Checker *c, Token name) {
    for (Variable *v = c->scope; v; v = v->outer)
        if (eq(v->name.text, name.text)) return v;
    error(name.at, "E0104", "UNKNOWN_VARIABLE", format("Переменная %s не объявлена.", name.text),
          "Проверьте имя и область видимости объявления.");
}

static void check_expr(Checker *c, Expr *e, Type *hint);

static void check_cast(Checker *c, Expr *e, Type *to) {
    Type *from = e->left->type;
    if (from != to && (!convertible(to, from) || (to->storage.text && !conversion(to, from))))
        mismatch(e->token.at, to, from, sources(e->left, NULL));
    e->type = to;
    if (to->kind == INTEGER && e->left->known) {
        e->known = true;
        e->value = p_math(e->token.at, int_type(to), '=', P_CHECKED, e->left->value, 0,
                          sources(e->left, NULL));
    }
    record(c, e, "convert", from->name.text);
}

// Only a direct rule on the selected object may insert a conversion.
static void coerce(Checker *c, Expr *e, Type *target) {
    if (e->type == target) return;
    if (!conversion(target, e->type)) mismatch(e->token.at, target, e->type, sources(e, NULL));
    Expr *inner = NEW(Expr);
    *inner = *e;
    inner->next = NULL;
    *e = (Expr){.kind = CAST, .token = inner->token, .left = inner, .next = e->next};
    check_cast(c, e, target);
}

static void require(Checker *c, Expr *e, Type *expected) {
    check_expr(c, e, expected);
    if (expected) coerce(c, e, expected);
}

static void literal(Checker *c, Expr *e, Type *hint, bool negative) {
    Token t = e->token;
    switch (t.kind) {
    case NUMBER: {
        Type *type = hint && hint->kind == INTEGER ? hint : c->i32;
        Wide n = 0;
        for (const char *s = t.text; *s; ++s) {
            n = n * 10 + (*s - '0');
            if (n >= ((Wide)1 << 128) && s[1])
                error(t.at, "E0201", "INTEGER_OVERFLOW", "Литерал превышает 128 бит.",
                      "Уменьшите значение литерала.");
        }
        e->type = type;
        e->known = true;
        e->value = p_math(t.at, int_type(type), '=', P_CHECKED, negative ? -n : n, 0, (Sources){0});
        break;
    }
    case DECIMAL:
        e->type = hint && hint->kind == FLOAT ? hint : c->fp64;
        e->real = e->type->bits == 32 ? strtof(t.text, NULL) : strtod(t.text, NULL);
        if (!isfinite(e->real))
            error(t.at, "E0203", "FLOAT_OVERFLOW", "Литерал выходит за диапазон типа.",
                  "Уменьшите значение или выберите более широкий тип.");
        if (negative) e->real = -e->real;
        break;
    case STRING: e->type = builtin(c, t.at, "str"); break;
    case CHARACTER: e->type = builtin(c, t.at, "char"); break;
    case IDENT: e->type = builtin(c, t.at, "bool"); break;
    default: abort();
    }
}

static bool number_literal(const Expr *e) {
    if (e->kind == NEGATE) e = e->left;
    return e->kind == LITERAL && (e->token.kind == NUMBER || e->token.kind == DECIMAL);
}

static void arithmetic(Checker *c, Expr *e, Type *hint) {
    Expr *a = e->left, *b = e->right;
    bool compare = strchr("=!<>", *e->op) != NULL;
    if (compare) hint = NULL;
    Type *target = hint && hint->storage.text ? hint : NULL;
    // A literal obtains its width from a typed operand on either side.
    Expr *first = a, *second = b;
    if (number_literal(a) && !number_literal(b)) {
        first = b;
        second = a;
    }
    check_expr(c, first, hint);
    check_expr(c, second, target ? target : first->type);
    assert(a->type && b->type);
    if (!target && a->type != b->type) {
        Rule *to_a = conversion(a->type, b->type), *to_b = conversion(b->type, a->type);
        if (to_a && to_b)
            error(e->token.at, "E0108", "AMBIGUOUS_RULE", "Для операции подходят два типа.",
                  "Укажите целевой объект в аннотации или явно преобразуйте операнды.");
        if (!to_a && !to_b) mismatch(e->token.at, a->type, b->type, sources(a, b));
        target = to_a ? a->type : b->type;
    }
    if (target) {
        coerce(c, a, target);
        coerce(c, b, target);
    }
    Type *t = a->type;
    if (compare) {
        if (!numeric(t) && t->kind != CHAR &&
            !(t->kind == BOOL && (eq(e->op, "==") || eq(e->op, "!="))))
            error(e->token.at, "E0113", "INVALID_OPERATION", "Эти значения нельзя сравнить.", NULL);
        e->type = builtin(c, e->token.at, "bool");
    } else {
        if (!numeric(t) || (t->kind != INTEGER && (*e->op == '%' || intrinsic(e->token.text))))
            error(e->token.at, "E0113", "INVALID_OPERATION", "Операция недоступна для этого типа.",
                  "Проверьте типы операндов.");
        e->type = t;
        if (t->add && *e->op == '+' && !intrinsic(e->token.text)) {
            if (c->predicate) impure(e->token.at);
            e->fn = t->add;
            if (!c->fn)
                error(e->token.at, "E0117", "GLOBAL_CALL", "Оператор вызывает функцию при инициализации.",
                      "Перенесите вызов в main.");
            if (c->fn == e->fn)
                error(e->token.at, "E0114", "RECURSIVE_OPERATOR", "Оператор вызывает сам себя.",
                      "Используйте checked_add, wrapping_add или saturating_add.");
        } else if (t->kind == INTEGER) {
            if ((*e->op == '/' || *e->op == '%') && b->known && !b->value && !a->known)
                error(e->token.at, "E0202", "DIVISION_BY_ZERO", "Делитель равен нулю.",
                      "Проверьте делитель перед операцией.");
            if (a->known && b->known) {
                e->known = true;
                e->value = p_math(e->token.at, int_type(t), *e->op, e->mode, a->value,
                                  b->value, sources(a, b));
            }
        }
    }
    record(c, e, intrinsic(e->token.text) ? e->token.text : e->op, NULL);
}

[[noreturn]] static void arity(Token call) {
    error(call.at, "E0115", "ARGUMENT_COUNT", format("Неверное число аргументов %s.", call.text),
          "Сверьте вызов с сигнатурой функции.");
}

static void builtin_call(Checker *c, Expr *e, int id) {
    Token name = e->token;
    bool string = id == STR_LEN || id == CODE_AT;
    if (!(string ? c->program->string : c->program->io))
        error(name.at, "E0032", "MISSING_IMPORT", "Для функции нужен стандартный модуль.",
              string ? "Добавьте #import from <st-string> *" : "Добавьте #import from <st-io> *");
    if (!c->fn)
        error(name.at, "E0117", "GLOBAL_CALL", "Вызов функции в глобальном инициализаторе.",
              "Перенесите вызов в main.");
    Expr *arg = e->left;
    if (id != READ_BYTE) {
        if (!arg) arity(name);
        require(c, arg, string ? builtin(c, name.at, "str") : c->i32);
        arg = arg->next;
        if (id == CODE_AT) {
            if (!arg) arity(name);
            require(c, arg, c->i32);
            arg = arg->next;
        }
    }
    if (arg) arity(name);
    e->kind = BUILTIN;
    e->mode = id;
    e->type = string || id == READ_BYTE ? c->i32 : c->unit;
}

static void call(Checker *c, Expr *e, Type *hint) {
    Token name = e->token;
    Expr *arg = e->left;
    Type *type = lookup(c, name.text);
    if (c->predicate && !type && !intrinsic(name.text)) impure(name.at);
    if (type) {
        if (!arg || arg->next) arity(name);
        check_expr(c, arg, type);
        e->kind = CAST;
        check_cast(c, e, type);
    } else if (intrinsic(name.text)) {
        if (!arg || !arg->next || arg->next->next) arity(name);
        e->kind = BINARY;
        e->op = "+";
        e->mode = eq(name.text, "wrapping_add") ? P_WRAP :
                  eq(name.text, "saturating_add") ? P_SATURATE : P_CHECKED;
        e->right = arg->next;
        arg->next = NULL;
        arithmetic(c, e, hint);
    } else if (builtin_id(name.text) >= 0) {
        builtin_call(c, e, builtin_id(name.text));
    } else if (eq(name.text, "print")) {
        if (!c->program->io)
            error(name.at, "E0032", "MISSING_IMPORT", "Для print нужен модуль st-io.",
                  "Добавьте #import from <st-io> *");
        if (!arg || arg->next) arity(name);
        check_expr(c, arg, NULL);
        if (arg->type == c->unit)
            error(arg->token.at, "E0116", "VALUE_REQUIRED", "У аргумента нет значения.", NULL);
        e->kind = PRINT;
        e->type = c->unit;
    } else {
        Function *fn = find_function(c, name.text);
        if (!fn)
            error(name.at, "E0105", "UNKNOWN_FUNCTION", format("Функция %s не объявлена.", name.text),
                  "Проверьте имя функции или преобразования типа.");
        if (!c->fn)
            error(name.at, "E0117", "GLOBAL_CALL", "Вызов функции в глобальном инициализаторе.",
                  "Перенесите вызов в main.");
        Variable *v = fn->params;
        for (; arg && v; arg = arg->next, v = v->next) require(c, arg, v->type);
        if (arg || v) arity(name);
        e->fn = fn;
        e->type = fn->result;
        if (fn->pre) check_preconditions(fn, e->left, name.at);
        record(c, e, name.text, NULL);
    }
}

static void check_index(Checker *c, Variable *v, Token name, Expr *index) {
    if (index && !v->length)
        error(name.at, "E0121", "INVALID_BUFFER", "Индекс допустим только для буфера.", NULL);
    if (!index && v->length)
        error(name.at, "E0121", "INVALID_BUFFER", "Укажите индекс элемента буфера.", NULL);
    if (!index) return;
    require(c, index, c->i32);
    if (index->known) p_index(name.at, (int32_t)index->value, v->length);
}

static void check_expr(Checker *c, Expr *e, Type *hint) {
    if (++c->depth > 256)
        error(e->token.at, "E0011", "TOO_DEEP", "Слишком длинное выражение.",
              "Выделите часть выражения в отдельную переменную.");
    switch (e->kind) {
    case LITERAL: literal(c, e, hint, false); break;
    case NAME: case INDEX:
        e->var = variable(c, e->token);
        if (c->predicate && e->var->global) impure(e->token.at);
        check_index(c, e->var, e->token, e->left);
        e->type = e->var->type;
        e->known = e->var->known;
        e->value = e->var->value;
        break;
    case NEGATE:
        if (e->left->kind == LITERAL && number_literal(e->left)) {
            e->kind = LITERAL;
            e->token = e->left->token;
            e->left = NULL;
            literal(c, e, hint, true);
            break;
        }
        check_expr(c, e->left, hint);
        e->type = e->left->type;
        if (!numeric(e->type))
            error(e->token.at, "E0113", "INVALID_OPERATION", "Ожидается число после минуса.", NULL);
        if (e->left->known) {
            e->known = true;
            e->value = p_math(e->token.at, int_type(e->type), '-', P_CHECKED, 0, e->left->value,
                              sources(NULL, e->left));
        }
        break;
    case LOGICAL_NOT:
    case BINARY:
        if (e->kind == BINARY && !short_circuit(e)) {
            arithmetic(c, e, hint);
            break;
        }
        e->type = builtin(c, e->token.at, "bool");
        require(c, e->left, e->type);
        if (e->right) require(c, e->right, e->type);
        record(c, e, e->token.text, NULL);
        break;
    case CALL: call(c, e, hint); break;
    case BUILTIN: case PRINT: case CAST: abort(); // Introduced during type checking only
    }
    --c->depth;
}

static void set_value(Variable *v, Expr *e) {
    v->known = e->known && (!v->global || v->constant);
    v->value = e->value;
}

static void declaration(Checker *c, Variable *v) {
    Type *hint = v->annotation.text ? resolve(c, v->annotation) : NULL;
    if (v->length && (hint != c->i32 || v->init->kind != LITERAL ||
                      v->init->token.kind != NUMBER || !eq(v->init->token.text, "0")))
        error(v->name.at, "E0121", "INVALID_BUFFER", "Буфер требует тип i32 и нулевой инициализатор.",
              "Пример объявления буфера — var data: i32[1024] = 0");
    require(c, v->init, hint);
    if (v->init->type == c->unit)
        error(v->name.at, "E0116", "VALUE_REQUIRED", "Инициализатор не возвращает значение.",
              "Запишите выражение с результатом.");
    v->type = v->init->type;
    bind(c, v);
    set_value(v, v->init);
    record(c, v->init, v->name.text, NULL);
}

// Values from a single path cannot be propagated across a control-flow join.
static void forget_mutable(Checker *c) {
    for (Variable *v = c->scope; v; v = v->outer)
        if (!v->constant) v->known = false;
}

static bool check_block(Checker *c, Stmt *s) {
    Variable *outer = c->scope;
    bool returns = false;
    for (; s; s = s->next) {
        if (returns)
            error(s->token.at, "E0118", "UNREACHABLE", "Инструкция после безусловного возврата.",
                  "Удалите недостижимый код.");
        switch (s->kind) {
        case LET:
            declaration(c, s->var);
            break;
        case ASSIGN:
            s->var = variable(c, s->token);
            if (s->var->constant)
                error(s->token.at, "E0106", "CONST_ASSIGNMENT", "Запись в const запрещена.",
                      "Используйте новую переменную или снимите const в объявлении.");
            check_index(c, s->var, s->token, s->index);
            require(c, s->expr, s->var->type);
            if (!s->index) set_value(s->var, s->expr);
            break;
        case RETURN:
            if ((c->fn->result == c->unit) == (s->expr != NULL))
                error(s->token.at, "E0107", "INVALID_RETURN", "Возврат не соответствует сигнатуре.",
                      c->fn->result == c->unit ? "Уберите значение после return." : "Верните значение.");
            if (s->expr) require(c, s->expr, c->fn->result);
            if (c->fn->post) check_postconditions(c->fn, s->expr, s->token.at);
            returns = true;
            break;
        case EVAL:
            check_expr(c, s->expr, NULL);
            if (s->expr->type != c->unit)
                error(s->token.at, "E0119", "UNUSED_VALUE", "Результат выражения потерян.",
                      "Сохраните результат, верните его или передайте в print.");
            break;
        case IF: case WHILE: {
            if (s->kind == WHILE) forget_mutable(c);
            require(c, s->expr, builtin(c, s->token.at, "bool"));
            bool yes = check_block(c, s->body);
            forget_mutable(c);
            bool no = check_block(c, s->otherwise);
            forget_mutable(c);
            returns = yes && no;
            break;
        }
        }
    }
    c->scope = outer;
    return returns;
}

static void check_contracts(Checker *c, Function *f) {
    for (Contract *clause = f->pre; clause; clause = clause->next)
        require(c, clause->predicate, builtin(c, clause->at, "bool"));
    if (!f->post) return;

    for (Variable *v = f->params; v; v = v->next)
        if (eq(v->name.text, "result"))
            error(v->name.at, "E0120", "INVALID_CONTRACT",
                  "В ensures имя result обозначает результат функции.",
                  "Переименуйте параметр result.");
    // Only postconditions see this binding. The body keeps its own scope.
    f->returned = NEW(Variable);
    f->returned->name = (Token){.at = f->returns.at, .text = "result"};
    f->returned->type = f->result;
    f->returned->id = ++c->next_id;
    f->returned->outer = c->scope;
    c->scope = f->returned;
    for (Contract *clause = f->post; clause; clause = clause->next)
        require(c, clause->predicate, builtin(c, clause->at, "bool"));
}

void check(Program *program, const char *file, bool report) {
    Checker c = {.program = program};
    if (report && p_level >= 2) c.tail = &c.events;
    define_types(&c);
    signatures(&c, file);
    for (Variable *v = program->globals; v; v = v->next) declaration(&c, v);
    Variable *globals = c.scope;
    // Resolve every predicate before a body can call a later function.
    c.predicate = true;
    for (Function *f = program->functions; f; f = f->next) {
        c.fn = f;
        c.scope = globals;
        for (Variable *v = f->params; v; v = v->next) bind(&c, v);
        f->scope = c.scope;
        check_contracts(&c, f);
    }
    c.predicate = false;
    for (Function *f = program->functions; f; f = f->next) {
        c.fn = f;
        c.scope = f->scope;
        if (!check_block(&c, f->body) && f->result != c.unit)
            error(f->name.at, "E0107", "MISSING_RETURN", "Не все пути возвращают значение.",
                  "Добавьте return для каждого пути выполнения.");
    }
    program->symbols = c.next_id;
    if (report) report_success(&c);
}
