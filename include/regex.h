#ifndef REGEX_H
#define REGEX_H

#include <stddef.h>

/*
 * regex_match returns 1 if `pattern` matches somewhere in `text`, else 0.
 *
 * Supported syntax at this stage:
 *   literal   .   *   +   ?   ^   $   \x
 *   [abc]  [^abc]  [a-z]  \d  \w  \s
 */
int regex_match(const char *pattern, const char *text);

/*
 * Validate a pattern before matching.
 * Returns 1 if the pattern is well-formed, 0 if it is malformed.
 * On failure, a human-readable message is written to errbuf (if non-NULL).
 *
 * Detects: unclosed character class, trailing backslash, a quantifier with
 * no atom, and consecutive quantifiers.
 */
int regex_check(const char *pattern, char *errbuf, size_t errlen);

#endif /* REGEX_H */
