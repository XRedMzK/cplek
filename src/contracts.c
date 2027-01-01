#include "plekc.h"

// Substitute known arguments into the typed predicate without modifying the
// function's AST. A later call can have different values for the same names.
typedef union {
    Wide integer;
    double real;
} Value;

static bool compare(const char *op, int order) {
    if (eq(op, "==")) return order == 0;
    if (eq(op, "!=")) return order != 0;
    if (eq(op, "<")) return order < 0;
    if (eq(op, "<=")) return order <= 0;
    if (eq(op, ">")) return order > 0;
    if (eq(op, ">=")) return order >= 0;
    abort();
}

static bool evaluate(const Expr *e, const Variable *param, const Expr *arg, Value *out) {
    if (e->known) {
        out->integer = e->value;
        return true;
    }
    if (e->kind == NAME) {
        for (; param && arg; param = param->next, arg = arg->next) {
            if (e->var == param) return evaluate(arg, NULL, NULL, out);
        }
        return false;
    }
    if (e->kind == LITERAL) {
        switch (e->type->kind) {
        case BOOL: out->integer = eq(e->token.text, "true"); return true;
        case CHAR: out->integer = e->token.chars[0]; return true;
        case FLOAT: out->real = e->real; return true;
        default: return false;
        }
    }
    // Leave calls, overloaded operators and floating-point calculations to
    // the generated program. Direct comparisons of finite literals are exact.
    if (e->fn || e->type->kind == FLOAT || e->kind == PRINT) return false;
    Value a, b;
    if (!evaluate(e->left, param, arg, &a)) return false;
    if (e->kind == CAST) {
        out->integer = p_math(e->token.at, int_type(e->type), '=', P_CHECKED,
                              a.integer, 0, sources(e->left, NULL));
    } else if (e->kind == NEGATE) {
        out->integer = p_math(e->token.at, int_type(e->type), '-', P_CHECKED,
                              0, a.integer, sources(NULL, e->left));
    } else {
        if (!evaluate(e->right, param, arg, &b)) return false;
        if (e->type->kind == BOOL) {
            int order = e->left->type->kind == FLOAT
                ? (a.real > b.real) - (a.real < b.real)
                : (a.integer > b.integer) - (a.integer < b.integer);
            out->integer = compare(e->op, order);
        } else {
            out->integer = p_math(e->token.at, int_type(e->type), *e->op, e->mode,
                                  a.integer, b.integer, sources(e->left, e->right));
        }
    }
    return true;
}

void check_preconditions(const Function *fn, const Expr *args, Site call) {
    for (const Contract *clause = fn->pre; clause; clause = clause->next) {
        Value value;
        // An earlier dynamic predicate might guard a later division.
        if (!evaluate(clause->predicate, fn->params, args, &value)) return;
        if (!value.integer) p_precondition(clause->at, fn->name.text, clause->text, call);
    }
}
