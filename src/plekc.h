#pragma once
#define PLEKC_DRIVER
#include "runtime.h"
#include <string.h>

#define NEW(T) ((T *)allocate(sizeof(T)))

void *allocate(size_t size);
void release_all(void);
char *slice(const char *s, size_t size);
char *format(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
char *read_source(const char *path, Site at);
[[noreturn]] void error(Site at, const char *code, const char *name,
                        const char *message, const char *suggestion);

static inline bool eq(const char *a, const char *b) { return !strcmp(a, b); }

typedef enum { END, IDENT, OBJECT_ID, NUMBER, DECIMAL, STRING, CHARACTER, SYMBOL } TokenKind;
typedef struct {
    TokenKind kind;
    Site at;
    const char *text, *start;
    uint32_t *chars;
    size_t length;
} Token;

typedef struct {
    const char *cursor;
    Site at;
} Lexer;

Token lex(Lexer *lexer);

typedef struct Type Type;
typedef struct Rule Rule;
typedef struct Variable Variable;
typedef struct Expr Expr;
typedef struct Stmt Stmt;
typedef struct Function Function;
typedef struct Package Package;
typedef struct Contract Contract;

struct Rule {
    Token source;
    bool checked;
    Rule *next;
};

typedef enum { UNIT, INTEGER, FLOAT, BOOL, CHAR, STR } TypeKind;
struct Type {
    Token name, storage;
    TypeKind kind;
    int bits;
    bool sign;
    Rule *rules;
    Function *add;
    Type *next;
};

struct Variable {
    Token name, annotation;
    Type *type;
    Expr *init;
    bool constant, global, known;
    Wide value;
    unsigned id, length;
    Variable *next, *outer;
};

typedef enum { READ_BYTE, WRITE_BYTE, WRITE_ERROR_BYTE, EXIT_PROCESS, STR_LEN, CODE_AT } Builtin;
typedef enum { LITERAL, NAME, NEGATE, LOGICAL_NOT, BINARY, CALL, CAST, PRINT, INDEX, BUILTIN } ExprKind;
struct Expr {
    ExprKind kind;
    Token token;
    Expr *left, *right, *next;
    const char *op;
    int mode;
    Type *type;
    Variable *var;
    Function *fn;
    bool known;
    Wide value;
    double real;
    unsigned id;
};

static inline bool short_circuit(const Expr *e) {
    return e->kind == BINARY && (eq(e->op, "&&") || eq(e->op, "||"));
}

typedef enum { LET, ASSIGN, RETURN, EVAL, IF, WHILE } StmtKind;
struct Stmt {
    StmtKind kind;
    Token token;
    Expr *expr, *index;
    Variable *var;
    Stmt *body, *otherwise, *next;
};

struct Contract {
    Site at;
    const char *text;
    Expr *predicate;
    Contract *next;
};

struct Function {
    Token name, returns;
    Variable *params, *scope, *returned;
    Contract *pre, *post;
    Type *result, *owner;
    Stmt *body;
    unsigned id;
    Function *next;
};

typedef struct {
    unsigned symbols;
    bool io, boolean, string, numeric;
    Type *types;
    Variable *globals;
    Function *functions, *last_function, *main;
    Package *packages;
} Program;

void parse(Program *program, const char *file, const char *source);
void check(Program *program, const char *file, bool trace);
void check_preconditions(const Function *fn, const Expr *args, Site call);
void check_postconditions(const Function *fn, const Expr *result, Site returned_at);
void emit(FILE *out, Program *program);
void emit_native(FILE *out, Program *program);

static inline IntType int_type(const Type *t) {
    return (IntType){t->name.text, t->bits, t->sign};
}

static inline Origin origin(const Expr *e) {
    while (e && e->kind == CAST) e = e->left;
    if (!e || !e->var) return (Origin){0};
    Variable *v = e->var;
    return (Origin){v->name.text, v->type->name.text, v->name.at};
}

static inline Sources sources(const Expr *a, const Expr *b) {
    return (Sources){{origin(a), origin(b)}};
}
