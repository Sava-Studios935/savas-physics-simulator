#!/usr/bin/env python3
"""Randomised cross-check of the C++ solver against sympy / numeric evaluation."""
import json, random, subprocess, sys, math, re
import sympy as sp
import numpy as np

CLI = "./build-nat/solve_cli"
x = sp.Symbol("x", real=True)
random.seed(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
N = int(sys.argv[2]) if len(sys.argv) > 2 else 300

def to_sympy(s):
    s = s.replace("^", "**")
    loc = {"x": x, "log2": lambda a: sp.log(a, 2), "log10": lambda a: sp.log(a, 10), "log": lambda a: sp.log(a, 10),
           "ln": sp.log, "sqrt": sp.sqrt, "abs": sp.Abs, "exp": sp.exp, "e": sp.E}
    return sp.sympify(s, locals=loc)

def run(prob):
    out = subprocess.run([CLI, "--dump", prob], capture_output=True, text=True, timeout=10).stdout.strip()
    return json.loads(out)

def split_rel(prob):
    m = re.search(r"(<=|>=|!=|<|>|=)", prob)
    op = m.group(1)
    l, r = prob[:m.start()], prob[m.end():]
    return l, op, r

def member(parts, v):
    for lo, hi, lc, hc in parts:
        a = lo is None or v > lo or (lc and v == lo)
        b = hi is None or v < hi or (hc and v == hi)
        if a and b:
            return True
    return False

def check(prob):
    res = run(prob)
    if not res["ok"]:
        return "unsupported", res["error"]
    l, op, r = split_rel(prob)
    f = to_sympy(l) - to_sympy(r)
    fn = sp.lambdify(x, f, "numpy")
    def ev(v):
        try:
            with np.errstate(all="ignore"):
                val = complex(fn(v))
            if abs(val.imag) > 1e-9 or not math.isfinite(val.real):
                return None
            return val.real
        except Exception:
            return None
    parts = res["parts"]
    if op in ("=", "!="):
        sols = []
        import signal
        def _h(sig, frm): raise TimeoutError()
        signal.signal(signal.SIGALRM, _h)
        signal.alarm(8)
        try:
            if f.is_polynomial(x):
                co = [float(c) for c in sp.Poly(f, x).all_coeffs()]
                S = sp.FiniteSet(*[float(r.real) for r in np.roots(co) if abs(r.imag) < 1e-7])
            else:
                S = sp.solveset(f, x, sp.S.Reals)
                if isinstance(S, sp.ConditionSet):
                    S = None
        except BaseException:
            S = None
        finally:
            signal.alarm(0)
        if op == "=":
            # every reported solution must satisfy; every sympy solution must be reported
            for lo, hi, lc, hc in parts:
                if lo is not None and lo == hi:
                    v = ev(lo)
                    if v is None or abs(v) > 1e-6 * (1 + abs(lo)):
                        return "WRONG", f"reported {lo} but f={v}"
            if S is not None and S.is_FiniteSet:
                for s in S:
                    sv = float(s)
                    if not member(parts, sv) and not any(lo is not None and abs(lo - sv) < 1e-6 for lo, hi, lc, hc in parts):
                        return "MISSING", f"sympy has {sv}"
            elif S is not None and S.is_empty and parts:
                return "WRONG", "sympy says empty"
            return "ok", ""
        else:
            pts = np.concatenate([np.linspace(-12, 12, 481), np.random.uniform(-50, 50, 50)])
            for v in pts:
                fv = ev(v)
                if fv is None or abs(fv) < 1e-7:
                    continue
                if not member(parts, v):
                    return "WRONG", f"{v} should be in set (f={fv})"
            return "ok", ""
    pts = np.concatenate([np.linspace(-12, 12, 961), np.random.uniform(-50, 50, 100)])
    for v in pts:
        fv = ev(v)
        if fv is None or abs(fv) < 1e-7:
            truth = None
            if fv is None:
                truth = False
            else:
                continue
        else:
            truth = {"<": fv < 0, "<=": fv <= 0, ">": fv > 0, ">=": fv >= 0}[op]
        mine = member(parts, float(v))
        if mine != truth:
            return "WRONG", f"x={v}: truth={truth} mine={mine} f={fv}"
    return "ok", ""

def ri(a, b):
    return random.randint(a, b)
def nz(a, b):
    v = 0
    while v == 0:
        v = ri(a, b)
    return v
def lin(c=5):
    return f"({nz(-c,c)}*x+{ri(-c,c)})"
def quad():
    return f"{nz(-3,3)}*x^2+{ri(-6,6)}*x+{ri(-6,6)}"
def rel():
    return random.choice(["=", "<", ">", "<=", ">="])
def gen():
    k = random.choice(["lin", "quad", "cubic", "rat", "ratineq", "abs", "abs2", "rad", "radineq", "exp", "exp2", "log", "logineq",
                       "quartic", "rat2", "ratsum", "absq", "radq", "radq2", "frac"])
    if k == "quartic":
        r = [ri(-3, 3) for _ in range(4)]
        p = sp.expand(sp.prod([(x - a) for a in r]) * nz(-2, 2))
        return f"{str(p).replace('**','^')}{random.choice(['<','>','<=','>=','='])}{ri(-5,5)}"
    if k == "rat2":
        return f"({quad()})/({quad()}){random.choice(['<','>','<=','>=','='])}{ri(-2,2)}"
    if k == "ratsum":
        return f"{nz(-3,3)}/({lin(3)})+{nz(-3,3)}/({lin(3)}){rel()}{ri(-3,3)}"
    if k == "absq":
        return f"abs({quad()}){rel()}{ri(-1,9)}"
    if k == "radq":
        return f"sqrt({quad()}){random.choice(['<','>','<=','>=','='])}{lin(3)}"
    if k == "radq2":
        return f"{nz(-3,3)}*sqrt({lin(4)})+{ri(-4,4)}{rel()}{lin(3)}"
    if k == "frac":
        return f"x/{nz(-6,6)}+{ri(-5,5)}/{nz(-6,6)}{rel()}x/{nz(-6,6)}-{ri(-3,3)}"
    if k == "lin":
        return f"{lin()}*{ri(1,4)}+{ri(-5,5)}{rel()}{ri(-9,9)}*x+{ri(-9,9)}"
    if k == "quad":
        return f"{quad()}{rel()}{ri(-5,5)}"
    if k == "cubic":
        r = [ri(-4, 4) for _ in range(3)]
        p = sp.expand(sp.prod([(x - a) for a in r]) * nz(-2, 2))
        return f"{str(p).replace('**','^')}{rel()}{ri(-3,3)}"
    if k == "rat":
        return f"({lin()})/({lin()})={ri(-4,4)}"
    if k == "ratineq":
        return f"({lin()})/({lin()}){random.choice(['<','>','<=','>='])}{ri(-3,3)}"
    if k == "abs":
        return f"abs({lin(4)}){rel()}{ri(-2,6)}"
    if k == "abs2":
        return f"abs({lin(3)})+abs({lin(3)}){rel()}{ri(0,9)}"
    if k == "rad":
        return f"sqrt({lin(4)}){rel()}{lin(3)}"
    if k == "radineq":
        return f"sqrt({lin(4)}){random.choice(['<','>','<=','>='])}{lin(3)}"
    if k == "exp":
        b = random.choice([2, 3, 5, 10])
        return f"{b}^({nz(-3,3)}*x+{ri(-3,3)}){rel()}{ri(-5,40)}"
    if k == "exp2":
        b = random.choice([2, 3])
        return f"{b}^(2*x)-{ri(1,6)}*{b}^x+{ri(-4,6)}{rel()}0"
    if k == "log":
        b = random.choice(["log2", "ln", "log10"])
        return f"{b}({lin(3)}){rel()}{ri(-2,3)}"
    if k == "logineq":
        b = random.choice(["log2", "ln"])
        return f"{b}({lin(3)})+{b}({lin(3)}){random.choice(['=','<','>'])}{ri(0,3)}"

stats = {"ok": 0, "unsupported": 0, "WRONG": 0, "MISSING": 0}
bad = []
unsup = {}
for i in range(N):
    p = gen()
    if len(sys.argv) > 3: print(i, p, file=sys.stderr, flush=True)
    try:
        st, msg = check(p)
    except Exception as e:
        st, msg = "WRONG", f"exception {e!r}"
    stats[st] = stats.get(st, 0) + 1
    if st in ("WRONG", "MISSING"):
        bad.append((p, st, msg))
    if st == "unsupported":
        unsup[msg[:90]] = unsup.get(msg[:90], 0) + 1
print(stats)
for p, st, msg in bad[:40]:
    print("BAD:", p, "|", st, msg)
for m, c in sorted(unsup.items(), key=lambda t: -t[1])[:12]:
    print("UNSUP", c, m)
