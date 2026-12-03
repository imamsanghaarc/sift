#ifndef REGEX_H
#define REGEX_H

/*
 * Phase 1 warm-up API.
 *
 * regex_match returns 1 if `pattern` matches somewhere in `text`, else 0.
 * Supported at this stage: literals, '.', '*', '^' and '$'.
 *
 * This API is deliberately tiny. Phase 4 replaces it with a compiled
 * Regex object (regex_compile / regex_free / regex_search).
 */
int regex_match(const char *pattern, const char *text);

#endif /* REGEX_H */
