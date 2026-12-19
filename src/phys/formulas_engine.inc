// ---- mini expression engine used by the formula library (included by formulas.cpp)
namespace {
struct FNode {
    enum T { Num, Var, Neg, Add, Sub, Mul, Div, Pow, Call } t = Num;
    double v = 0;
    int var = -1;
    std::string fn;
    int a = -1, b = -1;
};
struct FExpr {
    std::vector<FNode> n;
    int root = -1;
};

struct FParser {
    const std::string& s;
    size_t i = 0;
    FExpr& ex;
    const std::vector<FVar>& vars;
    std::string err;
    FParser(const std::string& str, FExpr& e, const std::vector<FVar>& v) : s(str), ex(e), vars(v) {}
    void ws() { while (i < s.size() && s[i] == ' ') i++; }
    int mk(FNode::T t, double v = 0, int a = -1, int b = -1) {
        FNode nd;
        nd.t = t; nd.v = v; nd.a = a; nd.b = b;
        ex.n.push_back(nd);
        return (int)ex.n.size() - 1;
    }
    int expr() {
        int l = term();
        for (;;) {
            ws();
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
                char op = s[i++];
                int r = term();
                l = mk(op == '+' ? FNode::Add : FNode::Sub, 0, l, r);
            } else
                return l;
        }
    }
    int term() {
        int l = unary();
        for (;;) {
            ws();
            if (i < s.size() && (s[i] == '*' || s[i] == '/')) {
                char op = s[i++];
                int r = unary();
                l = mk(op == '*' ? FNode::Mul : FNode::Div, 0, l, r);
            } else
                return l;
        }
    }
    int unary() {
        ws();
        if (i < s.size() && s[i] == '-') {
            i++;
            int a = unary();
            return mk(FNode::Neg, 0, a);
        }
        return power();
    }
    int power() {
        int base = atom();
        ws();
        if (i < s.size() && s[i] == '^') {
            i++;
            int e = unary();
            return mk(FNode::Pow, 0, base, e);
        }
        return base;
    }
    int atom() {
        ws();
        if (i >= s.size()) { err = "unexpected end"; return mk(FNode::Num, 0); }
        if (s[i] == '(') {
            i++;
            int e = expr();
            ws();
            if (i < s.size() && s[i] == ')') i++;
            else err = "missing )";
            return e;
        }
        if (std::isdigit((unsigned char)s[i]) || s[i] == '.') {
            size_t j = i;
            while (j < s.size() && (std::isdigit((unsigned char)s[j]) || s[j] == '.')) j++;
            if (j < s.size() && (s[j] == 'e' || s[j] == 'E') && j + 1 < s.size() && (std::isdigit((unsigned char)s[j + 1]) || s[j + 1] == '-' || s[j + 1] == '+')) {
                j += 2;
                while (j < s.size() && std::isdigit((unsigned char)s[j])) j++;
            }
            double v = std::atof(s.substr(i, j - i).c_str());
            i = j;
            return mk(FNode::Num, v);
        }
        if (std::isalpha((unsigned char)s[i]) || s[i] == '_') {
            size_t j = i;
            while (j < s.size() && (std::isalnum((unsigned char)s[j]) || s[j] == '_')) j++;
            std::string id = s.substr(i, j - i);
            i = j;
            ws();
            if (i < s.size() && s[i] == '(') {
                i++;
                int arg = expr();
                ws();
                if (i < s.size() && s[i] == ')') i++;
                else err = "missing )";
                int nd = mk(FNode::Call, 0, arg);
                ex.n[nd].fn = id;
                return nd;
            }
            if (id == "pi") return mk(FNode::Num, 3.14159265358979323846);
            for (size_t k = 0; k < vars.size(); k++)
                if (vars[k].sym == id) {
                    int nd = mk(FNode::Var);
                    ex.n[nd].var = (int)k;
                    return nd;
                }
            err = "unknown identifier " + id;
            return mk(FNode::Num, 0);
        }
        err = std::string("unexpected '") + s[i] + "'";
        i++;
        return mk(FNode::Num, 0);
    }
};

const double kDeg = 3.14159265358979323846 / 180.0;

double feval(const FExpr& e, int id, const double* vals) {
    const FNode& nd = e.n[id];
    switch (nd.t) {
        case FNode::Num: return nd.v;
        case FNode::Var: return vals[nd.var];
        case FNode::Neg: return -feval(e, nd.a, vals);
        case FNode::Add: return feval(e, nd.a, vals) + feval(e, nd.b, vals);
        case FNode::Sub: return feval(e, nd.a, vals) - feval(e, nd.b, vals);
        case FNode::Mul: return feval(e, nd.a, vals) * feval(e, nd.b, vals);
        case FNode::Div: return feval(e, nd.a, vals) / feval(e, nd.b, vals);
        case FNode::Pow: return std::pow(feval(e, nd.a, vals), feval(e, nd.b, vals));
        case FNode::Call: {
            double x = feval(e, nd.a, vals);
            const std::string& f = nd.fn;
            if (f == "sqrt") return std::sqrt(x);
            if (f == "sind") return std::sin(x * kDeg);
            if (f == "cosd") return std::cos(x * kDeg);
            if (f == "tand") return std::tan(x * kDeg);
            if (f == "asind") return std::asin(x) / kDeg;
            if (f == "acosd") return std::acos(x) / kDeg;
            if (f == "atand") return std::atan(x) / kDeg;
            if (f == "sin") return std::sin(x);
            if (f == "cos") return std::cos(x);
            if (f == "tan") return std::tan(x);
            if (f == "asin") return std::asin(x);
            if (f == "acos") return std::acos(x);
            if (f == "atan") return std::atan(x);
            if (f == "exp") return std::exp(x);
            if (f == "ln") return std::log(x);
            if (f == "log10") return std::log10(x);
            if (f == "abs") return std::fabs(x);
            return NAN;
        }
    }
    return NAN;
}

// ---- number formatting
std::string supDigits(long long v) {
    static const char* d[] = {"\xE2\x81\xB0", "\xC2\xB9", "\xC2\xB2", "\xC2\xB3", "\xE2\x81\xB4", "\xE2\x81\xB5", "\xE2\x81\xB6", "\xE2\x81\xB7", "\xE2\x81\xB8", "\xE2\x81\xB9"};
    std::string r;
    if (v < 0) { r += "\xE2\x81\xBB"; v = -v; }
    std::string t = std::to_string(v);
    for (char c : t) r += d[c - '0'];
    return r;
}
}  // namespace
