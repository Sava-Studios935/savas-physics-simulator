// Expression AST, parser, pretty printer and evaluators.
#pragma once
#include "rational.h"
#include "quad.h"
#include <memory>
#include <string>
#include <vector>
#include <set>
#include <map>

enum class Op { Num, Var, Const, Neg, Add, Sub, Mul, Div, Pow, Func };

struct Node;
using NodeP = std::shared_ptr<Node>;

struct Node {
    Op op = Op::Num;
    Rational num;      // Num
    std::string name;  // Var: variable name; Const: "pi"/"e"; Func: function name; Num: literal text as typed (optional)
    std::vector<NodeP> kids;
    mutable int slot = -1;  // variable slot for fast evaluation
};

NodeP mkNum(const Rational& r, const std::string& text = "");
NodeP mkVar(const std::string& name);
NodeP mkConst(const std::string& name);
NodeP mkUn(Op op, NodeP a);
NodeP mkBin(Op op, NodeP a, NodeP b);
NodeP mkFunc(const std::string& name, std::vector<NodeP> args);

enum class RelOp { Eq, Lt, Le, Gt, Ge, Ne };

struct Statement {
    bool hasRelation = false;
    NodeP lhs, rhs;  // rhs null if no relation
    RelOp op = RelOp::Eq;
};

// Parsing. All throw MathError with a readable message (including character positions).
NodeP parseExpression(const std::string& text);
Statement parseStatement(const std::string& text);
std::vector<std::string> splitStatements(const std::string& text);  // by ';' and newlines, trims empties
std::string normalizeInput(const std::string& text);

// Printing
struct Subst {
    std::string var;
    std::string text;
    bool atomic = true;  // no parentheses needed
    const Subst* next = nullptr;  // chain for several variables
};
std::string printNode(const NodeP& n, const Subst* s = nullptr);
std::string relText(RelOp op);  // "=", "<", "≤", ...
RelOp flipRel(RelOp op);        // for multiplying by a negative number
RelOp swapRel(RelOp op);        // for swapping sides (a<b ↔ b>a): same as flipRel

// Queries
void collectVars(const NodeP& n, std::set<std::string>& out);
bool containsVar(const NodeP& n, const std::string& v);
bool containsFunc(const NodeP& n, const std::string& fname);
bool isKnownFunction(const std::string& name);

// Evaluation
double evalNode(const NodeP& n, const std::map<std::string, double>& vars);
// Fast evaluation after binding variable names to slots.
void bindVars(const NodeP& n, const std::vector<std::string>& names);
double evalBound(const Node* n, const double* vals);
// Exact evaluation in Q(sqrt m); throws MathError if not representable.
Quad evalExact(const NodeP& n, const std::string& var, const Quad& value);
Quad evalExactMap(const NodeP& n, const std::map<std::string, Quad>& vars);
