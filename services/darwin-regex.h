#ifndef DARWIN_REGEX_H
#define DARWIN_REGEX_H

#include <stddef.h>
#include <stdint.h>

/* ASCII subset. Compile on the caller's stack; no state survives a search.
 * The work budget covers all candidate starts and backtracking together. */
enum {
    RX_BYTES = 1024, RX_TOKENS = 256, RX_DEPTH = 10,
    RX_CHOICES = 160, RX_WORK = 1000000, RX_LIMIT = 65535
};

struct rx_token {
    uint16_t offset, min, max, peer, alt;
    char kind;
};

static int rx_digit(int c) { return c >= '0' && c <= '9'; }
static int rx_letter(int c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }

/* Negative values encode character predicates, not range endpoints. */
static int rx_char(const char **p)
{
    int c = *(*p)++;
    if (c != '\\') return c;
    c = **p;
    if (!c) return 0;
    ++*p;
    if (c == 'd' || c == 's' || c == 'w') return -c;
    if (c == 'n') return '\n';
    if (c == 'r') return '\r';
    if (c == 't') return '\t';
    if (rx_letter(c) || rx_digit(c)) return 0;
    return c;
}

/* Parse the same atom in validation and matching. A negative return means
 * malformed syntax. Case folding happens before class negation. */
static int rx_atom(const char **p, int c, int insensitive)
{
    if (**p == '.') {
        ++*p;
        return c != '\n' && c != '\r';
    }
    int set = **p == '[', negate = 0, hit = 0;
    if (set) {
        ++*p;
        if (**p == '^') { negate = 1; ++*p; }
        if (**p == ']') return -1;
    }
    do {
        int lo = rx_char(p), hi = lo;
        if (!lo) return -1;
        if (set && **p == '-' && (*p)[1] != ']') {
            ++*p;
            hi = rx_char(p);
            if (lo < 0 || hi < lo) return -1;
        }
        if (lo == -'d') hit |= rx_digit(c);
        else if (lo == -'w') hit |= rx_letter(c) || rx_digit(c) || c == '_';
        else if (lo == -'s') hit |= c == ' ' || (c >= '\t' && c <= '\r');
        else {
            hit |= c >= lo && c <= hi;
            if (insensitive && rx_letter(c)) hit |= (c ^ 32) >= lo && (c ^ 32) <= hi;
        }
    } while (set && **p != ']');
    if (set) ++*p;
    return hit != negate;
}

static int rx_number(const char **p)
{
    if (!rx_digit(**p)) return -1;
    int n = 0;
    do {
        n = n * 10 + *(*p)++ - '0';
        if (n >= RX_LIMIT) return -1;
    } while (rx_digit(**p));
    return n;
}

static int rx_repeat(const char **p, struct rx_token *t)
{
    int min = 1, max = 1;
    if (**p == '{') {
        ++*p;
        min = max = rx_number(p);
        if (**p == ',') {
            ++*p;
            max = **p == '}' ? RX_LIMIT : rx_number(p);
        }
        if (min < 0 || max < min || **p != '}') return 0;
        ++*p;
    } else if (**p == '*' || **p == '+' || **p == '?') {
        min = **p == '+';
        max = **p == '?' ? 1 : RX_LIMIT;
        ++*p;
    }
    t->min = min;
    t->max = max;
    return 1;
}

/* Slot zero heads the outer alternatives. Each '(' or '|' links to the
 * next alternative, and every '|' jumps to the common close on success. */
static int rx_compile(const char *pattern, struct rx_token *code, size_t *groups)
{
    unsigned open[RX_DEPTH + 1], tail[RX_DEPTH + 1], depth = 0, count = 0;
    if (!pattern) return 0;
    for (unsigned i = 0; pattern[i]; ++i)
        if (i >= RX_BYTES || (unsigned char)pattern[i] > 127) return 0;
    open[0] = tail[0] = code[0].alt = 0;
    const char *p = pattern;
    for (unsigned i = 1; i < RX_TOKENS; ++i) {
        struct rx_token *t = &code[i];
        t->offset = (uint16_t)(p - pattern);
        t->kind = *p;
        t->alt = 0;
        if (*p == '(') {
            if (++depth > RX_DEPTH) return 0;
            open[depth] = tail[depth] = i;
            ++count;
            ++p;
        } else if (*p == '|') {
            code[tail[depth]].alt = i;
            tail[depth] = i;
            ++p;
        } else if (*p == ')' || !*p) {
            unsigned first = open[depth];
            for (unsigned j = code[first].alt; j; j = code[j].alt) code[j].peer = i;
            if (!*p) {
                if (depth) return 0;
                if (groups) *groups = count;
                return 1;
            }
            if (!depth) return 0;
            --depth;
            t->peer = first;
            code[first].peer = i;
            ++p;
            if (!rx_repeat(&p, &code[first])) return 0;
        } else if (*p == '^' || *p == '$') {
            ++p;
        } else {
            if (*p == '*' || *p == '+' || *p == '?' || *p == '{' || *p == '}' || *p == ']') return 0;
            t->kind = 'a';
            if (rx_atom(&p, 0, 0) < 0 || !rx_repeat(&p, t)) return 0;
        }
    }
    return 0;
}

static int regex_validate(const char *pattern, size_t *groups)
{
    struct rx_token code[RX_TOKENS];
    return rx_compile(pattern, code, groups);
}

struct rx_frame { uint32_t begin, count; };
struct rx_choice {
    uint32_t pos, floor;
    unsigned pc, alt, depth;
    struct rx_frame frames[RX_DEPTH];
};

/* A character run saves all shorter matches in one choice. A group saves
 * its enclosing repeat counters so earlier branches can be resumed later. */
static int rx_save(struct rx_choice *stack, unsigned *used, unsigned pc, unsigned alt,
                   uint32_t pos, uint32_t floor, struct rx_frame *frames, unsigned depth)
{
    if (*used == RX_CHOICES) return 0;
    struct rx_choice *s = &stack[(*used)++];
    s->pc = pc;
    s->alt = alt;
    s->pos = pos;
    s->floor = floor;
    s->depth = depth;
    for (unsigned i = 0; i < depth; ++i) s->frames[i] = frames[i];
    return 1;
}

static int regex_first(const char *pattern, const char *text, size_t length, int insensitive,
                       size_t *start, size_t *span)
{
    struct rx_token code[RX_TOKENS];
    struct rx_choice stack[RX_CHOICES];
    struct rx_frame frames[RX_DEPTH];
    unsigned work = RX_WORK;
    if (length > UINT32_MAX || !rx_compile(pattern, code, NULL)) return -1;
    for (uint32_t from = 0;; ++from) {
        unsigned pc = 1, depth = 0, used = 0, alt = code[0].alt;
        uint32_t pos = from;
        for (;;) {
            if (!work--) return -1;
            if (alt) {
                if (!rx_save(stack, &used, alt + 1, code[alt].alt, pos, pos, frames, depth)) return -1;
                alt = 0;
            }
            const struct rx_token *t = &code[pc++];
            if (!t->kind) {
                *start = from;
                *span = pos - from;
                return 1;
            }
            if (t->kind == '|') {
                pc = t->peer;
                continue;
            }
            if (t->kind == '(' || t->kind == ')') {
                uint32_t count = 0;
                int stalled = 0;
                if (t->kind == ')') {
                    --depth;
                    count = frames[depth].count + 1;
                    stalled = frames[depth].begin == pos;
                    pc = t->peer + 1;
                    t = &code[t->peer];
                }
                if (count >= t->min) {
                    if (stalled || count == t->max) {
                        pc = t->peer + 1;
                        continue;
                    }
                    if (!rx_save(stack, &used, t->peer + 1, 0, pos, pos, frames, depth)) return -1;
                }
                frames[depth].begin = pos;
                frames[depth++].count = count;
                alt = t->alt;
                continue;
            }
            if (t->kind == 'a') {
                uint32_t begin = pos;
                while (pos < length && (t->max == RX_LIMIT || pos - begin < t->max)) {
                    const char *p = pattern + t->offset;
                    int hit = rx_atom(&p, (unsigned char)text[pos], insensitive);
                    unsigned cost = (unsigned)(p - (pattern + t->offset));
                    if (work < cost) return -1;
                    work -= cost;
                    if (!hit) break;
                    ++pos;
                }
                if (pos - begin >= t->min) {
                    if (pos - begin > t->min &&
                        !rx_save(stack, &used, pc, 0, pos - 1, begin + t->min, frames, depth)) return -1;
                    continue;
                }
            } else if (t->kind == '^' ? !pos : pos == length) continue;

            if (!used) break;
            struct rx_choice *s = &stack[used - 1];
            pc = s->pc;
            alt = s->alt;
            pos = s->pos;
            depth = s->depth;
            for (unsigned i = 0; i < depth; ++i) frames[i] = s->frames[i];
            if (pos == s->floor) --used;
            else --s->pos;
        }
        if (from == length) return 0;
    }
}

#endif
