#include "plekc.h"

static const char runtime[] = {
#embed "runtime.h"
,0};

typedef struct {
    FILE *out;
    Function *fn;
    unsigned next_id;
} Emitter;

static const char *ctype(Type *t) {
    switch (t->kind) {
    case INTEGER: return format("%s _BitInt(%d)", t->sign ? "signed" : "unsigned", t->bits);
    case FLOAT: return t->bits == 32 ? "float" : "double";
    case CHAR: return "uint32_t";
    case STR: return "PString";
    case BOOL: return "bool";
    case UNIT: return "void";
    }
    abort();
}

// Only generated numeric IDs become C identifiers. Quote source text and paths byte for byte.
static void c_string(FILE *out, const char *text) {
    fputc('"', out);
    for (const unsigned char *s = (const unsigned char *)text; *s; ++s) {
        if (*s >= 32 && *s < 127 && *s != '"' && *s != '\\') fputc(*s, out);
        else fprintf(out, "\\%03o", *s);
    }
    fputc('"', out);
}

static void site(FILE *out, Site at) {
    fputs("(Site){", out);
    c_string(out, at.file);
    fprintf(out, ",%u,%u}", at.line, at.column);
}

static void math_call(FILE *out, Expr *e, char op) {
    fputs("p_math(", out);
    site(out, e->token.at);
    fprintf(out, ",(IntType){\"%s\",%d,%d},'%c',%d,", e->type->name.text,
            e->type->bits, e->type->sign, op, e->mode);
    if (e->kind == NEGATE) fprintf(out, "0,t%u", e->left->id);
    else if (e->kind == CAST) fprintf(out, "t%u,0", e->left->id);
    else fprintf(out, "t%u,t%u", e->left->id, e->right->id);
    fputs(",(Sources){", out);
    if (p_level >= 2) {
        Sources src = e->kind == NEGATE ? sources(NULL, e->left) : sources(e->left, e->right);
        for (unsigned i = 0; i < 2; ++i) {
            Origin o = src.operand[i];
            if (!o.name) continue;
            fprintf(out, ".operand[%u]={\"%s\",\"%s\",", i, o.name, o.type);
            site(out, o.declaration);
            fputs("},", out);
        }
    }
    fputs("})", out);
}

static void print_value(FILE *out, Expr *arg) {
    unsigned id = arg->id;
    switch (arg->type->kind) {
    case INTEGER: fprintf(out, "p_print_int(t%u)", id); break;
    case FLOAT: fprintf(out, "p_print_float(t%u,%d)", id, arg->type->bits); break;
    case BOOL: fprintf(out, "puts(t%u ? \"true\" : \"false\")", id); break;
    case CHAR: fprintf(out, "p_print_char(t%u); putchar('\\n')", id); break;
    case STR: fprintf(out, "p_print_str(t%u)", id); break;
    case UNIT: abort();
    }
}

static void emit_literal(FILE *out, Expr *e) {
    switch (e->type->kind) {
    case FLOAT: fprintf(out, "%a", e->real); break;
    case BOOL: fputs(e->token.text, out); break;
    case CHAR: fprintf(out, "%u", e->token.chars[0]); break;
    case STR: fprintf(out, "(PString){str%u,%zu}", e->id, e->token.length); break;
    default: abort();
    }
}

// Materialize each read, including arguments, in source order. C alone does
// not specify the evaluation order of the operands in f(g(), h()).
static void expression(Emitter *gen, Expr *e) {
    FILE *out = gen->out;
    if (!e->known) {
        switch (e->kind) {
        case CALL: case BUILTIN:
            for (Expr *arg = e->left; arg; arg = arg->next) expression(gen, arg);
            break;
        case BINARY:
            expression(gen, e->left);
            if (short_circuit(e)) {
                // Materialize the right subtree only inside the taken branch.
                e->id = ++gen->next_id;
                fprintf(out, "bool t%u = t%u;\nif (%st%u) {\n", e->id, e->left->id,
                        eq(e->op, "||") ? "!" : "", e->id);
                expression(gen, e->right);
                fprintf(out, "t%u = t%u;\n}\n", e->id, e->right->id);
                return;
            }
            expression(gen, e->right);
            break;
        case CAST: case NEGATE: case LOGICAL_NOT: case PRINT: case INDEX:
            expression(gen, e->left);
            break;
        case NAME: case LITERAL: break;
        }
    }
    e->id = ++gen->next_id;
    if (e->kind == LITERAL && e->type->kind == STR) {
        fprintf(out, "static const uint32_t str%u[] = {", e->id);
        for (size_t i = 0; i < e->token.length; ++i) fprintf(out, "%u,", e->token.chars[i]);
        fputs("0};\n", out);
    }
    if (e->type->kind != UNIT) fprintf(out, "%s t%u = ", ctype(e->type), e->id);
    if (e->known) {
        char buf[80];
        fprintf(out, "%swb", p_decimal(buf, e->value));
    } else switch (e->kind) {
    case LITERAL: emit_literal(out, e); break;
    case NAME: fprintf(out, "v%u", e->var->id); break;
    case INDEX:
        fprintf(out, "v%u[p_index(", e->var->id);
        site(out, e->token.at);
        fprintf(out, ",t%u,%u)]", e->left->id, e->var->length);
        break;
    case BUILTIN:
        switch ((Builtin)e->mode) {
        case READ_BYTE:
            fputs("p_read_byte(", out);
            site(out, e->token.at);
            fputc(')', out);
            break;
        case WRITE_BYTE: case WRITE_ERROR_BYTE:
            fputs("p_write_byte(", out);
            site(out, e->token.at);
            fprintf(out, ",%s,t%u)", e->mode == WRITE_BYTE ? "stdout" : "stderr", e->left->id);
            break;
        case EXIT_PROCESS:
            fputs("exit((int)p_byte(", out);
            site(out, e->token.at);
            fprintf(out, ",t%u))", e->left->id);
            break;
        case STR_LEN: fprintf(out, "(int32_t)t%u.length", e->left->id); break;
        case CODE_AT:
            fputs("p_code_at(", out);
            site(out, e->token.at);
            fprintf(out, ",t%u,t%u)", e->left->id, e->left->next->id);
            break;
        }
        break;
    case LOGICAL_NOT: fprintf(out, "!t%u", e->left->id); break;
    case NEGATE:
        if (e->type->kind == INTEGER) math_call(out, e, '-');
        else fprintf(out, "-t%u", e->left->id);
        break;
    case BINARY:
        if (e->fn) fprintf(out, "f%u(t%u,t%u)", e->fn->id, e->left->id, e->right->id);
        else if (e->type->kind == INTEGER) math_call(out, e, *e->op);
        else fprintf(out, "t%u %s t%u", e->left->id, e->op, e->right->id);
        break;
    case CAST:
        if (e->type->kind == INTEGER) math_call(out, e, '=');
        else fprintf(out, "(%s)t%u", ctype(e->type), e->left->id);
        break;
    case PRINT: print_value(out, e->left); break;
    case CALL:
        fprintf(out, "f%u(", e->fn->id);
        if (e->fn->pre) {
            site(out, e->token.at);
            if (e->left) fputc(',', out);
        }
        for (Expr *arg = e->left; arg; arg = arg->next)
            fprintf(out, "%st%u", arg == e->left ? "" : ",", arg->id);
        fputc(')', out);
        break;
    }
    fputs(";\n", out);
}

static void init(Emitter *gen, Variable *v) {
    if (v->length) return; // Static storage is zero-initialized.
    expression(gen, v->init);
    if (!v->global) fprintf(gen->out, "%s ", ctype(v->type));
    fprintf(gen->out, "v%u = t%u;\n", v->id, v->init->id);
}

static void block(Emitter *gen, Stmt *s) {
    FILE *out = gen->out;
    for (; s; s = s->next) {
        switch (s->kind) {
        case LET: init(gen, s->var); break;
        case ASSIGN:
            if (s->index) {
                expression(gen, s->index);
                fprintf(out, "size_t i%u = p_index(", s->index->id);
                site(out, s->token.at);
                fprintf(out, ",t%u,%u);\n", s->index->id, s->var->length);
            }
            expression(gen, s->expr);
            fprintf(out, "v%u", s->var->id);
            if (s->index) fprintf(out, "[i%u]", s->index->id);
            fprintf(out, " = t%u;\n", s->expr->id);
            break;
        case RETURN:
            if (s->expr) {
                expression(gen, s->expr);
                fputs("--p_depth;\n", out);
                if (gen->fn->post) {
                    fprintf(out, "return post%u(", gen->fn->id);
                    site(out, s->token.at);
                    fprintf(out, ",t%u", s->expr->id);
                    for (Variable *v = gen->fn->params; v; v = v->next)
                        fprintf(out, ",entry%u", v->id);
                    fputs(");\n", out);
                } else fprintf(out, "return t%u;\n", s->expr->id);
            } else fputs("--p_depth;\nreturn;\n", out);
            break;
        case EVAL: expression(gen, s->expr); break;
        case IF:
            expression(gen, s->expr);
            fprintf(out, "if (t%u) {\n", s->expr->id);
            block(gen, s->body);
            if (s->otherwise) {
                fputs("} else {\n", out);
                block(gen, s->otherwise);
            }
            fputs("}\n", out);
            break;
        case WHILE:
            fputs("for (;;) {\n", out);
            expression(gen, s->expr);
            fprintf(out, "if (!t%u) break;\n", s->expr->id);
            block(gen, s->body);
            fputs("}\n", out);
            break;
        }
    }
}

static void signature(FILE *out, Function *f) {
    fprintf(out, "static %s f%u(", ctype(f->result), f->id);
    if (f->pre) fputs(f->params ? "Site called_at, " : "Site called_at", out);
    else if (!f->params) fputs("void", out);
    for (Variable *v = f->params; v; v = v->next)
        fprintf(out, "%s%s v%u", v == f->params ? "" : ", ", ctype(v->type), v->id);
    fputc(')', out);
}

static void conditions(Emitter *gen, Contract *clauses, bool post) {
    FILE *out = gen->out;
    for (Contract *clause = clauses; clause; clause = clause->next) {
        expression(gen, clause->predicate);
        fprintf(out, "if (!t%u) p_%scondition(", clause->predicate->id, post ? "post" : "pre");
        site(out, clause->at);
        fprintf(out, ",\"%s\",", gen->fn->name.text);
        c_string(out, clause->text);
        fputs(post ? ",returned_at);\n" : ",called_at);\n", out);
    }
}

// All return paths share one checker. It receives the converted result and
// copies of the original parameters, even if the body reassigned them.
static void postcondition_helper(Emitter *gen, Function *f) {
    FILE *out = gen->out;
    const char *result = ctype(f->result);
    fprintf(out, "static %s post%u(Site returned_at, %s v%u", result, f->id, result, f->returned->id);
    for (Variable *v = f->params; v; v = v->next)
        fprintf(out, ", %s v%u", ctype(v->type), v->id);
    fputs(") {\n", out);
    conditions(gen, f->post, true);
    fprintf(out, "return v%u;\n}\n", f->returned->id);
}

void emit(FILE *out, Program *program) {
    Emitter gen = {.out = out};
    fputs(runtime, out);
    fputs("\n// C Plek program\nstatic unsigned p_depth;\n", out);
    for (Variable *v = program->globals; v; v = v->next) {
        fprintf(out, "static %s v%u", ctype(v->type), v->id);
        if (v->length) fprintf(out, "[%u]", v->length);
        fputs(";\n", out);
    }
    for (Function *f = program->functions; f; f = f->next) {
        signature(out, f);
        fputs(";\n", out);
    }
    for (Function *f = program->functions; f; f = f->next) {
        gen.fn = f;
        if (f->post) postcondition_helper(&gen, f);
        signature(out, f);
        fputs(" {\n", out);
        fputs("if (++p_depth > 512) p_fail((Diagnostic){.at = ", out);
        site(out, f->name.at);
        fputs(", .code = \"E0205\", .error = \"CALL_DEPTH_EXCEEDED\","
              " .message = \"Call depth exceeds 512 active functions.\","
              " .suggestion = \"Check the stopping condition or use a loop.\"});\n", out);
        conditions(&gen, f->pre, false);
        if (f->post) {
            for (Variable *v = f->params; v; v = v->next)
                fprintf(out, "const %s entry%u = v%u;\n", ctype(v->type), v->id, v->id);
        }
        block(&gen, f->body);
        if (f->result->kind == UNIT) fputs("--p_depth;\n", out);
        fputs("}\n", out);
    }
    fprintf(out, "int main(void) {\np_json = %d;\np_level = %u;\n", p_json, p_level);
    for (Variable *v = program->globals; v; v = v->next) init(&gen, v);
    fprintf(out, "f%u();\nreturn 0;\n}\n", program->main->id);
}
