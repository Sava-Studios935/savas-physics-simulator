#include "intervals.h"
#include "poly.h"
#include <algorithm>

static const double INF = std::numeric_limits<double>::infinity();

bool nearlyEqual(double a, double b) {
    if (std::isinf(a) || std::isinf(b)) return a == b;
    return std::fabs(a - b) <= 1e-9 * (1.0 + std::max(std::fabs(a), std::fabs(b)));
}

IntervalSet IntervalSet::all() {
    IntervalSet s;
    Interval i;
    i.lo = -INF;
    i.hi = INF;
    s.parts.push_back(i);
    return s;
}
IntervalSet IntervalSet::point(double v, const std::string& text) {
    IntervalSet s;
    Interval i;
    i.lo = i.hi = v;
    i.loClosed = i.hiClosed = true;
    i.loText = i.hiText = text;
    s.parts.push_back(i);
    return s;
}
IntervalSet IntervalSet::make(double lo, bool lc, double hi, bool hc, const std::string& lt, const std::string& ht) {
    IntervalSet s;
    if (lo > hi) return s;
    if (nearlyEqual(lo, hi) && !(lc && hc)) return s;
    Interval i;
    i.lo = lo;
    i.hi = hi;
    i.loClosed = std::isinf(lo) ? false : lc;
    i.hiClosed = std::isinf(hi) ? false : hc;
    i.loText = lt;
    i.hiText = ht;
    s.parts.push_back(i);
    return s;
}

bool IntervalSet::isAll() const {
    return parts.size() == 1 && std::isinf(parts[0].lo) && std::isinf(parts[0].hi);
}

bool IntervalSet::contains(double x) const {
    for (auto& p : parts) {
        bool aboveLo = x > p.lo || (nearlyEqual(x, p.lo) && p.loClosed);
        bool belowHi = x < p.hi || (nearlyEqual(x, p.hi) && p.hiClosed);
        if (nearlyEqual(x, p.lo) && !p.loClosed) aboveLo = false;
        if (nearlyEqual(x, p.hi) && !p.hiClosed) belowHi = false;
        if (aboveLo && belowHi) return true;
    }
    return false;
}

void IntervalSet::normalize() {
    std::sort(parts.begin(), parts.end(), [](const Interval& a, const Interval& b) {
        if (!nearlyEqual(a.lo, b.lo)) return a.lo < b.lo;
        return a.loClosed && !b.loClosed;
    });
    std::vector<Interval> out;
    for (auto& p : parts) {
        if (out.empty()) {
            out.push_back(p);
            continue;
        }
        Interval& c = out.back();
        bool overlap = p.lo < c.hi && !nearlyEqual(p.lo, c.hi);
        bool touch = nearlyEqual(p.lo, c.hi) && (c.hiClosed || p.loClosed);
        if (overlap || touch) {
            if (p.hi > c.hi && !nearlyEqual(p.hi, c.hi)) {
                c.hi = p.hi;
                c.hiClosed = p.hiClosed;
                c.hiText = p.hiText;
            } else if (nearlyEqual(p.hi, c.hi)) {
                c.hiClosed = c.hiClosed || p.hiClosed;
            }
        } else {
            out.push_back(p);
        }
    }
    parts = out;
}

IntervalSet IntervalSet::unite(const IntervalSet& o) const {
    IntervalSet r;
    r.parts = parts;
    r.parts.insert(r.parts.end(), o.parts.begin(), o.parts.end());
    r.normalize();
    return r;
}

IntervalSet IntervalSet::intersect(const IntervalSet& o) const {
    IntervalSet r;
    for (auto& a : parts)
        for (auto& b : o.parts) {
            Interval c;
            // lower bound
            if (nearlyEqual(a.lo, b.lo)) {
                c.lo = a.lo;
                c.loClosed = a.loClosed && b.loClosed;
                c.loText = a.loText.empty() ? b.loText : a.loText;
            } else if (a.lo > b.lo) {
                c.lo = a.lo;
                c.loClosed = a.loClosed;
                c.loText = a.loText;
            } else {
                c.lo = b.lo;
                c.loClosed = b.loClosed;
                c.loText = b.loText;
            }
            if (nearlyEqual(a.hi, b.hi)) {
                c.hi = a.hi;
                c.hiClosed = a.hiClosed && b.hiClosed;
                c.hiText = a.hiText.empty() ? b.hiText : a.hiText;
            } else if (a.hi < b.hi) {
                c.hi = a.hi;
                c.hiClosed = a.hiClosed;
                c.hiText = a.hiText;
            } else {
                c.hi = b.hi;
                c.hiClosed = b.hiClosed;
                c.hiText = b.hiText;
            }
            if (c.lo < c.hi && !nearlyEqual(c.lo, c.hi))
                r.parts.push_back(c);
            else if (nearlyEqual(c.lo, c.hi) && c.loClosed && c.hiClosed)
                r.parts.push_back(c);
        }
    r.normalize();
    return r;
}

IntervalSet IntervalSet::complement() const {
    IntervalSet s = *this;
    s.normalize();
    IntervalSet r;
    double cur = -INF;
    bool curClosed = false;  // is the point `cur` itself part of the complement-start (i.e. previous interval's hi was open)
    std::string curText;
    bool first = true;
    for (auto& p : s.parts) {
        if (first) {
            if (!std::isinf(p.lo)) {
                Interval i;
                i.lo = -INF;
                i.hi = p.lo;
                i.hiClosed = !p.loClosed;
                i.hiText = p.loText;
                r.parts.push_back(i);
            }
            first = false;
        } else {
            Interval i;
            i.lo = cur;
            i.loClosed = curClosed;
            i.loText = curText;
            i.hi = p.lo;
            i.hiClosed = !p.loClosed;
            i.hiText = p.loText;
            r.parts.push_back(i);
        }
        cur = p.hi;
        curClosed = !p.hiClosed;
        curText = p.hiText;
    }
    if (first) return all();
    if (!std::isinf(cur)) {
        Interval i;
        i.lo = cur;
        i.loClosed = curClosed;
        i.loText = curText;
        i.hi = INF;
        r.parts.push_back(i);
    }
    return r;
}

IntervalSet IntervalSet::removePoint(double v) const {
    IntervalSet pt = point(v);
    return intersect(pt.complement());
}

std::string boundText(double v, const std::string& exact) {
    if (v == INF) return "\xE2\x88\x9E";
    if (v == -INF) return "\xE2\x88\x92\xE2\x88\x9E";
    if (!exact.empty()) return exact;
    return fmtDouble(v, 6);
}

std::string IntervalSet::intervalNotation() const {
    if (parts.empty()) return "\xE2\x88\x85";  // ∅
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) {
        const Interval& p = parts[i];
        if (i) out += " \xE2\x88\xAA ";
        if (!std::isinf(p.lo) && nearlyEqual(p.lo, p.hi) && p.loClosed && p.hiClosed) {
            out += "{" + boundText(p.lo, p.loText) + "}";
            continue;
        }
        out += (p.loClosed ? "[" : "(") + boundText(p.lo, p.loText) + ", " + boundText(p.hi, p.hiText) +
               (p.hiClosed ? "]" : ")");
    }
    return out;
}

std::string IntervalSet::inequalityNotation(const std::string& var) const {
    if (parts.empty()) return "no solution";
    if (isAll()) return "all real numbers";
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) {
        const Interval& p = parts[i];
        if (i) out += "  or  ";
        if (!std::isinf(p.lo) && nearlyEqual(p.lo, p.hi) && p.loClosed && p.hiClosed) {
            out += var + " = " + boundText(p.lo, p.loText);
        } else if (std::isinf(p.lo)) {
            out += var + (p.hiClosed ? " \xE2\x89\xA4 " : " < ") + boundText(p.hi, p.hiText);
        } else if (std::isinf(p.hi)) {
            out += var + (p.loClosed ? " \xE2\x89\xA5 " : " > ") + boundText(p.lo, p.loText);
        } else {
            out += boundText(p.lo, p.loText) + (p.loClosed ? " \xE2\x89\xA4 " : " < ") + var +
                   (p.hiClosed ? " \xE2\x89\xA4 " : " < ") + boundText(p.hi, p.hiText);
        }
    }
    return out;
}
