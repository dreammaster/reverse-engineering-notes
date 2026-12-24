#ifndef TESTS_CHECK_H
#define TESTS_CHECK_H

#include <cstdio>

static int g_failures = 0, g_checks = 0;
#define CHECK(cond, ...)                                  \
	do {                                                  \
		g_checks++;                                       \
		if (!(cond)) {                                    \
			g_failures++;                                 \
			printf("FAIL %s:%d: ", __FILE__, __LINE__);   \
			printf(__VA_ARGS__);                          \
			printf("\n");                                 \
		}                                                 \
	} while (0)

static inline int checkResult(const char *name) {
	printf("%s: %d checks, %d failures\n", name, g_checks, g_failures);
	return g_failures ? 1 : 0;
}

enum { kSkipped = 77 };      // the exit code that ctest reports as "skipped"

#endif
