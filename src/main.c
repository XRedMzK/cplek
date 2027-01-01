#include "plekc.h"
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void usage(FILE *out) {
    fputs("C |  (C Plek)\n"
          "  plekc check file.plek\n"
          "  plekc build file.plek [-o path] [--emit=exe|c|llvm]\n"
          "  plekc run   file.plek\n"
          "  --backend=c|native  (build, run)\n"
          "  --format=text|json  --diagnostics=D0|D1|D2\n", out);
}

[[noreturn]] static void bad_option(const char *arg) {
    fprintf(stderr, "plekc: неверный аргумент %s\n", arg);
    usage(stderr);
    exit(2);
}

static const char *option(int argc, char **argv, int *i, const char *key) {
    const char *arg = argv[*i];
    size_t n = strlen(key);
    if (strncmp(arg, key, n)) return NULL;
    if (arg[n] == '=') return arg + n + 1;
    if (arg[n]) return NULL;
    if (*i + 1 >= argc || !argv[*i + 1]) bad_option(arg);
    return argv[++*i];
}

static bool suffix(const char *s, const char *end) {
    size_t n = strlen(s), m = strlen(end);
    return n >= m && eq(s + n - m, end);
}

static char *directory, *temp_c, *temp_bin, *temp_log;

static void cleanup(void) {
    if (temp_bin) unlink(temp_bin);
    if (temp_c) unlink(temp_c);
    if (temp_log) unlink(temp_log);
    if (directory) rmdir(directory);
    release_all();
}

static int execute(char *const args[], const char *input, const char *log) {
    pid_t pid = fork();
    if (pid == -1) return -1;
    if (!pid) {
        if (log && !freopen(log, "w", stderr)) _exit(126);
        if (input && !freopen(input, "r", stdin)) _exit(126);
        execvp(args[0], args);
        perror(args[0]);
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return -1;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return -1;
}

[[noreturn]] static void output_error(Site at, const char *name) {
    error(at, "E0301", "OUTPUT_IO", format("%s: %s", name, strerror(errno)),
          "Проверьте каталог вывода и права на запись.");
}

static int build(Program *program, Site at, const char *output, const char *kind, bool native) {
    bool run = output == NULL;
    bool text = eq(kind, "c");
    bool llvm = eq(kind, "llvm");
    if (output) {
        struct stat input_stat, output_stat;
        bool exists = !stat(output, &output_stat);
        if (!*output || suffix(output, ".plek") ||
            (exists && (!S_ISREG(output_stat.st_mode) ||
                        (!stat(at.file, &input_stat) && input_stat.st_dev == output_stat.st_dev &&
                         input_stat.st_ino == output_stat.st_ino))))
            error(at, "E0302", "INVALID_OUTPUT", "Нельзя записать результат в указанный файл.",
                  "Задайте отдельный выходной файл через -o.");
    }

    directory = mkdtemp(format("/tmp/plekc.XXXXXX"));
    if (!directory) output_error(at, "/tmp");
    if (run) {
        temp_bin = format("%s/run", directory);
    } else {
        char *staging = format("%s.XXXXXX", output);
        int fd = mkstemp(staging);
        if (fd < 0) output_error(at, output);
        temp_bin = staging;
        mode_t mask = umask(0);
        umask(mask);
        if (fchmod(fd, (native ? 0777 : 0666) & ~mask) || close(fd)) output_error(at, output);
    }

    const char *source = (text || native) ? temp_bin : (temp_c = format("%s/program.c", directory));
    FILE *out = fopen(source, "w");
    if (!out) output_error(at, source);
    if (native) emit_native(out, program);
    else emit(out, program);
    if (ferror(out) || fclose(out)) output_error(at, source);
    if (native && run && chmod(temp_bin, 0700)) output_error(at, temp_bin);
    if (!text && !native) {
        temp_log = format("%s/backend.log", directory);
        // stdin keeps the random temporary path out of the LLVM module ID.
        char *args[] = {"clang", "-std=c23", "-O1", "-ffp-contract=off", "-x", "c", "-",
                        "-o", temp_bin, llvm ? "-S" : NULL, "-emit-llvm", NULL};
        if (execute(args, temp_c, temp_log)) {
            FILE *log = fopen(temp_log, "r");
            char buf[4096] = {0};
            if (log) {
                size_t length = fread(buf, 1, sizeof buf - 1, log);
                buf[length] = 0;
                fclose(log);
            }
            error(at, "E0303", "BACKEND_FAILED", *buf ? buf : "Ошибка запуска Clang.",
                  "Проверьте доступность clang с поддержкой C23 и попробуйте --emit=c.");
        }
    }
    if (run) {
        char *args[] = {temp_bin, NULL};
        int status = execute(args, NULL, NULL);
        if (status < 0) output_error(at, temp_bin);
        return status;
    }
    if (rename(temp_bin, output)) output_error(at, output);
    temp_bin = NULL;
    if (p_json) {
        fputs("{\"ok\":true,\"output\":", stdout);
        p_quote(stdout, output);
        puts("}");
    } else puts(output);
    return 0;
}

int main(int argc, char **argv) {
    atexit(cleanup);
    if (argc < 2 || eq(argv[1], "--help") || eq(argv[1], "-h")) {
        usage(argc < 2 ? stderr : stdout);
        return argc < 2 ? 2 : 0;
    }
    const char *cmd = argv[1], *file = NULL, *output = NULL, *kind = "exe";
    bool native = false;
    bool checking = eq(cmd, "check"), building = eq(cmd, "build");
    if (!checking && !building && !eq(cmd, "run")) bad_option(cmd);
    for (int i = 2; i < argc; ++i) {
        const char *value;
        if ((value = option(argc, argv, &i, "--format"))) {
            if (!eq(value, "json") && !eq(value, "text")) bad_option(value);
            p_json = eq(value, "json");
        } else if ((value = option(argc, argv, &i, "--diagnostics"))) {
            if (strlen(value) != 2 || value[0] != 'D' || value[1] < '0' || value[1] > '2')
                bad_option(value);
            p_level = (unsigned)(value[1] - '0');
        } else if (!checking && (value = option(argc, argv, &i, "--backend"))) {
            if (!eq(value, "native") && !eq(value, "c")) bad_option(value);
            native = eq(value, "native");
        } else if (building && (value = option(argc, argv, &i, "--emit"))) {
            if (!eq(value, "exe") && !eq(value, "c") && !eq(value, "llvm")) bad_option(value);
            kind = value;
        } else if (building && (value = option(argc, argv, &i, "-o"))) {
            output = value;
        } else if (!file && argv[i][0] != '-') file = argv[i];
        else bad_option(argv[i]);
    }
    if (native && !eq(kind, "exe")) bad_option("--emit");
    if (!file) bad_option("<file.plek>");
    Site at = {file, 1, 1};
    Program program = {0};
    parse(&program, file, read_source(file, at));
    check(&program, file, checking);
    if (checking) return 0;
    if (building && !output) {
        size_t n = strlen(file);
        if (suffix(file, ".plek")) n -= 5;
        output = format("%s%s", slice(file, n), eq(kind, "c") ? ".c" : eq(kind, "llvm") ? ".ll" : "");
    }
    return build(&program, at, output, kind, native);
}
