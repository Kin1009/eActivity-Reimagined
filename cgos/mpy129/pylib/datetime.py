# CG100+: datetime, as Python's: date, time, datetime, timedelta (no time zones)
import time as _t

MINYEAR = 1
MAXYEAR = 9999
_M = ("January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December")
_D = ("Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday")

def _leap(y):
    return y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)
def _days(y, m):
    return 29 if m == 2 and _leap(y) else (31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)[m - 1]
def _before(y, m=1):
    y -= 1
    n = y * 365 + y // 4 - y // 100 + y // 400
    for k in range(1, m):
        n += _days(y + 1, k)
    return n
def _whole(*a):
    for x in a:
        if not isinstance(x, int):
            raise TypeError("'%s' object cannot be interpreted as an integer" % type(x).__name__)
def _date(y, m, d):
    _whole(y, m, d)
    if not 1 <= y <= 9999:
        raise ValueError("year %d is out of range" % y)
    if not 1 <= m <= 12:
        raise ValueError("month must be in 1..12")
    if not 1 <= d <= _days(y, m):
        raise ValueError("day is out of range for month")
def _time(h, m, s, u):
    _whole(h, m, s, u)
    if not 0 <= h < 24:
        raise ValueError("hour must be in 0..23")
    if not 0 <= m < 60:
        raise ValueError("minute must be in 0..59")
    if not 0 <= s < 60:
        raise ValueError("second must be in 0..59")
    if not 0 <= u < 1000000:
        raise ValueError("microsecond must be in 0..999999")
def _hms(h, m, s, u):
    return "%02d:%02d:%02d" % (h, m, s) + (".%06d" % u if u else "")
def _ints(t, seps):
    # "2026-12-23": its numbers
    try:
        r = []
        i = 0
        for n, sep in seps:
            p = t[i:i + n]
            if len(p) != n or not p.isdigit() or t[i + n:i + n + 1] != sep and (sep or i + n != len(t)):
                raise ValueError
            r.append(int(p))
            i += n + 1
        return r
    except ValueError:
        raise ValueError("Invalid isoformat string: %r" % t)
def _strf(f, y, mo, d, h, mi, s, u):
    n = _before(y, mo) + d
    w = (n + 6) % 7
    j = n - _before(y)
    out = ""
    i = 0
    while i < len(f):
        c = f[i]
        i += 1
        if c != "%" or i == len(f):
            out += c
            continue
        c = f[i]
        i += 1
        out += {"Y": "%d" % y, "m": "%02d" % mo, "d": "%02d" % d, "H": "%02d" % h, "M": "%02d" % mi, "S": "%02d" % s, "f": "%06d" % u,
            "y": "%02d" % (y % 100), "B": _M[mo - 1], "b": _M[mo - 1][:3], "A": _D[w], "a": _D[w][:3], "j": "%03d" % j,
            "I": "%02d" % ((h + 11) % 12 + 1), "p": "AM" if h < 12 else "PM", "w": "%d" % ((w + 1) % 7), "u": "%d" % (w + 1),
            "e": "%2d" % d, "F": "%d-%02d-%02d" % (y, mo, d), "T": "%02d:%02d:%02d" % (h, mi, s), "%": "%",
            "x": "%02d/%02d/%02d" % (mo, d, y % 100), "X": "%02d:%02d:%02d" % (h, mi, s),
            "c": "%s %s %2d %02d:%02d:%02d %d" % (_D[w][:3], _M[mo - 1][:3], d, h, mi, s, y)}.get(c, "%" + c)
    return out

class _Ordered:
    def _cmp(self, o, op):
        if type(self) is not type(o):
            raise TypeError("'%s' not supported between instances of '%s' and '%s'" % (op, type(self).__name__, type(o).__name__))
        a = self._key()
        b = o._key()
        return (a > b) - (a < b)
    def __eq__(self, o):
        return type(self) is type(o) and self._key() == o._key()
    def __hash__(self):
        return hash(self._key())
    def __lt__(self, o):
        return self._cmp(o, "<") < 0
    def __gt__(self, o):
        return self._cmp(o, ">") > 0
    def __le__(self, o):
        return self._cmp(o, "<=") <= 0
    def __ge__(self, o):
        return self._cmp(o, ">=") >= 0

class timedelta(_Ordered):
    def __init__(self, days=0, seconds=0, microseconds=0, milliseconds=0, minutes=0, hours=0, weeks=0):
        d = days + weeks * 7
        s = seconds + minutes * 60 + hours * 3600
        u = microseconds + milliseconds * 1000
        if isinstance(d, float):
            n = int(d)
            s += (d - n) * 86400
            d = n
        if isinstance(s, float):
            n = int(s)
            u += (s - n) * 1000000
            s = n
        self._set(((d * 86400 + s) * 1000000) + round(u))
    def _set(self, u):
        self._u = u
        s, self.microseconds = divmod(u, 1000000)
        self.days, self.seconds = divmod(s, 86400)
        if abs(self.days) > 999999999:
            raise OverflowError("days=%d; must have magnitude <= 999999999" % self.days)
        return self
    def _key(self):
        return self._u
    def total_seconds(self):
        return self._u / 1000000
    def __repr__(self):
        p = [n + "=%d" % v for n, v in (("days", self.days), ("seconds", self.seconds), ("microseconds", self.microseconds)) if v]
        return "datetime.timedelta(%s)" % (", ".join(p) or "0")
    def __str__(self):
        s = self.seconds
        t = "%d:%02d:%02d" % (s // 3600, s // 60 % 60, s % 60) + (".%06d" % self.microseconds if self.microseconds else "")
        return "%d day%s, " % (self.days, "" if abs(self.days) == 1 else "s") + t if self.days else t
    def __bool__(self):
        return self._u != 0
    def __add__(self, o):
        return _delta(self._u + o._u) if isinstance(o, timedelta) else NotImplemented
    def __sub__(self, o):
        return _delta(self._u - o._u) if isinstance(o, timedelta) else NotImplemented
    def __neg__(self):
        return _delta(-self._u)
    def __pos__(self):
        return self
    def __abs__(self):
        return _delta(abs(self._u))
    def __mul__(self, k):
        return _delta(round(self._u * k)) if isinstance(k, (int, float)) else NotImplemented
    __rmul__ = __mul__
    def __truediv__(self, o):
        return self._u / o._u if isinstance(o, timedelta) else _delta(round(self._u / o))
    def __floordiv__(self, o):
        return self._u // o._u if isinstance(o, timedelta) else _delta(self._u // o)
    def __mod__(self, o):
        return _delta(self._u % o._u)
def _delta(u):
    return timedelta()._set(u)

class date(_Ordered):
    def __init__(self, year, month, day):
        _date(year, month, day)
        self.year = year
        self.month = month
        self.day = day
    @classmethod
    def today(cls):
        return cls(*_t.localtime()[:3])
    @classmethod
    def fromordinal(cls, n):
        if not 1 <= n <= 3652059:
            raise ValueError("ordinal must be in 1..3652059")
        y = n // 366 + 1
        while _before(y + 1) < n:
            y += 1
        m = 1
        while _before(y, m) + _days(y, m) < n:
            m += 1
        return cls(y, m, n - _before(y, m))
    @classmethod
    def fromisoformat(cls, t):
        return cls(*_ints(t, ((4, "-"), (2, "-"), (2, ""))))
    @classmethod
    def fromtimestamp(cls, t):
        return cls(*_t.localtime(int(t))[:3])
    def _key(self):
        return (self.year, self.month, self.day)
    def toordinal(self):
        return _before(self.year, self.month) + self.day
    def weekday(self):
        return (self.toordinal() + 6) % 7
    def isoweekday(self):
        return self.weekday() + 1
    def isocalendar(self):
        y = self.year
        n = self.toordinal()
        w = self.weekday()
        t = n - w + 3
        if t > _before(y + 1):
            y += 1
        elif t <= _before(y):
            y -= 1
        return (y, (t - _before(y) - 1) // 7 + 1, w + 1)
    def isoformat(self):
        return "%04d-%02d-%02d" % (self.year, self.month, self.day)
    def ctime(self):
        return self.strftime("%c")
    def strftime(self, f):
        return _strf(f, self.year, self.month, self.day, 0, 0, 0, 0)
    def timetuple(self):
        return _t.localtime(_t.mktime((self.year, self.month, self.day, 0, 0, 0, 0, 0, -1)))
    def replace(self, year=None, month=None, day=None):
        return type(self)(year or self.year, month or self.month, day or self.day)
    def __repr__(self):
        return "datetime.date(%d, %d, %d)" % (self.year, self.month, self.day)
    def __str__(self):
        return self.isoformat()
    def __add__(self, o):
        if not isinstance(o, timedelta):
            return NotImplemented
        n = self.toordinal() + o.days
        if not 1 <= n <= 3652059:
            raise OverflowError("date value out of range")
        return date.fromordinal(n)
    __radd__ = __add__
    def __sub__(self, o):
        if isinstance(o, timedelta):
            return self + timedelta(-o.days)
        if type(o) is date:
            return timedelta(self.toordinal() - o.toordinal())
        return NotImplemented

class time(_Ordered):
    def __init__(self, hour=0, minute=0, second=0, microsecond=0):
        _time(hour, minute, second, microsecond)
        self.hour = hour
        self.minute = minute
        self.second = second
        self.microsecond = microsecond
    @classmethod
    def fromisoformat(cls, t):
        return cls(*_ints(t, ((2, ":"), (2, ":"), (2, ""))[:3] if len(t) > 5 else ((2, ":"), (2, ""))))
    def _key(self):
        return (self.hour, self.minute, self.second, self.microsecond)
    def isoformat(self):
        return _hms(*self._key())
    def strftime(self, f):
        return _strf(f, 1900, 1, 1, *self._key())
    def replace(self, hour=None, minute=None, second=None, microsecond=None):
        return time(*[a if b is None else b for a, b in zip(self._key(), (hour, minute, second, microsecond))])
    def __repr__(self):
        k = self._key()
        n = 4 if k[3] else 3 if k[2] else 2
        return "datetime.time(%s)" % ", ".join([str(x) for x in k[:n]])
    def __str__(self):
        return self.isoformat()

class datetime(date):
    def __init__(self, year, month, day, hour=0, minute=0, second=0, microsecond=0):
        _date(year, month, day)
        _time(hour, minute, second, microsecond)
        self.year = year
        self.month = month
        self.day = day
        self.hour = hour
        self.minute = minute
        self.second = second
        self.microsecond = microsecond
    @classmethod
    def now(cls):
        return cls.fromtimestamp(_t.time())
    @classmethod
    def today(cls):
        return cls.now()
    @classmethod
    def fromtimestamp(cls, t):
        n = int(t // 1)
        u = round((t - n) * 1000000)
        if u == 1000000:
            n += 1
            u = 0
        return cls(*(tuple(_t.localtime(n)[:6]) + (u,)))
    @classmethod
    def fromordinal(cls, n):
        d = date.fromordinal(n)
        return cls(d.year, d.month, d.day)
    @classmethod
    def combine(cls, d, t):
        return cls(*(d._key()[:3] + t._key()))
    @classmethod
    def fromisoformat(cls, t):
        if len(t) == 10:
            return cls(*_ints(t, ((4, "-"), (2, "-"), (2, ""))))
        s = t[:10] + " " + t[11:]
        n = ((4, "-"), (2, "-"), (2, " "), (2, ":"), (2, ":"), (2, ""))
        return cls(*_ints(s, n if len(t) > 16 else n[:4] + ((2, ""),)))
    @classmethod
    def strptime(cls, t, f):
        v = {"Y": 1900, "m": 1, "d": 1, "H": 0, "M": 0, "S": 0, "f": 0}
        bad = ValueError("time data %r does not match format %r" % (t, f))
        i = k = 0
        pm = None
        while k < len(f):
            c = f[k]
            k += 1
            if c == "%" and k < len(f) and f[k] != "%":
                c = f[k]
                k += 1
                if c in "BbAa":
                    for j, w in enumerate(_M if c in "Bb" else _D):
                        w = w if c in "BA" else w[:3]
                        if t[i:i + len(w)].lower() == w.lower():
                            i += len(w)
                            if c in "Bb":
                                v["m"] = j + 1
                            break
                    else:
                        raise bad
                elif c == "p":
                    pm = t[i:i + 2].upper()
                    if pm not in ("AM", "PM"):
                        raise bad
                    i += 2
                elif c in "YmdHMSfyI":
                    m = {"Y": 4, "f": 6}.get(c, 2)
                    j = i
                    while j < len(t) and j - i < m and t[j].isdigit():
                        j += 1
                    if i == j or c == "Y" and j - i < 4:
                        raise bad
                    n = int(t[i:j])
                    if c == "f":
                        n *= 10 ** (6 - j + i)
                    if c == "y":
                        c = "Y"
                        n += 2000 if n < 69 else 1900
                    if c == "I":
                        c = "H"
                        pm = pm or "AM"
                    v[c] = n
                    i = j
                else:
                    raise ValueError("'%s' is a bad directive in format %r" % (c, f))
            else:
                if c == "%":
                    k += 1
                if c == " ":
                    if t[i:i + 1] != " ":
                        raise bad
                    while t[i:i + 1] == " ":
                        i += 1
                elif t[i:i + 1] == c:
                    i += 1
                else:
                    raise bad
        if i < len(t):
            raise ValueError("unconverted data remains: " + t[i:])
        if pm:
            v["H"] = v["H"] % 12 + (12 if pm == "PM" else 0)
        return cls(v["Y"], v["m"], v["d"], v["H"], v["M"], v["S"], v["f"])
    def _key(self):
        return (self.year, self.month, self.day, self.hour, self.minute, self.second, self.microsecond)
    def _us(self):
        return ((self.toordinal() * 24 + self.hour) * 3600 + self.minute * 60 + self.second) * 1000000 + self.microsecond
    def date(self):
        return date(self.year, self.month, self.day)
    def time(self):
        return time(self.hour, self.minute, self.second, self.microsecond)
    def timestamp(self):
        return (self._us() - 62135683200000000) / 1000000
    def timetuple(self):
        return _t.localtime(_t.mktime(self._key()[:6] + (0, 0, -1)))
    def isoformat(self, sep="T"):
        return "%04d-%02d-%02d" % self._key()[:3] + sep + _hms(*self._key()[3:])
    def strftime(self, f):
        return _strf(f, *self._key())
    def replace(self, year=None, month=None, day=None, hour=None, minute=None, second=None, microsecond=None):
        return datetime(*[a if b is None else b for a, b in zip(self._key(), (year, month, day, hour, minute, second, microsecond))])
    def __repr__(self):
        k = self._key()
        n = 7 if k[6] else 6 if k[5] else 5
        return "datetime.datetime(%s)" % ", ".join([str(x) for x in k[:n]])
    def __str__(self):
        return self.isoformat(" ")
    def __add__(self, o):
        return _at(self._us() + o._u) if isinstance(o, timedelta) else NotImplemented
    __radd__ = __add__
    def __sub__(self, o):
        if isinstance(o, timedelta):
            return _at(self._us() - o._u)
        return _delta(self._us() - o._us()) if isinstance(o, datetime) else NotImplemented
def _at(u):
    d, u = divmod(u, 86400000000)
    if not 1 <= d <= 3652059:
        raise OverflowError("date value out of range")
    x = date.fromordinal(d)
    s, u = divmod(u, 1000000)
    return datetime(x.year, x.month, x.day, s // 3600, s // 60 % 60, s % 60, u)

for _c in ((date, date(1, 1, 1), date(9999, 12, 31)), (time, time(), time(23, 59, 59, 999999)),
        (datetime, datetime(1, 1, 1), datetime(9999, 12, 31, 23, 59, 59, 999999))):
    _c[0].min = _c[1]
    _c[0].max = _c[2]
