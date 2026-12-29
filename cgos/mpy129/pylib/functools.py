# CG100+: functools, as Python's
_none = object()

def reduce(f, it, start=_none):
    it = iter(it)
    if start is _none:
        start = next(it, _none)
        if start is _none:
            raise TypeError("reduce() of empty iterable with no initial value")
    for x in it:
        start = f(start, x)
    return start

class partial:
    def __init__(self, func, *args, **keywords):
        self.func = func
        self.args = args
        self.keywords = keywords
    def __call__(self, *a, **k):
        d = dict(self.keywords)
        d.update(k)
        return self.func(*(self.args + a), **d)

def wraps(f):
    return lambda g: g

class _Cached:
    def __init__(self, f, n):
        self.__wrapped__ = f
        self._n = n
        self.cache_clear()
    def cache_clear(self):
        self._d = {}
        self._o = []
        self._h = self._m = 0
    def cache_info(self):
        return "CacheInfo(hits=%d, misses=%d, maxsize=%s, currsize=%d)" % (self._h, self._m, self._n, len(self._d))
    def __call__(self, *a, **k):
        q = (a, tuple(sorted(k.items()))) if k else a
        if q in self._d:
            self._h += 1
            if self._n is not None:
                self._o.remove(q)
                self._o.append(q)
            return self._d[q]
        r = self.__wrapped__(*a, **k)
        self._m += 1
        if self._n != 0:
            if self._n is not None:
                if q not in self._d:
                    self._o.append(q)
                if len(self._o) > self._n:
                    del self._d[self._o.pop(0)]
            self._d[q] = r
        return r

def lru_cache(maxsize=128, typed=False):
    if callable(maxsize):
        return _Cached(maxsize, 128)
    return lambda f: _Cached(f, maxsize)

def cache(f):
    return _Cached(f, None)

def cmp_to_key(cmp):
    class K:
        def __init__(self, x):
            self.obj = x
        def __lt__(self, o):
            return cmp(self.obj, o.obj) < 0
        def __gt__(self, o):
            return cmp(self.obj, o.obj) > 0
        def __eq__(self, o):
            return cmp(self.obj, o.obj) == 0
        def __le__(self, o):
            return cmp(self.obj, o.obj) <= 0
        def __ge__(self, o):
            return cmp(self.obj, o.obj) >= 0
    return K
