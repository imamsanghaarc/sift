/* Phase 7 - parser fuzzer.
 *
 * Feeds random byte patterns into regex_compile(). The parser must never
 * crash, hang, or leak on any input. Every compile result is freed (NULL is
 * safe to pass to regex_free).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "regex.h"

#define ITERATIONS 100000
#define MAX_PATTERN 64

static unsigned int rng_state;

static unsigned int rng_next(void)
{
    /* xorshift32 - fast, deterministic, good enough for fuzzing */
    unsigned int x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

int main(void)
{
    rng_state = (unsigned int)time(NULL);
    char buf[MAX_PATTERN + 1];
    int i;
    int accepted = 0;
    int rejected = 0;
    int crashes = 0;

    printf("fuzz_parse: %d iterations, seed=%u\n", ITERATIONS, rng_state);

    for (i = 0; i < ITERATIONS; i++) {
        int n = (int)(rng_next() % (MAX_PATTERN + 1));
        int j;
        char err[256];
        Regex *re;

        for (j = 0; j < n; j++)
            buf[j] = (char)(rng_next() & 0xFF);
        buf[n] = '\0';

        re = regex_compile(buf, err, sizeof err);
        if (re == NULL)
            rejected++;
        else
            accepted++;

        regex_free(re);   /* safe with NULL */

        /* If we got here without aborting, no crash. */
    }

    printf("fuzz_parse: accepted=%d rejected=%d crashes=%d\n",
           accepted, rejected, crashes);
    printf("fuzz_parse: done (no crashes)\n");
    return 0;
}
