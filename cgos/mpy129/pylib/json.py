# The json module, as CPython's. Reading a text and writing a string are in C (modjson.c, _json).
import _json

class JSONDecodeError(ValueError):
    def __init__(self, msg, doc, pos):
        self.msg, self.doc, self.pos = msg, doc, pos
        self.lineno = doc.count("\n", 0, pos) + 1
        self.colno = pos - doc.rfind("\n", 0, pos)
        super().__init__("%s: line %d column %d (char %d)" % (msg, self.lineno, self.colno, pos))

def loads(s, *, object_hook=None, object_pairs_hook=None):
    if isinstance(s, (bytes, bytearray)):
        s = str(s, "utf-8")
    elif not isinstance(s, str):
        raise TypeError("the JSON object must be str, bytes or bytearray, not " + type(s).__name__)
    return _json.loads(s, JSONDecodeError, object_hook, object_pairs_hook)

def load(fp, *, object_hook=None, object_pairs_hook=None):
    return loads(fp.read(), object_hook=object_hook, object_pairs_hook=object_pairs_hook)

def dumps(obj, *, skipkeys=False, ensure_ascii=True, check_circular=True, allow_nan=True, indent=None,
          separators=None, default=None, sort_keys=False):
    if isinstance(indent, int):
        indent = " " * indent
    comma, colon = separators or ("," if indent is not None else ", ", ": ")
    quote = _json.quote
    out = []
    add = out.append
    inside = []

    def plain(o):
        if o is None:
            return "null"
        if o is True:
            return "true"
        if o is False:
            return "false"
        if isinstance(o, int):
            return str(int(o))
        if isinstance(o, float):
            o = float(o)
            if o - o == 0:
                return repr(o)
            if not allow_nan:
                raise ValueError("Out of range float values are not JSON compliant: " + repr(o))
            return "NaN" if o != o else "Infinity" if o > 0 else "-Infinity"

    def write(o, pad):
        if isinstance(o, str):
            add(quote(o, ensure_ascii))
            return
        s = plain(o)
        if s is not None:
            add(s)
            return
        isdict = isinstance(o, dict)
        islist = isinstance(o, (list, tuple))
        if not (isdict or islist) and default is None:
            raise TypeError("Object of type %s is not JSON serializable" % type(o).__name__)
        if check_circular:
            if id(o) in inside:
                raise ValueError("Circular reference detected")
            inside.append(id(o))
        if not (isdict or islist):
            write(default(o), pad)
        else:
            add("{" if isdict else "[")
            inner = sep = ""
            if indent is not None:
                inner = pad + indent
                sep = "\n" + inner
            first = True
            items = o.items() if isdict else o
            if isdict and sort_keys:
                items = sorted(items, key=lambda p: p[0])
            for v in items:
                if isdict:
                    k, v = v
                    if not isinstance(k, str):
                        s = plain(k)
                        if s is None:
                            if skipkeys:
                                continue
                            raise TypeError("keys must be str, int, float, bool or None, not " + type(k).__name__)
                        k = s
                if not first:
                    add(comma)
                first = False
                if sep:
                    add(sep)
                if isdict:
                    add(quote(k, ensure_ascii))
                    add(colon)
                write(v, inner)
            if not first and indent is not None:
                add("\n" + pad)
            add("}" if isdict else "]")
        if check_circular:
            inside.pop()

    write(obj, "")
    return "".join(out)

def dump(obj, fp, **options):
    fp.write(dumps(obj, **options))
