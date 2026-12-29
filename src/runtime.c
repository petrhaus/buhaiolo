#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* source_name = "<buhaiolo>";

void bh_start(const char* path) {
    source_name = path;
}

static _Noreturn void fail(int64_t line, const char* message) {
    fprintf(stderr, "%s:%" PRId64 ": Maremma impestata! %s\n", source_name, line, message);
    exit(1);
}

int64_t bh_add(int64_t x, int64_t y, int64_t line) {
    int64_t result;
    if (__builtin_add_overflow(x, y, &result))
        fail(line, "Somma fuori dai 64 bit.");
    return result;
}

int64_t bh_sub(int64_t x, int64_t y, int64_t line) {
    int64_t result;
    if (__builtin_sub_overflow(x, y, &result))
        fail(line, "Differenza fuori dai 64 bit.");
    return result;
}

int64_t bh_mul(int64_t x, int64_t y, int64_t line) {
    int64_t result;
    if (__builtin_mul_overflow(x, y, &result))
        fail(line, "Prodotto fuori dai 64 bit.");
    return result;
}

int64_t bh_div(int64_t x, int64_t y, int64_t line) {
    if (y == 0)
        fail(line, "Dividere per zero un si pole.");
    if (x == INT64_MIN && y == -1)
        fail(line, "Quoziente fuori dai 64 bit.");
    return x / y;
}

int64_t bh_mod(int64_t x, int64_t y, int64_t line) {
    if (y == 0)
        fail(line, "Il resto con divisore zero un si pole calcolare.");
    if (y == -1)
        return 0;
    return x % y;
}

// I testi sono immutabili. Due variabili possono condividere lo stesso buffer.
typedef struct {
    size_t refs;
    size_t len;
    char data[];
} Text;

static Text* allocate(size_t len) {
    if (len > SIZE_MAX - sizeof(Text) - 1)
        fail(0, "Testo troppo lungo.");

    Text* t = malloc(sizeof(Text) + len + 1);
    if (!t)
        fail(0, "S'è finita la memoria.");

    t->refs = 1;
    t->len = len;
    t->data[len] = '\0';
    return t;
}

Text* bh_text(const char* bytes, int64_t len) {
    if (len < 0 || (uint64_t)len > SIZE_MAX)
        fail(0, "Testo troppo lungo.");
    Text* t = allocate((size_t)len);
    memcpy(t->data, bytes, t->len);
    return t;
}

void bh_retain(Text* t) {
    if (t->refs == SIZE_MAX)
        fail(0, "Troppi riferimenti allo stesso testo.");
    ++t->refs;
}

void bh_release(Text* t) {
    if (--t->refs == 0)
        free(t);
}

_Noreturn void bh_panic(const Text* message, int64_t line) {
    fflush(stdout);
    fprintf(stderr, "%s:%" PRId64 ": Maremma impestata!", source_name, line);
    if (message) {
        fputc(' ', stderr);
        fwrite(message->data, 1, message->len, stderr);
    }
    fputc('\n', stderr);
    exit(1);
}

Text* bh_concat(const Text* x, const Text* y) {
    if (x->len > SIZE_MAX - y->len)
        fail(0, "Testo troppo lungo.");
    Text* t = allocate(x->len + y->len);
    memcpy(t->data, x->data, x->len);
    memcpy(t->data + x->len, y->data, y->len);
    return t;
}

int64_t bh_equal(const Text* x, const Text* y) {
    return x->len == y->len && memcmp(x->data, y->data, x->len) == 0;
}

void bh_print_text(const Text* s) {
    fwrite(s->data, 1, s->len, stdout);
}
void bh_print_int(int64_t x) {
    printf("%" PRId64, x);
}
void bh_print_bool(int64_t x) {
    fputs(x ? "vero" : "falso", stdout);
}
void bh_newline(void) {
    putchar('\n');
}

Text* bh_read(const Text* prompt, int64_t line) {
    bh_print_text(prompt);
    fflush(stdout);

    size_t capacity = 128;
    size_t len = 0;
    Text* t = allocate(capacity);
    int c;

    while ((c = fgetc(stdin)) != EOF && c != '\n') {
        if (len == capacity) {
            if (capacity > (SIZE_MAX - sizeof(Text) - 1) / 2)
                fail(line, "Testo troppo lungo.");
            capacity *= 2;
            Text* larger = realloc(t, sizeof(Text) + capacity + 1);
            if (!larger)
                fail(line, "S'è finita la memoria.");
            t = larger;
        }
        t->data[len++] = (char)c;
    }

    if (c == EOF && (ferror(stdin) || !len)) {
        free(t);
        fail(line, feof(stdin) ? "L'input l'è finito." : "Non riesco a leggere.");
    }

    if (len && t->data[len - 1] == '\r')
        --len;
    t->data[len] = '\0';
    t->len = len;
    return t;
}

int64_t bh_parse(const Text* s, int64_t line) {
    char* end;
    errno = 0;
    intmax_t n = strtoimax(s->data, &end, 10);

    if (errno == ERANGE || n < INT64_MIN || n > INT64_MAX || end == s->data
        || end != s->data + s->len)
        fail(line, "Questo un è un intero valido a 64 bit.");
    return (int64_t)n;
}

Text* bh_format(int64_t n) {
    char buf[32];
    int len = snprintf(buf, sizeof buf, "%" PRId64, n);
    return bh_text(buf, len);
}

Text* bh_bool_text(int64_t x) {
    return x ? bh_text("vero", 4) : bh_text("falso", 5);
}
