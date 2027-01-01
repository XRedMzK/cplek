#include "plekc.h"

static const char standard[] = {
#embed "../lib/standard.plek"
,0};
static const char numeric[] = {
#embed "../lib/st-numeric.plek"
,0};

struct Package {
    const char *name;
    bool loading;
    Package *next;
};

typedef struct {
    Program *program;
    Lexer lexer;
    Token token;
    unsigned previous_line, depth;
    const char *directory, *previous_end;
} Parser;

static void enter(Parser *p) {
    if (++p->depth > 128)
        error(p->token.at, "E0011", "TOO_DEEP", "Nesting is too deep.",
              "Split the code into shorter expressions or functions.");
}

static bool is(Parser *p, const char *s) { return eq(p->token.text, s); }

static Token take(Parser *p) {
    Token old = p->token;
    p->previous_line = old.at.line;
    p->previous_end = p->lexer.cursor;
    p->token = lex(&p->lexer);
    return old;
}

static bool accept(Parser *p, const char *s) {
    if (!is(p, s)) return false;
    take(p);
    return true;
}

[[noreturn]] static void expected(Parser *p, const char *text) {
    p_fail((Diagnostic){.at = p->token.at, .code = "E0010", .error = "EXPECTED_TOKEN",
            .message = "Unexpected token.", .expected = text, .received = p->token.text,
            .suggestion = format("Expected %s here.", text)});
}

static void expect(Parser *p, const char *s) {
    if (!accept(p, s)) expected(p, s);
}

static Token identifier(Parser *p) {
    static const char *const keywords[] = {
        "fn", "let", "var", "const", "return", "if", "else", "while", "object",
        "true", "false", "operator", "convert", "storage", "null"
    };
    if (p->token.kind != IDENT || *p->token.text == '#') expected(p, "a name");
    for (size_t i = 0; i < sizeof keywords / sizeof *keywords; ++i)
        if (is(p, keywords[i])) expected(p, "a non-keyword name");
    return take(p);
}

static Token type_name(Parser *p) {
    if (p->token.kind == OBJECT_ID) return take(p);
    return identifier(p);
}

static void end_line(Parser *p) {
    if (p->previous_line == p->token.at.line && p->token.kind != END && !is(p, "}"))
        expected(p, "a newline");
}

static Expr *expression(Parser *p, int min_precedence);

static Expr *primary(Parser *p) {
    if (accept(p, "(")) {
        Expr *e = expression(p, 0);
        expect(p, ")");
        return e;
    }
    Expr *e = NEW(Expr);
    e->token = p->token;
    if (accept(p, "-") || accept(p, "!")) {
        e->kind = eq(e->token.text, "!") ? LOGICAL_NOT : NEGATE;
        e->left = expression(p, 7);
    } else if (p->token.kind == NUMBER || p->token.kind == DECIMAL ||
               p->token.kind == CHARACTER || p->token.kind == STRING ||
               is(p, "true") || is(p, "false")) {
        e->kind = LITERAL;
        take(p);
    } else {
        if (p->token.kind != IDENT && p->token.kind != OBJECT_ID) expected(p, "an expression");
        type_name(p);
        if (accept(p, "[")) {
            e->kind = INDEX;
            e->left = expression(p, 0);
            expect(p, "]");
        } else if (accept(p, "(")) {
            e->kind = CALL;
            Expr **next = &e->left;
            if (!is(p, ")")) {
                do {
                    *next = expression(p, 0);
                    next = &(*next)->next;
                } while (accept(p, ","));
            }
            expect(p, ")");
        } else {
            e->kind = NAME;
        }
    }
    return e;
}

static int precedence(Parser *p) {
    if (is(p, "||")) return 1;
    if (is(p, "&&")) return 2;
    if (is(p, "==") || is(p, "!=")) return 3;
    if (is(p, "<") || is(p, ">") || is(p, "<=") || is(p, ">=")) return 4;
    if (is(p, "+") || is(p, "-")) return 5;
    if (is(p, "*") || is(p, "/") || is(p, "%")) return 6;
    return -1;
}

static Expr *expression(Parser *p, int min_precedence) {
    enter(p);
    Expr *e = primary(p);
    int order;
    while ((order = precedence(p)) >= min_precedence) {
        Expr *bin = NEW(Expr);
        bin->kind = BINARY;
        bin->token = take(p);
        bin->op = bin->token.text;
        bin->left = e;
        bin->right = expression(p, order + 1);
        e = bin;
    }
    --p->depth;
    return e;
}

static Variable *binding(Parser *p, bool global) {
    Variable *v = NEW(Variable);
    v->global = global;
    v->constant = accept(p, "const");
    v->name = identifier(p);
    if (global || is(p, ":")) {
        expect(p, ":");
        v->annotation = type_name(p);
        if (accept(p, "[")) {
            if (!global || v->constant || p->token.kind != NUMBER)
                error(v->name.at, "E0121", "INVALID_BUFFER",
                      "Declare a fixed-size buffer with var.", NULL);
            Token size = take(p);
            unsigned long count = strtoul(size.text, NULL, 10);
            if (!count || count > 1048576)
                error(size.at, "E0121", "INVALID_BUFFER", "Buffer size must be between 1 and 1048576.", NULL);
            v->length = (unsigned)count;
            expect(p, "]");
        }
    }
    expect(p, "=");
    v->init = expression(p, 0);
    end_line(p);
    return v;
}

static Stmt *block(Parser *p);

static Stmt *statement(Parser *p) {
    Stmt *s = NEW(Stmt);
    s->token = p->token;
    if (accept(p, "let")) {
        s->kind = LET;
        s->var = binding(p, false);
        return s;
    }
    if (is(p, "var"))
        error(p->token.at, "E0012", "INVALID_SCOPE", "A var declaration belongs outside a function.",
              "Use let inside a function.");
    if (is(p, "if") || is(p, "while")) {
        s->kind = is(p, "if") ? IF : WHILE;
        take(p);
        s->expr = expression(p, 0);
        s->body = block(p);
        if (s->kind == IF && accept(p, "else")) s->otherwise = block(p);
        return s;
    }
    if (accept(p, "return")) {
        s->kind = RETURN;
        if (!is(p, "}") && p->token.at.line == s->token.at.line)
            s->expr = expression(p, 0);
    } else {
        Expr *lhs = expression(p, 0);
        s->kind = EVAL;
        s->expr = lhs;
        if (is(p, "=") || is(p, "+=") || is(p, "-=") || is(p, "*=") ||
            is(p, "/=") || is(p, "%=")) {
            if (lhs->kind == INDEX) {
                if (!is(p, "=")) expected(p, "=");
                s->index = lhs->left;
            } else if (lhs->kind != NAME) expected(p, "a variable name on the left side of the assignment");
            s->kind = ASSIGN;
            s->token = lhs->token;
            Token op = take(p);
            s->expr = expression(p, 0);
            if (!eq(op.text, "=")) {
                Expr *bin = NEW(Expr);
                bin->kind = BINARY;
                bin->token = op;
                bin->op = slice(op.text, 1);
                bin->left = lhs;
                bin->right = s->expr;
                s->expr = bin;
            }
        }
    }
    end_line(p);
    return s;
}

static Stmt *block(Parser *p) {
    enter(p);
    expect(p, "{");
    Stmt *head = NULL, **tail = &head;
    while (!accept(p, "}")) {
        if (p->token.kind == END) expected(p, "}");
        *tail = statement(p);
        tail = &(*tail)->next;
    }
    --p->depth;
    return head;
}

static Function *function(Parser *p, Type *owner) {
    Function *f = NEW(Function);
    f->owner = owner;
    if (owner && !is(p, "+")) expected(p, "+");
    f->name = owner ? take(p) : identifier(p);
    expect(p, "(");
    Variable **next = &f->params;
    if (!is(p, ")")) {
        do {
            Variable *v = NEW(Variable);
            v->name = identifier(p);
            expect(p, ":");
            v->annotation = type_name(p);
            *next = v;
            next = &v->next;
        } while (accept(p, ","));
    }
    expect(p, ")");
    if (accept(p, "->")) f->returns = type_name(p);
    Contract **pre = &f->pre, **post = &f->post;
    while (is(p, "requires") || is(p, "ensures")) {
        bool after = is(p, "ensures");
        Token keyword = take(p);
        if (owner || eq(f->name.text, "main"))
            error(keyword.at, "E0120", "INVALID_CONTRACT",
                  "Contracts are unavailable on main and operators.", NULL);
        if (after && !f->returns.text)
            error(keyword.at, "E0120", "INVALID_CONTRACT",
                  "A function with ensures must return a value.", NULL);
        if (!after && f->post)
            error(keyword.at, "E0120", "INVALID_CONTRACT",
                  "Place requires before ensures.", NULL);
        Contract *clause = NEW(Contract);
        clause->at = keyword.at;
        clause->predicate = expression(p, 0);
        // Keep the original spelling, including grouping and digit separators.
        clause->text = slice(keyword.start, (size_t)(p->previous_end - keyword.start));
        if (after) {
            *post = clause;
            post = &clause->next;
        } else {
            *pre = clause;
            pre = &clause->next;
        }
    }
    f->body = block(p);
    Program *prog = p->program;
    if (prog->last_function) prog->last_function->next = f;
    else prog->functions = f;
    prog->last_function = f;
    return f;
}

static void object(Parser *p) {
    if (p->token.kind != OBJECT_ID) expected(p, "@name");
    Type *t = NEW(Type);
    t->name = take(p);
    expect(p, "{");
    expect(p, "storage");
    expect(p, ":");
    t->storage = identifier(p);
    while (!accept(p, "}")) {
        if (accept(p, "convert")) {
            Rule *rule = NEW(Rule);
            rule->source = type_name(p);
            expect(p, "->");
            if (accept(p, "checked")) rule->checked = true;
            else expect(p, "implicit");
            rule->next = t->rules;
            t->rules = rule;
        } else if (accept(p, "operator")) {
            if (t->add)
                error(p->token.at, "E0108", "AMBIGUOUS_RULE", "Duplicate definition of operator +.",
                      "Keep one definition.");
            t->add = function(p, t);
        } else expected(p, "convert, operator or }");
    }
    t->next = p->program->types;
    p->program->types = t;
}

static void module(Parser *p, const char *file, const char *text, const char *package);

static void import_package(Parser *p, Token name) {
    Program *prog = p->program;
    for (Package *i = prog->packages; i; i = i->next) {
        if (!eq(i->name, name.text)) continue;
        if (i->loading)
            error(name.at, "E0030", "IMPORT_CYCLE", "Cyclic package import.",
                  "Remove the import that closes the cycle.");
        return;
    }
    Package *item = NEW(Package);
    *item = (Package){name.text, true, prog->packages};
    prog->packages = item;
    if (eq(name.text, "standard")) {
        module(p, "[standard]", standard, name.text);
    } else {
        const char *file = format("%s%s.plek", p->directory, name.text);
        module(p, file, read_source(file, name.at), name.text);
    }
    item->loading = false;
}

static void import_module(Parser *p) {
    Program *prog = p->program;
    expect(p, "from");
    if (accept(p, "[")) {
        Token name = identifier(p);
        expect(p, "]");
        expect(p, "*");
        import_package(p, name);
    } else {
        expect(p, "<");
        Token prefix = identifier(p);
        expect(p, "-");
        Token id = identifier(p);
        expect(p, ">");
        expect(p, "*");
        const char *name = format("%s-%s", prefix.text, id.text);
        if (eq(name, "st-io")) prog->io = true;
        else if (eq(name, "st-string")) prog->string = true;
        else if (eq(name, "st-bool")) prog->boolean = true;
        else if (eq(name, "st-numeric")) {
            if (!prog->numeric) {
                prog->numeric = true;
                module(p, "<st-numeric>", numeric, "");
            }
        } else error(prefix.at, "E0031", "UNKNOWN_MODULE", format("Unknown module <%s>.", name),
                     "Available modules include st-io, st-string, st-bool and st-numeric.");
    }
}

static void module(Parser *parent, const char *file, const char *text, const char *package) {
    Parser parser = *parent, *p = &parser;
    if (!strncmp(text, "\xef\xbb\xbf", 3)) text += 3;
    p->lexer = (Lexer){text, {file, 1, 1}};
    p->token = lex(&p->lexer);
    enter(p);
    if (package && *package) {
        expect(p, "[");
        expect(p, "package");
        expect(p, package);
        expect(p, "]");
    }
    Variable **tail = &p->program->globals;
    while (p->token.kind != END) {
        if (accept(p, "#import")) import_module(p);
        else if (accept(p, "object")) object(p);
        else if (package) expected(p, "#import or object");
        else if (accept(p, "fn")) function(p, NULL);
        else if (accept(p, "var")) {
            *tail = binding(p, true);
            tail = &(*tail)->next;
        } else if (is(p, "let")) {
            error(p->token.at, "E0012", "INVALID_SCOPE", "A let declaration belongs inside a function.",
                  "Use var with an explicit type for a global variable.");
        } else expected(p, "#import, object, var or fn");
    }
}

void parse(Program *program, const char *file, const char *source) {
    const char *slash = strrchr(file, '/');
    Parser parser = {.program = program,
                     .directory = slash ? slice(file, (size_t)(slash + 1 - file)) : ""};
    module(&parser, file, source, NULL);
}
