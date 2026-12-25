// The quicksort of the Microsoft C library KEH was linked with. It is not stable, so the order of combatants that
// compare equal (and with it every later dice roll) depends on doing exactly the same swaps.
#pragma once
#include <cstddef>
#include <utility>

namespace fod {

// cmp(a, b) returns <0, 0 or >0 like a qsort comparator.
template <class T, class Cmp>
void msQuicksort(T *a, ptrdiff_t lo, ptrdiff_t hi, Cmp cmp) {
	while (lo < hi) {
		ptrdiff_t i = hi + 1, j = lo;   // the pivot stays at lo until the partition is done
		for (;;) {
			do ++j; while (j < hi && cmp(a[j], a[lo]) <= 0);   // as the library: the last element is never tested here
			do --i; while (i > lo && cmp(a[i], a[lo]) >= 0);
			if (i <= j) break;
			std::swap(a[j], a[i]);
		}
		std::swap(a[lo], a[i]);
		if (i - lo < hi - i) {
			msQuicksort(a, lo, i - 1, cmp);
			lo = i + 1;
		} else {
			msQuicksort(a, i + 1, hi, cmp);
			hi = i - 1;
		}
	}
}

template <class T, class Cmp>
void msQsort(T *a, size_t n, Cmp cmp) {
	for (size_t i = 1; i < n; ++i)
		if (cmp(a[i - 1], a[i]) > 0) {   // a list already in order is left alone
			msQuicksort(a, 0, ptrdiff_t(n) - 1, cmp);
			return;
		}
}

} // namespace fod
