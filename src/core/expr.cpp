#include "expr.h"
#include "poly.h"
#include <cmath>
#include <algorithm>
#include <cctype>

static const char* MINUS = "\xE2\x88\x92";

// ---------------------------------------------------------------- constructors
NodeP mkNum(const Rational& r, const std::string& text) {
    auto n = std::make_shared<Node>();
    n->op = Op::Num;
    n->num = r;
    n->name = text;
    return n;
}
NodeP mkVar(const std::string& name) {
    auto n = std::make_shared<Node>();
    n->op = Op::Var;
    n->name = name;
    return n;
}
NodeP mkConst(const std::string& name) {
    auto n = std::make_shared<Node>();
    n->op = Op::Const;
    n->name = name;
    return n;
}
NodeP mkUn(Op op, NodeP a) {
    auto n = std::make_shared<Node>();
    n->op = op;
    n->kids = {a};
    return n;
}
NodeP mkBin(Op op, NodeP a, NodeP b) {
    auto n = std::make_shared<Node>();
    n->op = op;
    n->kids = {a, b};
    return n;
}
NodeP mkFunc(const std::string& name, std::vector<NodeP> args) {
    auto n = std::make_shared<Node>();
    n->op = Op::Func;
    n->name = name;
    n->kids = std::move(args);
    return n;
}

// ---------------------------------------------------------------- normalisation
static bool startsWith(const std::string& s, size_t i, const char* lit) {
    size_t n = std::char_traits<char>::length(lit);
    return s.compare(i, n, lit) == 0;
}

std::string normalizeInput(const std::string& in) {
    // Map Unicode math characters to ASCII equivalents.
    static const struct {
        const char* from;
        const char* to;
    } map[] = {{"\xE2\x88\x92", "-"},  {"\xE2\x80\x93", "-"}, {"\xE2\x80\x94", "-"}, {"\xC3\x97", "*"},
               {"\xC2\xB7", "*"},      {"\xE2\x8B\x85", "*"}, {"\xE2\x88\x99", "*"}, {"\xC3\xB7", "/"},
               {"\xE2\x88\x95", "/"},  {"\xE2\x89\xA4", "<="}, {"\xE2\x89\xA5", ">="}, {"\xE2\x89\xA0", "!="},
               {"\xCF\x80", "pi"},     {"\xE2\x88\x9A", "sqrt"}, {"\xE2\x80\x99", "'"}};
    static const struct {
        const char* from;
        char digit;
    } sup[] = {{"\xE2\x81\xB0", '0'}, {"\xC2\xB9", '1'},       {"\xC2\xB2", '2'},       {"\xC2\xB3", '3'},
               {"\xE2\x81\xB4", '4'}, {"\xE2\x81\xB5", '5'},   {"\xE2\x81\xB6", '6'},   {"\xE2\x81\xB7", '7'},
               {"\xE2\x81\xB8", '8'}, {"\xE2\x81\xB9", '9'},   {"\xE2\x81\xBB", '-'}};
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        bool done = false;
        // superscript run
        std::string run;
        size_t j = i;
        while (j < in.size()) {
            bool m = false;
            for (auto& s : sup)
                if (startsWith(in, j, s.from)) {
                    run += s.digit;
                    j += std::char_traits<char>::length(s.from);
                    m = true;
                    break;
                }
            if (!m) break;
        }
        if (!run.empty()) {
            out += "^(" + run + ")";
            i = j;
            continue;
        }
        for (auto& m : map)
            if (startsWith(in, i, m.from)) {
                out += m.to;
                i += std::char_traits<char>::length(m.from);
                done = true;
                break;
            }
        if (done) continue;
        char c = in[i];
        if (c == ',' && i > 0 && i + 1 < in.size() && std::isdigit((unsigned char)in[i - 1]) &&
            std::isdigit((unsigned char)in[i + 1])) {
            out += '.';  // decimal comma
        } else if (c == '\r') {
            // skip
        } else if (c == '\t') {
            out += ' ';
        } else {
            out += c;
        }
        i++;
    }
    return out;
}

std::vector<std::string> splitStatements(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : text) {
        if (c == ';' || c == '\n') {
            out.push_back(cur);
            cur.clear();
        } else
            cur += c;
    }
    out.push_back(cur);
    std::vector<std::string> res;
    for (auto& s : out) {
        size_t a = s.find_first_not_of(" \t\r");
        if (a == std::string::npos) continue;
        size_t b = s.find_last_not_of(" \t\r");
        res.push_back(s.substr(a, b - a + 1));
    }
    return res;
}

// ---------------------------------------------------------------- tokenizer
namespace {
enum class TK { Num, Id, Plus, Minus, Star, Slash, Caret, LP, RP, Comma, Bar, Rel, End };
struct Tok {
    TK kind;
    std::string text;
    int pos;
    Rational val;
    RelOp rel = RelOp::Eq;
};

const char* kFuncs[] = {"sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "exp", "ln", "log",
                        "log2", "log10", "sqrt", "cbrt", "abs", "floor", "ceil", "round", "sign", "min", "max",
                        "atan2", "pow", "cot", "sec", "csc", "arcsin", "arccos", "arctan", "sgn", "fract"};

std::string canonicalFunc(const std::string& f) {
    if (f == "arcsin") return "asin";
    if (f == "arccos") return "acos";
    if (f == "arctan") return "atan";
    if (f == "sgn") return "sign";
    return f;
}

std::vector<Tok> tokenize(const std::string& s) {
    std::vector<Tok> t;
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        if (std::isspace((unsigned char)c)) {
            i++;
            continue;
        }
        Tok tk;
        tk.pos = (int)i + 1;
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]))) {
            size_t j = i;
            int64_t intPart = 0;
            i128 num = 0, den = 1;
            bool seenDot = false;
            while (j < s.size() && (std::isdigit((unsigned char)s[j]) || (s[j] == '.' && !seenDot))) {
                if (s[j] == '.') {
                    seenDot = true;
                } else {
                    num = num * 10 + (s[j] - '0');
                    if (seenDot) den *= 10;
                    if (num > (i128)INT64_MAX * 10 || den > (i128)INT64_MAX)
                        throw MathError("Number too large at position " + std::to_string(i + 1));
                }
                j++;
            }
            (void)intPart;
            tk.kind = TK::Num;
            tk.text = s.substr(i, j - i);
            tk.val = Rational::make(num, den);
            t.push_back(tk);
            i = j;
            continue;
        }
        if (std::isalpha((unsigned char)c)) {
            size_t j = i;
            while (j < s.size() && std::isalpha((unsigned char)s[j])) j++;
            tk.kind = TK::Id;
            tk.text = s.substr(i, j - i);
            std::transform(tk.text.begin(), tk.text.end(), tk.text.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
            // keep variable case? Use lowercase except single-letter variables keep case
            if (j - i == 1) tk.text = s.substr(i, 1);
            if (tk.text == "log") {  // log2(...) and log10(...)
                if (s.compare(j, 2, "10") == 0 && (j + 2 >= s.size() || !std::isdigit((unsigned char)s[j + 2]))) {
                    tk.text = "log10";
                    j += 2;
                } else if (j < s.size() && s[j] == '2' && (j + 1 >= s.size() || !std::isdigit((unsigned char)s[j + 1]))) {
                    tk.text = "log2";
                    j += 1;
                }
            }
            t.push_back(tk);
            i = j;
            continue;
        }
        switch (c) {
            case '+': tk.kind = TK::Plus; break;
            case '-': tk.kind = TK::Minus; break;
            case '*': tk.kind = TK::Star; break;
            case '/': tk.kind = TK::Slash; break;
            case '^': tk.kind = TK::Caret; break;
            case '(': case '[': tk.kind = TK::LP; break;
            case ')': case ']': tk.kind = TK::RP; break;
            case ',': tk.kind = TK::Comma; break;
            case '|': tk.kind = TK::Bar; break;
            case '=':
                tk.kind = TK::Rel;
                tk.rel = RelOp::Eq;
                if (i + 1 < s.size() && s[i + 1] == '=') i++;
                break;
            case '<':
                tk.kind = TK::Rel;
                tk.rel = RelOp::Lt;
                if (i + 1 < s.size() && s[i + 1] == '=') {
                    tk.rel = RelOp::Le;
                    i++;
                }
                break;
            case '>':
                tk.kind = TK::Rel;
                tk.rel = RelOp::Gt;
                if (i + 1 < s.size() && s[i + 1] == '=') {
                    tk.rel = RelOp::Ge;
                    i++;
                }
                break;
            case '!':
                if (i + 1 < s.size() && s[i + 1] == '=') {
                    tk.kind = TK::Rel;
                    tk.rel = RelOp::Ne;
                    i++;
                    break;
                }
                throw MathError("Unexpected '!' at position " + std::to_string(i + 1));
            default: {
                std::string ch(1, c);
                throw MathError("Unexpected character '" + ch + "' at position " + std::to_string(i + 1));
            }
        }
        tk.text = std::string(1, c);
        t.push_back(tk);
        i++;
    }
    Tok e;
    e.kind = TK::End;
    e.pos = (int)s.size() + 1;
    t.push_back(e);
    return t;
}

// ---------------------------------------------------------------- parser
struct Parser {
    std::vector<Tok> t;
    size_t p = 0;
    int barDepth = 0;

    const Tok& cur() const { return t[p]; }
    bool is(TK k) const { return t[p].kind == k; }

    [[noreturn]] void fail(const std::string& msg) const { throw MathError(msg + " (position " + std::to_string(cur().pos) + ")"); }

    NodeP parseExpr() {
        NodeP left = parseTerm();
        while (is(TK::Plus) || is(TK::Minus)) {
            bool plus = is(TK::Plus);
            p++;
            NodeP right = parseTerm();
            left = mkBin(plus ? Op::Add : Op::Sub, left, right);
        }
        return left;
    }

    bool startsPrimary() const {
        if (is(TK::Id) || is(TK::LP)) return true;
        if (is(TK::Bar) && barDepth == 0) return true;
        return false;
    }

    NodeP parseTerm() {
        if (is(TK::Minus)) {
            p++;
            return mkUn(Op::Neg, parseTerm());
        }
        if (is(TK::Plus)) {
            p++;
            return parseTerm();
        }
        NodeP left = parseUnary();
        for (;;) {
            if (is(TK::Star) || is(TK::Slash)) {
                bool mul = is(TK::Star);
                p++;
                NodeP right = parseUnary();
                left = mkBin(mul ? Op::Mul : Op::Div, left, right);
            } else if (startsPrimary()) {
                NodeP right = parsePower();  // implicit multiplication
                left = mkBin(Op::Mul, left, right);
            } else
                break;
        }
        return left;
    }

    NodeP parseUnary() {
        if (is(TK::Minus)) {
            p++;
            return mkUn(Op::Neg, parseUnary());
        }
        if (is(TK::Plus)) {
            p++;
            return parseUnary();
        }
        return parsePower();
    }

    NodeP parsePower() {
        NodeP base = parsePrimary();
        if (is(TK::Caret)) {
            p++;
            NodeP ex;
            if (is(TK::Minus)) {
                p++;
                ex = mkUn(Op::Neg, parsePowerOperand());
            } else if (is(TK::Plus)) {
                p++;
                ex = parsePowerOperand();
            } else
                ex = parsePowerOperand();
            return mkBin(Op::Pow, base, ex);
        }
        return base;
    }
    NodeP parsePowerOperand() { return parsePower(); }  // right associative

    NodeP parsePrimary() {
        const Tok tk = cur();
        switch (tk.kind) {
            case TK::Num: {
                p++;
                return mkNum(tk.val, tk.text);
            }
            case TK::LP: {
                p++;
                int saved = barDepth;
                barDepth = 0;
                NodeP e = parseExpr();
                barDepth = saved;
                if (!is(TK::RP)) fail("Missing closing parenthesis ')'");
                p++;
                return e;
            }
            case TK::Bar: {
                p++;
                barDepth++;
                NodeP e = parseExpr();
                barDepth--;
                if (!is(TK::Bar)) fail("Missing closing '|' for absolute value");
                p++;
                return mkFunc("abs", {e});
            }
            case TK::Id: {
                p++;
                std::string name = tk.text;
                if (isKnownFunction(name) || isKnownFunction(canonicalFunc(name))) {
                    if (!is(TK::LP)) fail("Function '" + name + "' needs parentheses, e.g. " + name + "(x)");
                    p++;
                    std::vector<NodeP> args;
                    int saved = barDepth;
                    barDepth = 0;
                    if (!is(TK::RP)) {
                        args.push_back(parseExpr());
                        while (is(TK::Comma)) {
                            p++;
                            args.push_back(parseExpr());
                        }
                    }
                    barDepth = saved;
                    if (!is(TK::RP)) fail("Missing closing parenthesis ')' after " + name);
                    p++;
                    std::string cf = canonicalFunc(name);
                    size_t need = (cf == "min" || cf == "max" || cf == "atan2" || cf == "pow") ? 2 : 1;
                    if (args.size() != need)
                        throw MathError("Function '" + name + "' expects " + std::to_string(need) + " argument(s)");
                    return mkFunc(cf, args);
                }
                if (name == "pi") return mkConst("pi");
                if (name == "e") return mkConst("e");
                if (name.size() == 1) return mkVar(name);
                // multi-letter: reject things that look like a function used without parentheses
                for (const char* f : kFuncs) {
                    std::string fs = f;
                    if (name.size() > fs.size() && name.compare(0, fs.size(), fs) == 0)
                        fail("Write " + fs + "(...) with parentheses (found '" + name + "')");
                }
                // otherwise split into single-letter variables multiplied together
                NodeP prod;
                for (char ch : name) {
                    NodeP v = (ch == 'e') ? mkConst("e") : mkVar(std::string(1, ch));
                    prod = prod ? mkBin(Op::Mul, prod, v) : v;
                }
                return prod;
            }
            case TK::End:
                fail("Unexpected end of expression");
            case TK::RP:
                fail("Unexpected ')'");
            case TK::Rel:
                fail("Unexpected comparison symbol '" + tk.text + "'");
            default:
                fail("Unexpected '" + tk.text + "'");
        }
    }
};
}  // namespace

bool isKnownFunction(const std::string& name) {
    for (const char* f : kFuncs)
        if (name == f) return true;
    return false;
}

NodeP parseExpression(const std::string& text) {
    Parser ps;
    ps.t = tokenize(normalizeInput(text));
    if (ps.is(TK::End)) throw MathError("Empty expression");
    NodeP e = ps.parseExpr();
    if (!ps.is(TK::End)) {
        if (ps.is(TK::Rel)) throw MathError("Unexpected comparison symbol (position " + std::to_string(ps.cur().pos) + ")");
        if (ps.is(TK::RP)) throw MathError("Unmatched ')' at position " + std::to_string(ps.cur().pos));
        throw MathError("Unexpected '" + ps.cur().text + "' at position " + std::to_string(ps.cur().pos));
    }
    return e;
}

Statement parseStatement(const std::string& text) {
    Parser ps;
    ps.t = tokenize(normalizeInput(text));
    if (ps.is(TK::End)) throw MathError("Empty input");
    Statement st;
    if (ps.is(TK::Rel)) throw MathError("Missing left-hand side before '" + ps.cur().text + "'");
    st.lhs = ps.parseExpr();
    if (ps.is(TK::Rel)) {
        st.hasRelation = true;
        st.op = ps.cur().rel;
        ps.p++;
        if (ps.is(TK::End)) throw MathError("Missing right-hand side after the comparison symbol");
        st.rhs = ps.parseExpr();
        if (ps.is(TK::Rel))
            throw MathError("Compound inequalities like a < x < b are not supported. Solve each inequality separately.");
    }
    if (!ps.is(TK::End)) {
        if (ps.is(TK::RP)) throw MathError("Unmatched ')' at position " + std::to_string(ps.cur().pos));
        throw MathError("Unexpected '" + ps.cur().text + "' at position " + std::to_string(ps.cur().pos));
    }
    return st;
}

// ---------------------------------------------------------------- printing
std::string relText(RelOp op) {
    switch (op) {
        case RelOp::Eq: return "=";
        case RelOp::Lt: return "<";
        case RelOp::Le: return "\xE2\x89\xA4";
        case RelOp::Gt: return ">";
        case RelOp::Ge: return "\xE2\x89\xA5";
        case RelOp::Ne: return "\xE2\x89\xA0";
    }
    return "=";
}
RelOp flipRel(RelOp op) {
    switch (op) {
        case RelOp::Lt: return RelOp::Gt;
        case RelOp::Le: return RelOp::Ge;
        case RelOp::Gt: return RelOp::Lt;
        case RelOp::Ge: return RelOp::Le;
        default: return op;
    }
}
RelOp swapRel(RelOp op) { return flipRel(op); }

namespace {
int precOf(const Node& n) {
    switch (n.op) {
        case Op::Add:
        case Op::Sub: return 1;
        case Op::Mul:
        case Op::Div: return 2;
        case Op::Neg: return 3;
        case Op::Num: return n.num.sign() < 0 ? 3 : (n.name.empty() && n.num.d != 1 ? 2 : 5);
        default: return 5;
    }
}

bool isAtomForPower(const Node& n) {
    switch (n.op) {
        case Op::Var:
        case Op::Const:
        case Op::Func: return true;
        case Op::Num: return n.num.sign() >= 0 && (n.num.d == 1 || !n.name.empty());
        default: return false;
    }
}

std::string pr(const Node& n, int minPrec, const Subst* s);

std::string wrap(const Node& n, int minPrec, const Subst* s) {
    std::string str = pr(n, 0, s);
    if (precOf(n) < minPrec) return "(" + str + ")";
    return str;
}

std::string pr(const Node& n, int, const Subst* s) {
    switch (n.op) {
        case Op::Num: {
            if (!n.name.empty()) {
                std::string t = n.name;
                return t;
            }
            return fmtRat(n.num);
        }
        case Op::Var:
            for (const Subst* q = s; q; q = q->next)
                if (n.name == q->var) return q->atomic ? q->text : "(" + q->text + ")";
            return n.name;
        case Op::Const: return n.name == "pi" ? "\xCF\x80" : n.name;
        case Op::Neg: return std::string(MINUS) + wrap(*n.kids[0], 2, s);
        case Op::Add: {
            const Node& r = *n.kids[1];
            if (r.op == Op::Neg) return wrap(*n.kids[0], 1, s) + " " + MINUS + " " + wrap(*r.kids[0], 2, s);
            if (r.op == Op::Num && r.num.sign() < 0 && r.name.empty())
                return wrap(*n.kids[0], 1, s) + " " + MINUS + " " + fmtRat(r.num.abs());
            return wrap(*n.kids[0], 1, s) + " + " + wrap(r, 1, s);
        }
        case Op::Sub: {
            const Node& r = *n.kids[1];
            std::string rs = (r.op == Op::Neg || precOf(r) < 2) ? "(" + pr(r, 0, s) + ")" : pr(r, 0, s);
            return wrap(*n.kids[0], 1, s) + " " + MINUS + " " + rs;
        }
        case Op::Mul: {
            const Node& l = *n.kids[0];
            const Node& r = *n.kids[1];
            bool lParen = precOf(l) < 2 || l.op == Op::Neg || l.op == Op::Div || (l.op == Op::Num && l.num.sign() < 0);
            std::string ls = lParen ? "(" + pr(l, 0, s) + ")" : pr(l, 0, s);
            bool rParen = precOf(r) < 2 || r.op == Op::Neg || (r.op == Op::Num && r.num.sign() < 0);
            std::string rs = rParen ? "(" + pr(r, 0, s) + ")" : pr(r, 0, s);
            bool lSimple = (l.op == Op::Num && l.num.sign() >= 0 && (l.num.d == 1 || !l.name.empty())) ||
                           l.op == Op::Const || l.op == Op::Var;
            auto isSubstVar = [&](const Node& x) {
                if (x.op != Op::Var) return false;
                for (const Subst* q = s; q; q = q->next)
                    if (x.name == q->var) return true;
                return false;
            };
            auto symbolic = [&](const Node& x) {
                if (isSubstVar(x)) return false;
                if (x.op == Op::Var || x.op == Op::Const || x.op == Op::Func) return true;
                if (x.op == Op::Pow) {
                    if (isSubstVar(*x.kids[0])) return false;
                    Op b = x.kids[0]->op;
                    return b == Op::Var || b == Op::Const || b == Op::Func;
                }
                return false;
            };
            bool lSubst = isSubstVar(l);
            bool juxtapose = (!lSubst && lSimple && (symbolic(r) || rParen)) || (lParen && rParen && l.op != Op::Neg && l.op != Op::Div);
            if (rParen && s && !lParen && lSimple && l.op == Op::Num) juxtapose = true;
            if (juxtapose) return ls + rs;
            return ls + "\xC2\xB7" + rs;
        }
        case Op::Div: {
            const Node& l = *n.kids[0];
            const Node& r = *n.kids[1];
            std::string ls = wrap(l, 2, s);
            if (l.op == Op::Neg) ls = "(" + pr(l, 0, s) + ")";
            bool atom = (r.op == Op::Var || r.op == Op::Const || r.op == Op::Func || r.op == Op::Pow ||
                         (r.op == Op::Num && r.num.sign() >= 0 && (r.num.d == 1 || !r.name.empty())));
            std::string rs = atom ? pr(r, 0, s) : "(" + pr(r, 0, s) + ")";
            return ls + "/" + rs;
        }
        case Op::Pow: {
            const Node& b = *n.kids[0];
            const Node& e = *n.kids[1];
            std::string bs = isAtomForPower(b) ? pr(b, 0, s) : "(" + pr(b, 0, s) + ")";
            if (b.op == Op::Func && b.name == "sqrt") bs = "(" + pr(b, 0, s) + ")";
            if (e.op == Op::Num && e.num.isInt() && e.num.n >= 0 && e.num.n < 1000 && e.name.find('.') == std::string::npos)
                return bs + superscript(e.num.n);
            if (e.op == Op::Neg && e.kids[0]->op == Op::Num && e.kids[0]->num.isInt() && e.kids[0]->num.n < 1000)
                return bs + superscript(-e.kids[0]->num.n);
            if (e.op == Op::Var || e.op == Op::Const || (e.op == Op::Num && e.num.sign() >= 0 && e.num.d == 1))
                return bs + "^" + pr(e, 0, s);
            return bs + "^(" + pr(e, 0, s) + ")";
        }
        case Op::Func: {
            if (n.name == "abs") return "|" + pr(*n.kids[0], 0, s) + "|";
            if (n.name == "sqrt") {
                const Node& a = *n.kids[0];
                if (a.op == Op::Var || a.op == Op::Const || (a.op == Op::Num && a.num.sign() >= 0 && a.num.d == 1))
                    return "\xE2\x88\x9A" + pr(a, 0, s);
                return "\xE2\x88\x9A(" + pr(a, 0, s) + ")";
            }
            std::string out = n.name + "(";
            for (size_t i = 0; i < n.kids.size(); i++) {
                if (i) out += ", ";
                out += pr(*n.kids[i], 0, s);
            }
            return out + ")";
        }
    }
    return "?";
}
}  // namespace

std::string printNode(const NodeP& n, const Subst* s) { return pr(*n, 0, s); }

// ---------------------------------------------------------------- queries
void collectVars(const NodeP& n, std::set<std::string>& out) {
    if (n->op == Op::Var) out.insert(n->name);
    for (auto& k : n->kids) collectVars(k, out);
}
bool containsVar(const NodeP& n, const std::string& v) {
    if (n->op == Op::Var && n->name == v) return true;
    for (auto& k : n->kids)
        if (containsVar(k, v)) return true;
    return false;
}
bool containsFunc(const NodeP& n, const std::string& f) {
    if (n->op == Op::Func && n->name == f) return true;
    for (auto& k : n->kids)
        if (containsFunc(k, f)) return true;
    return false;
}

// ---------------------------------------------------------------- evaluation
static double applyFunc(const std::string& f, const double* a, size_t n) {
    (void)n;
    if (f == "sin") return std::sin(a[0]);
    if (f == "cos") return std::cos(a[0]);
    if (f == "tan") return std::tan(a[0]);
    if (f == "asin") return std::asin(a[0]);
    if (f == "acos") return std::acos(a[0]);
    if (f == "atan") return std::atan(a[0]);
    if (f == "sinh") return std::sinh(a[0]);
    if (f == "cosh") return std::cosh(a[0]);
    if (f == "tanh") return std::tanh(a[0]);
    if (f == "exp") return std::exp(a[0]);
    if (f == "ln") return std::log(a[0]);
    if (f == "log" || f == "log10") return std::log10(a[0]);
    if (f == "log2") return std::log2(a[0]);
    if (f == "sqrt") return std::sqrt(a[0]);
    if (f == "cbrt") return std::cbrt(a[0]);
    if (f == "abs") return std::fabs(a[0]);
    if (f == "floor") return std::floor(a[0]);
    if (f == "ceil") return std::ceil(a[0]);
    if (f == "round") return std::round(a[0]);
    if (f == "sign") return (a[0] > 0) - (a[0] < 0);
    if (f == "fract") return a[0] - std::floor(a[0]);
    if (f == "cot") return 1.0 / std::tan(a[0]);
    if (f == "sec") return 1.0 / std::cos(a[0]);
    if (f == "csc") return 1.0 / std::sin(a[0]);
    if (f == "min") return std::min(a[0], a[1]);
    if (f == "max") return std::max(a[0], a[1]);
    if (f == "atan2") return std::atan2(a[0], a[1]);
    if (f == "pow") return std::pow(a[0], a[1]);
    return std::nan("");
}

static double evalRec(const Node* n, const std::map<std::string, double>* vars, const double* vals) {
    switch (n->op) {
        case Op::Num: return n->num.toDouble();
        case Op::Var: {
            if (vals) return n->slot >= 0 ? vals[n->slot] : std::nan("");
            auto it = vars->find(n->name);
            return it == vars->end() ? std::nan("") : it->second;
        }
        case Op::Const: return n->name == "pi" ? M_PI : M_E;
        case Op::Neg: return -evalRec(n->kids[0].get(), vars, vals);
        case Op::Add: return evalRec(n->kids[0].get(), vars, vals) + evalRec(n->kids[1].get(), vars, vals);
        case Op::Sub: return evalRec(n->kids[0].get(), vars, vals) - evalRec(n->kids[1].get(), vars, vals);
        case Op::Mul: return evalRec(n->kids[0].get(), vars, vals) * evalRec(n->kids[1].get(), vars, vals);
        case Op::Div: return evalRec(n->kids[0].get(), vars, vals) / evalRec(n->kids[1].get(), vars, vals);
        case Op::Pow: {
            double b = evalRec(n->kids[0].get(), vars, vals), e = evalRec(n->kids[1].get(), vars, vals);
            return std::pow(b, e);
        }
        case Op::Func: {
            double a[2] = {0, 0};
            for (size_t i = 0; i < n->kids.size() && i < 2; i++) a[i] = evalRec(n->kids[i].get(), vars, vals);
            return applyFunc(n->name, a, n->kids.size());
        }
    }
    return std::nan("");
}

double evalNode(const NodeP& n, const std::map<std::string, double>& vars) { return evalRec(n.get(), &vars, nullptr); }

void bindVars(const NodeP& n, const std::vector<std::string>& names) {
    if (n->op == Op::Var) {
        n->slot = -1;
        for (size_t i = 0; i < names.size(); i++)
            if (names[i] == n->name) n->slot = (int)i;
    }
    for (auto& k : n->kids) bindVars(k, names);
}
double evalBound(const Node* n, const double* vals) { return evalRec(n, nullptr, vals); }

static Quad evalExactRec(const NodeP& n, const std::map<std::string, Quad>& vars) {
    switch (n->op) {
        case Op::Num: return Quad(n->num);
        case Op::Var: {
            auto it = vars.find(n->name);
            if (it != vars.end()) return it->second;
            throw MathError("Unknown variable " + n->name);
        }
        case Op::Const: throw MathError("Exact evaluation of constants is not supported");
        case Op::Neg: return -evalExactRec(n->kids[0], vars);
        case Op::Add: return evalExactRec(n->kids[0], vars) + evalExactRec(n->kids[1], vars);
        case Op::Sub: return evalExactRec(n->kids[0], vars) - evalExactRec(n->kids[1], vars);
        case Op::Mul: return evalExactRec(n->kids[0], vars) * evalExactRec(n->kids[1], vars);
        case Op::Div: return evalExactRec(n->kids[0], vars) / evalExactRec(n->kids[1], vars);
        case Op::Pow: {
            Quad b = evalExactRec(n->kids[0], vars);
            Quad e = evalExactRec(n->kids[1], vars);
            if (!e.isRational()) throw MathError("Non-integer exponent");
            if (e.a.isInt()) {
                if (e.a.n > 64 || e.a.n < -64) throw MathError("Exponent too large");
                return b.pow((int)e.a.n);
            }
            if (e.a.n == 1 && e.a.d == 2 && b.isRational() && b.a.sign() >= 0) return Quad::sqrtOf(b.a);
            throw MathError("Fractional exponent not exactly representable");
        }
        case Op::Func: {
            if (n->name == "abs") {
                Quad a = evalExactRec(n->kids[0], vars);
                if (!a.isReal()) throw MathError("abs of complex");
                return a.sign() < 0 ? -a : a;
            }
            if (n->name == "sqrt") {
                Quad a = evalExactRec(n->kids[0], vars);
                if (a.isRational()) return Quad::sqrtOf(a.a);
                throw MathError("Nested radical");
            }
            throw MathError("Function " + n->name + " cannot be evaluated exactly");
        }
    }
    throw MathError("Cannot evaluate");
}

Quad evalExactMap(const NodeP& n, const std::map<std::string, Quad>& vars) { return evalExactRec(n, vars); }
Quad evalExact(const NodeP& n, const std::string& var, const Quad& value) {
    std::map<std::string, Quad> m;
    if (!var.empty()) m[var] = value;
    return evalExactRec(n, m);
}
