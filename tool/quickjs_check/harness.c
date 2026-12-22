#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Only the bridge functions: every build of the library exports them, so one harness runs on any of them.
typedef struct JSRuntime JSRuntime;
typedef struct JSContext JSContext;
typedef struct JSValue JSValue;
JSRuntime *jsNewRuntime(void *(*channel)(JSContext *, size_t, void *), int64_t timeout);
void jsFreeRuntime(JSRuntime *rt);
JSContext *jsNewContext(JSRuntime *rt);
void jsFreeContext(JSContext *ctx);
JSValue *jsEval(JSContext *ctx, const char *input, size_t input_len, const char *filename, int32_t eval_flags);
int32_t jsIsException(JSValue *val);
JSValue *jsGetException(JSContext *ctx);
const char *jsToCString(JSContext *ctx, JSValue *val);
void jsFreeCString(JSContext *ctx, const char *ptr);
void jsFreeValue(JSContext *ctx, JSValue *v, int32_t free);
int32_t jsExecutePendingJob(JSRuntime *rt);
int32_t jsValueGetTag(JSValue *val);
int32_t jsIsPromise(JSContext *ctx, JSValue *val);

enum { EVAL_GLOBAL = 0, EVAL_COMPILE_ONLY = 1 << 5 };

static void *channel(JSContext *ctx, size_t type, void *argv) {
    return NULL;
}

static char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END);
    *len = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(*len + 1);
    fread(buf, 1, *len, f);
    buf[*len] = 0;
    fclose(f);
    return buf;
}

static void print_value(JSContext *ctx, const char *prefix, JSValue *v) {
    const char *s = jsToCString(ctx, v);
    printf("%s%s\n", prefix, s ? s : "(null)");
    jsFreeCString(ctx, s);
    jsFreeValue(ctx, v, 1);
}

static void print_exception(JSContext *ctx, const char *label, const char *path) {
    char prefix[512];
    snprintf(prefix, sizeof prefix, "%s %s: ", label, path);
    print_value(ctx, prefix, jsGetException(ctx));
}

static void run_corpus(const char *path) {
    size_t len;
    char *buf = read_file(path, &len);
    int total = 0, failed = 0;
    for (char *line = strtok(buf, "\n"); line; line = strtok(NULL, "\n")) {
        size_t n = strlen(line);
        if (n && line[n - 1] == '\r') line[--n] = 0;
        if (!n) continue;
        JSRuntime *rt = jsNewRuntime(channel, 0);
        JSContext *ctx = jsNewContext(rt);
        JSValue *v = jsEval(ctx, line, n, "corpus.js", EVAL_COMPILE_ONLY);
        total++;
        if (jsIsException(v) && failed++ < 3) print_exception(ctx, "  compile error", path);
        jsFreeValue(ctx, v, 1);
        jsFreeContext(ctx);
        jsFreeRuntime(rt);
    }
    printf("corpus %s: %d scripts, %d fail to compile\n", path, total, failed);
    free(buf);
}

static void run_file(const char *path, int compile_only) {
    size_t len;
    char *buf = read_file(path, &len);
    const char *label = compile_only ? "compile" : "script";
    JSRuntime *rt = jsNewRuntime(channel, 0);
    JSContext *ctx = jsNewContext(rt);
    JSValue *v = jsEval(ctx, buf, len, path, compile_only ? EVAL_COMPILE_ONLY : EVAL_GLOBAL);
    if (jsIsException(v)) {
        print_exception(ctx, label, path);
    } else if (compile_only) {
        printf("compile %s: ok (%zu bytes)\n", path, len);
    } else {
        while (jsExecutePendingJob(rt) > 0) {}
        char prefix[512];
        snprintf(prefix, sizeof prefix, "script %s: result = ", path);
        const char *expr = "globalThis.result";
        print_value(ctx, prefix, jsEval(ctx, expr, strlen(expr), "result.js", EVAL_GLOBAL));
    }
    jsFreeValue(ctx, v, 1);
    jsFreeContext(ctx);
    jsFreeRuntime(rt);
    free(buf);
}

// jsValueGetTag must report every string as JS_TAG_STRING (-7); the long concatenations here are ropes in QuickJS
// 2026-06-04.
static void run_tags(void) {
    static const char *exprs[] = {
        "'ab'",
        "'a' + 'b'.repeat(600)",
        "`<p>${'b'.repeat(600)}</p>`",
        "({ value: 'a'.repeat(9000) + 'b' }).value",
    };
    JSRuntime *rt = jsNewRuntime(channel, 0);
    JSContext *ctx = jsNewContext(rt);
    for (size_t i = 0; i < sizeof exprs / sizeof exprs[0]; i++) {
        JSValue *v = jsEval(ctx, exprs[i], strlen(exprs[i]), "tag.js", EVAL_GLOBAL);
        printf("tag %s: %d\n", exprs[i], jsValueGetTag(v));
        jsFreeValue(ctx, v, 1);
    }
    jsFreeContext(ctx);
    jsFreeRuntime(rt);
}

// jsIsPromise must report 1 for a promise in any state and 0 for any other value, a thenable included.
static void run_promises(void) {
    static const char *exprs[] = {
        "Promise.resolve(1)",
        "new Promise(() => {})",
        "Promise.reject(1)",
        "({})",
        "({ then() {} })",
        "1",
    };
    JSRuntime *rt = jsNewRuntime(channel, 0);
    JSContext *ctx = jsNewContext(rt);
    for (size_t i = 0; i < sizeof exprs / sizeof exprs[0]; i++) {
        JSValue *v = jsEval(ctx, exprs[i], strlen(exprs[i]), "promise.js", EVAL_GLOBAL);
        printf("promise %s: %d\n", exprs[i], jsIsPromise(ctx, v));
        jsFreeValue(ctx, v, 1);
    }
    jsFreeContext(ctx);
    jsFreeRuntime(rt);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--tags")) run_tags();
        else if (!strcmp(argv[i], "--promises")) run_promises();
        else if (i + 1 >= argc) break;
        else if (!strcmp(argv[i], "--corpus")) run_corpus(argv[++i]);
        else if (!strcmp(argv[i], "--script")) run_file(argv[++i], 0);
        else if (!strcmp(argv[i], "--compile")) run_file(argv[++i], 1);
    }
    return 0;
}
