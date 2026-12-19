import random, subprocess, json, sympy as sp, sys
random.seed(5)
syms = sp.symbols("x y z")
bad = 0; N = 200
for it in range(N):
    n = random.choice([2, 2, 3]); m = random.choice([n, n, n - 1, n + 1])
    vs = syms[:n]
    eqs = []
    for _ in range(m):
        co = [random.randint(-4, 4) for _ in range(n)]
        if random.random() < 0.15 and eqs:
            co = [2 * c for c in eqs[-1][0]]; rhs = random.choice([2 * eqs[-1][1], 2 * eqs[-1][1] + 1])
        else:
            rhs = random.randint(-9, 9)
        eqs.append((co, rhs))
    txt = ";".join("+".join(f"{c}*{v}" for c, v in zip(co, vs)) + f"={rhs}" for co, rhs in eqs)
    out = subprocess.run(["./build-nat/solve_cli", "--dump"] + txt.split(";"), capture_output=True, text=True).stdout
    r = json.loads(out)
    if not r["ok"]: print("ERR", txt, r["error"]); bad += 1; continue
    sol = sp.linsolve([sum(c * v for c, v in zip(co, vs)) - rhs for co, rhs in eqs], *vs)
    summ = r["summary"]
    if sol == sp.EmptySet:
        good = "No solution" in summ
    else:
        s = list(sol)[0]
        if all(e.is_number for e in s):
            good = all(f"{v} = {sp.nsimplify(e)}".replace("-", "−") in summ.replace(" ", " ") or f"{v} = {e}".replace("-", "−") in summ for v, e in zip(vs, s))
        else:
            good = "Infinitely" in summ
    if not good: print("BAD", txt, "|", summ, "| sympy:", sol); bad += 1
print("systems done, bad =", bad, "of", N)
