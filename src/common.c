#include "plekc.h"
#include <errno.h>
#include <stdarg.h>
#include <stddef.h>

bool p_json;
unsigned p_level = 1;

typedef struct Block {
    struct Block *next;
    size_t used, capacity;
    alignas(max_align_t) unsigned char data[];
} Block;

static Block *blocks;

void *allocate(size_t size) {
    size_t align = alignof(max_align_t);
    size = (size + align - 1) / align * align;
    if (!blocks || size > blocks->capacity - blocks->used) {
        size_t capacity = size > 16384 ? size : 16384;
        Block *b = calloc(1, sizeof(Block) + capacity);
        if (!b) {
            perror("plekc");
            exit(2);
        }
        b->capacity = capacity;
        b->next = blocks;
        blocks = b;
    }
    void *p = blocks->data + blocks->used;
    blocks->used += size;
    return p;
}

void release_all(void) {
    while (blocks) {
        Block *b = blocks;
        blocks = b->next;
        free(b);
    }
}

char *slice(const char *s, size_t size) {
    char *result = allocate(size + 1);
    memcpy(result, s, size);
    return result;
}

char *format(const char *fmt, ...) {
    va_list args, copy;
    va_start(args, fmt);
    va_copy(copy, args);
    int size = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    if (size < 0) exit(2);
    char *text = allocate((size_t)size + 1);
    vsnprintf(text, (size_t)size + 1, fmt, args);
    va_end(args);
    return text;
}

[[noreturn]] void error(Site at, const char *code, const char *name,
                        const char *message, const char *suggestion) {
    p_fail((Diagnostic){.at = at, .code = code, .error = name,
                        .message = message, .suggestion = suggestion});
}

char *read_source(const char *path, Site at) {
    FILE *f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END))
        error(at, "E0001", "SOURCE_IO", format("%s: %s", path, strerror(errno)),
              "Проверьте имя файла и права доступа.");
    long size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET))
        error(at, "E0001", "SOURCE_IO", "Не удалось определить размер файла.", NULL);
    char *s = allocate((size_t)size + 1);
    if (fread(s, 1, (size_t)size, f) != (size_t)size || fclose(f))
        error(at, "E0001", "SOURCE_IO", "Не удалось прочитать файл.", NULL);
    if (memchr(s, 0, (size_t)size))
        error(at, "E0002", "INVALID_SOURCE", "В файле есть нулевой байт.", "Сохраните исходник в UTF-8.");
    return s;
}
