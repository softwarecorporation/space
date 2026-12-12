/* cc -std=c11 -Wall -Wextra -Werror check-engine.c && ./a.out */
#include <assert.h>
#include <string.h>
#include "../../services/darwin-regex.h"

/* The address and digit expressions from Sloth. The IPv6 expression is
 * unanchored: ordered alternatives can match a prefix of a valid address. */
#define V4 "(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)"
#define HEX "[0-9a-fA-F]{1,4}"
#define OCTET "(25[0-5]|(2[0-4]|1{0,1}[0-9]){0,1}[0-9])"
#define EMBEDDED "(" OCTET "\\.){3,3}" OCTET
static const char ipv4[] = "^(" V4 "\\.){3}" V4 "$";
static const char ipv6[] =
    "((" HEX ":){7,7}" HEX "|(" HEX ":){1,7}:|(" HEX ":){1,6}:" HEX
    "|(" HEX ":){1,5}(:" HEX "){1,2}|(" HEX ":){1,4}(:" HEX "){1,3}"
    "|(" HEX ":){1,3}(:" HEX "){1,4}|(" HEX ":){1,2}(:" HEX "){1,5}"
    "|" HEX ":((:" HEX "){1,6})|:((:" HEX "){1,7}|:)"
    "|fe80:(:[0-9a-fA-F]{0,4}){0,4}%[0-9a-zA-Z]{1,}"
    "|::(ffff(:0{1,4}){0,1}:){0,1}" EMBEDDED "|(" HEX ":){1,4}:" EMBEDDED ")";
static const char digits[] = "^\\d+$";

static void match(const char *pattern, const char *text, int fold, size_t offset, size_t length)
{
    size_t start, span;
    assert(regex_validate(pattern, NULL));
    assert(regex_first(pattern, text, strlen(text), fold, &start, &span) == 1);
    assert(start == offset && span == length);
}

int main(void)
{
    size_t groups, start, span;
    assert(regex_validate(ipv4, &groups) && groups == 3);
    assert(regex_validate(ipv6, &groups) && groups == 30);
    assert(regex_validate(digits, &groups) && groups == 0);
    match(ipv4, "255.249.09.0", 1, 0, 12);
    assert(!regex_first(ipv4, "256.0.0.1", 9, 1, &start, &span));
    assert(!regex_first(ipv4, "1x2.3.4", 7, 1, &start, &span));
    match(ipv6, "[2001:DB8:0:0:5:6:7:8]", 1, 1, 20);
    match(ipv6, "2001:db8::1", 1, 0, 10);
    match(ipv6, "::1", 1, 0, 3);
    match(ipv6, "FE80:%en0", 1, 0, 9);
    assert(!regex_first(ipv6, "localhost", 9, 1, &start, &span));
    match(digits, "0012", 0, 0, 4);
    assert(!regex_first(digits, "12x", 3, 0, &start, &span));
    assert(regex_first(digits, "12x", 2, 0, &start, &span) == 1 && span == 2);
    const char region[] = { 'a', 0, 'b' };
    assert(regex_first("^a.b$", region, sizeof region, 0, &start, &span) == 1 && span == 3);
    match("cat|cater", "xcater", 0, 1, 3);
    match("a|b|cd", "xcdab", 0, 1, 2);
    match("(a|ab)c", "abc", 0, 0, 3);
    match("a.*b", "a1b2b3", 0, 0, 5);
    match("(ab)+ab$", "ababab", 0, 0, 6);
    match("((a|ab){1,2}c){2}$", "abcac", 0, 0, 5);
    match("(a?)*b", "aaab", 0, 0, 4);
    match("(x){0}(){3,}", "", 0, 0, 0);
    match("$", "xyz", 0, 3, 0);
    match("[^A-Z\\d]+", "aZ5--b", 1, 3, 2);
    match("[a-z]\\w+\\s+\\(\\+\\)", "A_4\t (+)", 1, 0, 8);
    assert(!regex_first("[a-z]", "A", 1, 0, &start, &span));
    assert(!regex_first(".", "\n", 1, 0, &start, &span));

    const char *bad[] = { "(", ")", "[", "[]", "[^]", "[z-a]", "[a-", "[a-\\w]", "\\",
        "\\1", "(?=a)", "a**", "*a", "a+?", "^+", "a{", "a{}", "a{,2}", "a{2,1}", "a{3,2x}",
        "a{65535}", "a{9999999999999}", "\x80", "(((((((((((a)))))))))))" };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) assert(!regex_validate(bad[i], &groups));
    char run[4096];
    memset(run, 'a', sizeof run);
    assert(regex_first("^a+$", run, sizeof run, 0, &start, &span) == 1 && span == sizeof run);
    assert(regex_first("(a)*", run, sizeof run, 0, &start, &span) == -1);
    assert(regex_first("^(a|aa)*b", run, 32, 0, &start, &span) == -1);
    assert(regex_first("a+b", run, sizeof run, 0, &start, &span) == -1);
    return 0;
}
