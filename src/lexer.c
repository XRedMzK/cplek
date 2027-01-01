#include "plekc.h"
#include <ctype.h>

static bool digit(char c) { return isdigit((unsigned char)c); }
static bool letter(char c) { return isalpha((unsigned char)c) || c == '_'; }

[[noreturn]] static void invalid_utf8(Site at) {
    error(at, "E0002", "INVALID_SOURCE", "Некорректная последовательность UTF-8.",
          "Сохраните исходник в UTF-8.");
}

// Locations count Unicode scalars, including inside literals and comments.
static uint32_t advance(Lexer *l) {
    const unsigned char *s = (const unsigned char *)l->cursor;
    uint32_t c = *s++;
    if (c >= 128) {
        if (c < 0xc2 || c > 0xf4) invalid_utf8(l->at);
        int n = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        c &= (1u << (6 - n)) - 1;
        for (int i = 0; i < n; ++i) {
            if ((*s & 0xc0) != 0x80) invalid_utf8(l->at);
            c = (c << 6) | (*s++ & 63);
        }
        if ((n == 2 && c < 0x800) || (n == 3 && c < 0x10000) ||
            (c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) invalid_utf8(l->at);
    }
    l->cursor = (const char *)s;
    if (c == '\n') {
        l->at.line++;
        l->at.column = 1;
    } else {
        l->at.column++;
    }
    return c;
}

static uint32_t read_char(Lexer *l) {
    if (*l->cursor != '\\') return advance(l);
    Site at = l->at;
    advance(l);
    if (*l->cursor) {
        uint32_t c = advance(l);
        switch (c) {
        case 'n': return '\n';
        case 'r': return '\r';
        case 't': return '\t';
        case '0': return 0;
        case '\'': case '"': case '\\': return c;
        }
    }
    error(at, "E0003", "INVALID_ESCAPE", "Неизвестная escape-последовательность.",
          "Доступны \\n, \\r, \\t, \\0, \\\\, \\\" и \\'.");
}

static void digits(Lexer *l) {
    do {
        advance(l);
        if (*l->cursor == '_') {
            if (!digit(l->cursor[1]))
                error(l->at, "E0004", "INVALID_NUMBER", "Разделитель без следующей цифры.",
                      "Ставьте _ только между цифрами.");
            advance(l);
        }
    } while (digit(*l->cursor));
}

Token lex(Lexer *l) {
    for (;;) {
        while (isspace((unsigned char)*l->cursor)) advance(l);
        if (strncmp(l->cursor, "//", 2)) break;
        while (*l->cursor && *l->cursor != '\n') advance(l);
    }
    const char *start = l->cursor;
    Token t = {.at = l->at, .text = "<eof>", .start = start};
    char c = *start;
    if (!c) return t;
    if (letter(c) || c == '@' || c == '#') {
        t.kind = c == '@' ? OBJECT_ID : IDENT;
        if (!letter(c)) {
            advance(l);
            if (!letter(*l->cursor))
                error(t.at, "E0005", "INVALID_NAME", "Ожидается имя после префикса.", NULL);
        }
        while (letter(*l->cursor) || digit(*l->cursor)) advance(l);
    } else if (digit(c)) {
        t.kind = NUMBER;
        digits(l);
        if (*l->cursor == '.' && digit(l->cursor[1])) {
            t.kind = DECIMAL;
            advance(l);
            digits(l);
        }
        if (letter(*l->cursor) || *l->cursor == '.')
            error(l->at, "E0004", "INVALID_NUMBER", "Неверная запись числа.",
                  "Используйте десятичную запись, например 3.14 или 1_000.");
        char *number = allocate((size_t)(l->cursor - start) + 1);
        t.text = number;
        for (; start < l->cursor; ++start) if (*start != '_') *number++ = *start;
        return t;
    } else if (c == '"' || c == '\'') {
        t.kind = c == '"' ? STRING : CHARACTER;
        advance(l);
        Lexer begin = *l;
        while (*l->cursor != c) {
            if (!*l->cursor || *l->cursor == '\n' || *l->cursor == '\r')
                error(t.at, "E0006", "UNCLOSED_LITERAL", "Литерал не закрыт.", "Закройте кавычки.");
            read_char(l);
            t.length++;
        }
        advance(l);
        if (t.kind == CHARACTER && t.length != 1)
            error(t.at, "E0007", "INVALID_CHAR", "В char должен быть один символ Unicode.",
                  "Для строки используйте двойные кавычки.");
        t.chars = allocate((t.length + 1) * sizeof(uint32_t));
        for (size_t i = 0; i < t.length; ++i) t.chars[i] = read_char(&begin);
    } else {
        advance(l);
        bool logical = (c == '&' || c == '|') && *l->cursor == c;
        if (!logical && !strchr("(){}[],.:+-*/%=<>!", c))
            error(t.at, "E0008", "INVALID_TOKEN", format("Недопустимый символ %s.", slice(start, (size_t)(l->cursor - start))),
                  c == ';' ? "Разделяйте инструкции переводом строки." : NULL);
        t.kind = SYMBOL;
        if (logical || (c == '-' && *l->cursor == '>') ||
            (strchr("+-*/%=<>!", c) && *l->cursor == '=')) advance(l);
    }
    t.text = slice(start, (size_t)(l->cursor - start));
    return t;
}
