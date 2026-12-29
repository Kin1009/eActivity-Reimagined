# CG100+: itertools, as Python's
def count(start=0, step=1):
    while 1:
        yield start
        start += step

def cycle(it):
    l = []
    for x in it:
        yield x
        l.append(x)
    while l:
        for x in l:
            yield x

def repeat(x, times=None):
    if times is None:
        while 1:
            yield x
    for i in range(times):
        yield x

class chain:
    def __init__(self, *its):
        self._g = self._all(its)
    @staticmethod
    def _all(its):
        for i in its:
            for x in i:
                yield x
    @classmethod
    def from_iterable(cls, its):
        c = cls()
        c._g = cls._all(its)
        return c
    def __iter__(self):
        return self._g
    def __next__(self):
        return next(self._g)

def islice(it, a, *b):
    i, stop, step = (0, a, 1) if not b else (a or 0, b[0], b[1] or 1 if len(b) > 1 else 1)
    n = 0
    if stop is not None and i >= stop:
        return
    for x in it:
        if n == i:
            yield x
            i += step
        n += 1
        if stop is not None and (n >= stop or i >= stop):
            return

def accumulate(it, func=None, initial=None):
    t = initial
    first = initial is None
    if not first:
        yield t
    for x in it:
        if first:
            t = x
            first = False
        else:
            t = func(t, x) if func else t + x
        yield t

def takewhile(f, it):
    for x in it:
        if not f(x):
            return
        yield x

def dropwhile(f, it):
    drop = True
    for x in it:
        if drop and f(x):
            continue
        drop = False
        yield x

def filterfalse(f, it):
    for x in it:
        if not (f(x) if f else x):
            yield x

def starmap(f, it):
    for a in it:
        yield f(*a)

def compress(data, sel):
    for x, s in zip(data, sel):
        if s:
            yield x

def pairwise(it):
    first = True
    for x in it:
        if not first:
            yield (a, x)
        a = x
        first = False

def zip_longest(*its, fillvalue=None):
    its = [iter(i) for i in its]
    left = len(its)
    end = object()
    while left:
        r = []
        for k in range(len(its)):
            x = end if its[k] is None else next(its[k], end)
            if x is end:
                if its[k] is not None:
                    its[k] = None
                    left -= 1
                x = fillvalue
            r.append(x)
        if left:
            yield tuple(r)

def groupby(it, key=None):
    # (each group is a list of its own: it stays when the next one comes)
    g = None
    for x in it:
        k = key(x) if key else x
        if g is not None and k == was:
            g.append(x)
            continue
        if g is not None:
            yield (was, iter(g))
        g = [x]
        was = k
    if g is not None:
        yield (was, iter(g))

def tee(it, n=2):
    it = iter(it)
    q = [[] for i in range(n)]
    def one(m):
        while 1:
            if not m:
                try:
                    x = next(it)
                except StopIteration:
                    return
                for o in q:
                    o.append(x)
            yield m.pop(0)
    return tuple([one(m) for m in q])

def product(*its, repeat=1):
    p = [tuple(i) for i in its] * repeat
    n = len(p)
    if not all(p):
        return
    i = [0] * n
    while 1:
        yield tuple([p[k][i[k]] for k in range(n)])
        k = n - 1
        while k >= 0 and i[k] == len(p[k]) - 1:
            i[k] = 0
            k -= 1
        if k < 0:
            return
        i[k] += 1

def permutations(it, r=None):
    p = tuple(it)
    n = len(p)
    r = n if r is None else r
    if r > n:
        return
    i = list(range(n))
    c = list(range(n, n - r, -1))
    yield tuple([p[k] for k in i[:r]])
    while 1:
        for k in range(r - 1, -1, -1):
            c[k] -= 1
            if c[k]:
                j = n - c[k]
                i[k], i[j] = i[j], i[k]
                yield tuple([p[m] for m in i[:r]])
                break
            i = i[:k] + i[k + 1:] + [i[k]]
            c[k] = n - k
        else:
            return

def combinations(it, r):
    p = tuple(it)
    n = len(p)
    if r > n:
        return
    i = list(range(r))
    while 1:
        yield tuple([p[k] for k in i])
        k = r - 1
        while k >= 0 and i[k] == k + n - r:
            k -= 1
        if k < 0:
            return
        i[k] += 1
        for j in range(k + 1, r):
            i[j] = i[j - 1] + 1

def combinations_with_replacement(it, r):
    p = tuple(it)
    n = len(p)
    if not n and r:
        return
    i = [0] * r
    while 1:
        yield tuple([p[k] for k in i])
        k = r - 1
        while k >= 0 and i[k] == n - 1:
            k -= 1
        if k < 0:
            return
        i[k:] = [i[k] + 1] * (r - k)
