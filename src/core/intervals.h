// Sets of real numbers as unions of intervals (with exact endpoint text for display).
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <limits>

struct Interval {
    double lo = 0, hi = 0;
    bool loClosed = false, hiClosed = false;
    std::string loText, hiText;  // exact text of endpoints ("" => decimal)
    bool loInf() const { return std::isinf(lo); }
    bool hiInf() const { return std::isinf(hi); }
};

class IntervalSet {
public:
    std::vector<Interval> parts;  // sorted, disjoint after normalize()

    static IntervalSet empty() { return IntervalSet(); }
    static IntervalSet all();
    static IntervalSet point(double v, const std::string& text = "");
    // (lo, hi) with closedness; use +-INFINITY for rays
    static IntervalSet make(double lo, bool loClosed, double hi, bool hiClosed, const std::string& loText = "",
                            const std::string& hiText = "");

    bool isEmpty() const { return parts.empty(); }
    bool isAll() const;
    bool contains(double x) const;

    IntervalSet intersect(const IntervalSet& o) const;
    IntervalSet unite(const IntervalSet& o) const;
    IntervalSet complement() const;
    IntervalSet removePoint(double v) const;

    void normalize();
    std::string intervalNotation() const;           // (−∞, 2] ∪ [3, ∞)
    std::string inequalityNotation(const std::string& var) const;  // x ≤ 2 or x ≥ 3
};

std::string boundText(double v, const std::string& exact);
bool nearlyEqual(double a, double b);
