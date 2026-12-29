# CG100+: fractions, as Python's: Fraction(3, 4), Fraction("0.75"), Fraction(0.5) and all that is done with them
from math import frexp

def _gcd(a, b):
    while b:
        a, b = b, a % b
    return abs(a)

def _parts(x):
    # an exact numerator and denominator, or None
    if isinstance(x, Fraction):
        return x.numerator, x.denominator
    if isinstance(x, int):
        return int(x), 1
    return None

def _float(x):
    if x != x:
        raise ValueError("cannot convert NaN to integer ratio")
    if x - x != 0:
        raise OverflowError("cannot convert Infinity to integer ratio")
    m, e = frexp(x)
    n = int(m * 9007199254740992.0)
    e -= 53
    return (n << e, 1) if e > 0 else (n, 1 << -e)

def _text(t):
    s = t.strip()
    try:
        if "/" in s:
            a, b = s.split("/")
            if a != a.strip() or b != b.strip() or b[:1] in "+-":
                raise ValueError
            return int(a), int(b)
        k = 0
        for c in "eE":
            if c in s:
                s, p = s.split(c)
                k = int(p)
        if "." in s:
            a, b = s.split(".")
            if b and not b.isdigit() or not a + b:
                raise ValueError
            k -= len(b)
            s = a + b
        n = int(s)
        return (n * 10 ** k, 1) if k >= 0 else (n, 10 ** -k)
    except ValueError:
        raise ValueError("Invalid literal for Fraction: %r" % t)

class Fraction:
    def __init__(self, numerator=0, denominator=None):
        a = numerator
        if denominator is None:
            if isinstance(a, str):
                n, d = _text(a)
            elif isinstance(a, float):
                n, d = _float(a)
            else:
                p = _parts(a)
                if p is None:
                    raise TypeError("argument should be a string or a Rational instance")
                n, d = p
        else:
            p = _parts(a)
            q = _parts(denominator)
            if p is None or q is None:
                raise TypeError("both arguments should be Rational instances")
            n = p[0] * q[1]
            d = p[1] * q[0]
        if d == 0:
            raise ZeroDivisionError("Fraction(%d, 0)" % n)
        g = _gcd(n, d)
        if d < 0:
            g = -g
        self.numerator = n // g
        self.denominator = d // g
    @staticmethod
    def from_float(x):
        return Fraction(x)
    def limit_denominator(self, max_denominator=1000000):
        if max_denominator < 1:
            raise ValueError("max_denominator should be at least 1")
        if self.denominator <= max_denominator:
            return Fraction(self)
        p0, q0, p1, q1 = 0, 1, 1, 0
        n, d = self.numerator, self.denominator
        while 1:
            a = n // d
            q2 = q0 + a * q1
            if q2 > max_denominator:
                break
            p0, q0, p1, q1 = p1, q1, p0 + a * p1, q2
            n, d = d, n - a * d
        k = (max_denominator - q0) // q1
        x = Fraction(p0 + k * p1, q0 + k * q1)
        y = Fraction(p1, q1)
        return y if abs(y - self) <= abs(x - self) else x
    def as_integer_ratio(self):
        return self.numerator, self.denominator
    def is_integer(self):
        return self.denominator == 1
    def __repr__(self):
        return "Fraction(%d, %d)" % (self.numerator, self.denominator)
    def __str__(self):
        return "%d/%d" % (self.numerator, self.denominator) if self.denominator != 1 else str(self.numerator)
    def __hash__(self):
        return hash(self.numerator) if self.denominator == 1 else hash((self.numerator, self.denominator))
    def __bool__(self):
        return self.numerator != 0
    def __float__(self):
        n, d = self.numerator, self.denominator
        k = 0
        # (both short enough for a decimal; the places cut do not count)
        while abs(n) >> k >= 1 << 1000 or d >> k >= 1 << 1000:
            k += 100
        return (n >> k) / (d >> k)
    def __int__(self):
        return -(-self.numerator // self.denominator) if self.numerator < 0 else self.numerator // self.denominator
    def __floor__(self):
        return self.numerator // self.denominator
    def __ceil__(self):
        return -(-self.numerator // self.denominator)
    def __round__(self, k=None):
        if k is not None:
            return Fraction(round(self * 10 ** k), 1) / 10 ** k
        f, r = divmod(self.numerator, self.denominator)
        r *= 2
        return f + 1 if r > self.denominator or r == self.denominator and f % 2 else f
    def __neg__(self):
        return Fraction(-self.numerator, self.denominator)
    def __pos__(self):
        return Fraction(self)
    def __abs__(self):
        return Fraction(abs(self.numerator), self.denominator)
    def _do(self, o, f, back=False):
        # f(a, b, c, d) for a/b and c/d; a decimal makes it a decimal
        if isinstance(o, float):
            x = float(self)
            return f(o, 1, x, 1, True) if back else f(x, 1, o, 1, True)
        p = _parts(o)
        if p is None:
            return NotImplemented
        q = (self.numerator, self.denominator)
        return f(*(p + q if back else q + p))
    def __add__(self, o):
        return self._do(o, _add)
    def __radd__(self, o):
        return self._do(o, _add, True)
    def __sub__(self, o):
        return self._do(o, _sub)
    def __rsub__(self, o):
        return self._do(o, _sub, True)
    def __mul__(self, o):
        return self._do(o, _mul)
    def __rmul__(self, o):
        return self._do(o, _mul, True)
    def __truediv__(self, o):
        return self._do(o, _div)
    def __rtruediv__(self, o):
        return self._do(o, _div, True)
    def __floordiv__(self, o):
        return self._do(o, _floor)
    def __rfloordiv__(self, o):
        return self._do(o, _floor, True)
    def __mod__(self, o):
        return self._do(o, _mod)
    def __rmod__(self, o):
        return self._do(o, _mod, True)
    def __divmod__(self, o):
        return self // o, self % o
    def __pow__(self, o):
        p = _parts(o)
        if p is None or p[1] != 1:
            return float(self) ** float(o)
        n, d = self.numerator, self.denominator
        k = p[0]
        return Fraction(n ** k, d ** k) if k >= 0 else Fraction(d ** -k, n ** -k)
    def __rpow__(self, o):
        if self.denominator == 1:
            return o ** self.numerator
        return o ** float(self)
    def _cmp(self, o):
        if isinstance(o, float):
            if o != o:
                return None
            if o - o != 0:
                return -1 if o > 0 else 1
            o = Fraction(o)
        p = _parts(o)
        if p is None:
            raise TypeError("unsupported types for comparison: 'Fraction', '%s'" % type(o).__name__)
        x = self.numerator * p[1] - p[0] * self.denominator
        return (x > 0) - (x < 0)
    def __eq__(self, o):
        return isinstance(o, (int, float, Fraction)) and self._cmp(o) == 0
    def __lt__(self, o):
        return self._cmp(o) == -1
    def __gt__(self, o):
        return self._cmp(o) == 1
    def __le__(self, o):
        return self._cmp(o) in (-1, 0)
    def __ge__(self, o):
        return self._cmp(o) in (0, 1)

def _add(a, b, c, d, f=False):
    return a + c if f else Fraction(a * d + c * b, b * d)
def _sub(a, b, c, d, f=False):
    return a - c if f else Fraction(a * d - c * b, b * d)
def _mul(a, b, c, d, f=False):
    return a * c if f else Fraction(a * c, b * d)
def _div(a, b, c, d, f=False):
    return a / c if f else Fraction(a * d, b * c)
def _floor(a, b, c, d, f=False):
    return a // c if f else a * d // (b * c)
def _mod(a, b, c, d, f=False):
    return a % c if f else Fraction(a * d % (c * b), b * d)
