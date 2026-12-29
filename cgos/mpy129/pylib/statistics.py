# CG100+: statistics, as Python's: the averages and spreads of a list, and the normal distribution
from math import sqrt, exp, log, pi, erf
from collections import namedtuple

class StatisticsError(ValueError):
    pass

def _sum(d):
    # whole numbers as they are; decimals without a rounding on the way (Shewchuk's partial sums)
    p = []
    n = 0
    for x in d:
        if not isinstance(x, float):
            n += x
            continue
        i = 0
        for y in p:
            if abs(x) < abs(y):
                x, y = y, x
            h = x + y
            l = y - (h - x)
            if l:
                p[i] = l
                i += 1
            x = h
        p[i:] = [x]
    if not p:
        return n
    if n:
        return _sum(p + [float(n)])
    # (as fsum: the last place right)
    h = p.pop()
    l = 0.0
    while p:
        x = h
        y = p.pop()
        h = x + y
        l = y - (h - x)
        if l:
            break
    if p and (l < 0 and p[-1] < 0 or l > 0 and p[-1] > 0):
        y = l * 2
        x = h + y
        if y == x - h:
            h = x
    return h

def _div(a, b):
    return a // b if isinstance(a, int) and isinstance(b, int) and a % b == 0 else a / b

def _data(d, k, f):
    d = list(d)
    if len(d) < k:
        raise StatisticsError(f + (" requires at least one data point" if k == 1 else " requires at least two data points"))
    return d

def mean(data):
    d = _data(data, 1, "mean")
    return _div(_sum(d), len(d))

def fmean(data, weights=None):
    d = _data(data, 1, "fmean")
    if weights is None:
        return _sum(d) / len(d)
    w = list(weights)
    if len(w) != len(d):
        raise StatisticsError("data and weights must be the same length")
    return _sum([a * b for a, b in zip(d, w)]) / _sum(w)

def geometric_mean(data):
    d = _data(data, 1, "geometric_mean")
    if min(d) <= 0:
        raise StatisticsError("geometric mean requires a non-empty dataset containing positive numbers")
    return exp(_sum([log(x) for x in d]) / len(d))

def harmonic_mean(data):
    d = _data(data, 1, "harmonic_mean")
    if min(d) < 0:
        raise StatisticsError("harmonic mean does not support negative values")
    return 0 if 0 in d else len(d) / _sum([1 / x for x in d])

def median_low(data):
    d = sorted(_data(data, 1, "median"))
    return d[(len(d) - 1) // 2]

def median_high(data):
    d = sorted(_data(data, 1, "median"))
    return d[len(d) // 2]

def median(data):
    d = sorted(_data(data, 1, "median"))
    n = len(d)
    return d[n // 2] if n % 2 else (d[n // 2 - 1] + d[n // 2]) / 2

def multimode(data):
    k = []
    c = []
    for x in data:
        if x in k:
            c[k.index(x)] += 1
        else:
            k.append(x)
            c.append(1)
    m = max(c) if c else 0
    return [x for x, n in zip(k, c) if n == m]

def mode(data):
    m = multimode(data)
    if not m:
        raise StatisticsError("no mode for empty data")
    return m[0]

def _var(d, f, m):
    n = len(d)
    k = n - 1 if f == "variance" or f == "stdev" else n
    if m is None and all([isinstance(x, int) for x in d]):
        return _div(n * sum([x * x for x in d]) - sum(d) ** 2, n * k)
    c = mean(d) if m is None else m
    s = _sum([(x - c) ** 2 for x in d])
    if m is None:
        s -= _sum([x - c for x in d]) ** 2 / n
    return _div(s, k)

def variance(data, xbar=None):
    return _var(_data(data, 2, "variance"), "variance", xbar)

def pvariance(data, mu=None):
    return _var(_data(data, 1, "pvariance"), "pvariance", mu)

def stdev(data, xbar=None):
    return sqrt(_var(_data(data, 2, "stdev"), "stdev", xbar))

def pstdev(data, mu=None):
    return sqrt(_var(_data(data, 1, "pstdev"), "pstdev", mu))

def quantiles(data, n=4, method="exclusive"):
    if n < 1:
        raise StatisticsError("n must be at least 1")
    d = sorted(_data(data, 2, "quantiles"))
    k = len(d)
    r = []
    for i in range(1, n):
        if method == "inclusive":
            j, a = divmod(i * (k - 1), n)
            r.append((d[j] * (n - a) + d[j + 1] * a) / n)
        elif method == "exclusive":
            j = i * (k + 1) // n
            j = 1 if j < 1 else k - 1 if j > k - 1 else j
            a = i * (k + 1) - j * n
            r.append((d[j - 1] * (n - a) + d[j] * a) / n)
        else:
            raise ValueError("Unknown method: %r" % method)
    return r

def _xy(x, y, f):
    x = list(x)
    y = list(y)
    if len(x) != len(y):
        raise StatisticsError(f + " requires that both inputs have same number of data points")
    if len(x) < 2:
        raise StatisticsError(f + " requires at least two data points")
    a = _sum(x) / len(x)
    b = _sum(y) / len(y)
    return (_sum([(p - a) * (q - b) for p, q in zip(x, y)]), _sum([(p - a) ** 2 for p in x]),
        _sum([(q - b) ** 2 for q in y]), a, b, len(x))

def covariance(x, y):
    s = _xy(x, y, "covariance")
    return s[0] / (s[5] - 1)

def correlation(x, y):
    s = _xy(x, y, "correlation")
    if not s[1] or not s[2]:
        raise StatisticsError("at least one of the inputs is constant")
    return s[0] / sqrt(s[1] * s[2])

LinearRegression = namedtuple("LinearRegression", ("slope", "intercept"))

def linear_regression(x, y):
    s = _xy(x, y, "linear regression")
    if not s[1]:
        raise StatisticsError("x is constant")
    m = s[0] / s[1]
    return LinearRegression(m, s[4] - m * s[3])

class NormalDist:
    def __init__(self, mu=0.0, sigma=1.0):
        if sigma < 0:
            raise StatisticsError("sigma must be non-negative")
        self.mean = float(mu)
        self.stdev = float(sigma)
    @property
    def variance(self):
        return self.stdev ** 2
    def __repr__(self):
        return "NormalDist(mu=%r, sigma=%r)" % (self.mean, self.stdev)
    def pdf(self, x):
        return exp(-((x - self.mean) / self.stdev) ** 2 / 2) / (self.stdev * sqrt(2 * pi))
    def cdf(self, x):
        return (1 + erf((x - self.mean) / (self.stdev * sqrt(2)))) / 2
    def zscore(self, x):
        return (x - self.mean) / self.stdev
    def inv_cdf(self, p):
        if not 0 < p < 1:
            raise StatisticsError("p must be in the range 0.0 < p < 1.0")
        if p == 0.5:
            return self.mean
        a = -40.0
        b = 40.0
        while 1:
            m = (a + b) / 2
            if m == a or m == b:
                break
            # (each tail from its own side)
            if (1 + erf(m / sqrt(2))) / 2 < p:
                a = m
            else:
                b = m
        return self.mean + self.stdev * m
