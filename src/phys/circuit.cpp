#include "circuit.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <cstdio>
#include <cstdlib>

namespace phys {

namespace {
constexpr double kVt = 0.025852;
constexpr double kArcResistance = 5.0;     // spark gap: resistance of the ionised arc while it conducts
constexpr double kArcHoldCurrent = 1e-3;   // spark gap: the arc extinguishes once the current falls below this
inline double diodeN(PartType t) { return t == PartType::LED ? 2.0 : 1.5; }
inline double diodeIs(const CircuitPart& d) {
    double nvt = diodeN(d.type) * kVt;
    return 0.01 * std::exp(-std::max(d.value, 0.1) / nvt);   // forward voltage `value` at 10 mA
}
}  // namespace

Vec2 partTerminal(const CircuitPart& p, int term) {
    static const Vec2 dir[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    Vec2 d = dir[p.rot & 3] * (kPartLength * 0.5);
    return term == 0 ? p.pos - d : p.pos + d;
}

void Circuit::buildNodes() {
    // union-find over terminals (2 per part)
    int n = (int)parts_.size() * 2;
    std::vector<int> par(n);
    std::iota(par.begin(), par.end(), 0);
    std::function<int(int)> find = [&](int x) { return par[x] == x ? x : par[x] = find(par[x]); };
    auto idxOf = [&](int partId) {
        for (size_t i = 0; i < parts_.size(); i++)
            if (parts_[i].d.id == partId) return (int)i;
        return -1;
    };
    for (auto& w : wires_) {
        int a = idxOf(w.a), b = idxOf(w.b);
        if (a < 0 || b < 0) continue;
        par[find(a * 2 + (w.termA & 1))] = find(b * 2 + (w.termB & 1));
    }
    std::map<int, int> nodeOf;
    nodes_ = 0;
    for (int i = 0; i < n; i++) {
        int r = find(i);
        if (!nodeOf.count(r)) nodeOf[r] = nodes_++;
    }
    for (size_t i = 0; i < parts_.size(); i++) {
        parts_[i].n0 = nodeOf[find((int)i * 2)];
        parts_[i].n1 = nodeOf[find((int)i * 2 + 1)];
    }
}

void Circuit::load(const Scene& s) {
    parts_.clear();
    st_.clear();
    wires_ = s.wires;
    t_ = 0;
    for (auto& d : s.parts) {
        P p;
        p.d = d;
        if (d.type == PartType::Capacitor) p.vcap = d.value2;   // value2 = initial voltage V(terminal 1) - V(terminal 0), same sign convention as vcap and the reported v
        parts_.push_back(p);
    }
    for (auto& p : parts_) { PartState z; z.nodeA = z.nodeB = -1; st_[p.d.id] = z; }
    buildNodes();
    solve(1e9);   // DC operating point (capacitors act as open circuits)
    for (auto& p : parts_) if (p.d.type == PartType::Inductor) { p.il = p.d.value2; st_[p.d.id].i = p.il; st_[p.d.id].energy = 0.5 * p.d.value * p.il * p.il; }   // value2 = initial current
}

void Circuit::updateParams(const Scene& s) {
    bool same = s.parts.size() == parts_.size() && s.wires.size() == wires_.size();
    if (same)
        for (size_t i = 0; i < parts_.size(); i++)
            if (parts_[i].d.id != s.parts[i].id || parts_[i].d.type != s.parts[i].type) same = false;
    if (same)
        for (size_t i = 0; i < wires_.size(); i++)
            if (wires_[i].a != s.wires[i].a || wires_[i].b != s.wires[i].b || wires_[i].termA != s.wires[i].termA || wires_[i].termB != s.wires[i].termB) same = false;
    if (!same) { load(s); return; }
    for (size_t i = 0; i < parts_.size(); i++) parts_[i].d = s.parts[i];
}

const PartState* Circuit::state(int id) const {
    auto it = st_.find(id);
    return it == st_.end() ? nullptr : &it->second;
}

static bool gauss(std::vector<std::vector<double>>& A, std::vector<double>& b) {
    int n = (int)b.size();
    for (int c = 0; c < n; c++) {
        int piv = c;
        for (int r = c + 1; r < n; r++)
            if (std::fabs(A[r][c]) > std::fabs(A[piv][c])) piv = r;
        if (std::fabs(A[piv][c]) < 1e-300) return false;
        std::swap(A[c], A[piv]);
        std::swap(b[c], b[piv]);
        for (int r = c + 1; r < n; r++) {
            double f = A[r][c] / A[c][c];
            if (f == 0) continue;
            for (int k = c; k < n; k++) A[r][k] -= f * A[c][k];
            b[r] -= f * b[c];
        }
    }
    for (int r = n - 1; r >= 0; r--) {
        double s = b[r];
        for (int k = r + 1; k < n; k++) s -= A[r][k] * b[k];
        b[r] = s / A[r][r];
    }
    return true;
}

// Unknowns: node voltages (node 0 is ground -> removed), then one current per "branch" part
// (battery, ammeter, closed switch). Resistive parts are stamped as conductances.
bool Circuit::solveLinear(double dt, bool& converged) {
    converged = true;
    int nn = nodes_;
    if (nn == 0) { ok_ = true; volt_.clear(); return true; }
    // ground: negative terminal of the first battery, otherwise node 0
    int ground = 0;
    for (auto& p : parts_)
        if (p.d.type == PartType::Battery || p.d.type == PartType::ACSource) { ground = p.n0; break; }
    std::vector<int> vidx(nn, -1);
    int nv = 0;
    for (int i = 0; i < nn; i++)
        if (i != ground) vidx[i] = nv++;
    std::vector<int> branch(parts_.size(), -1);
    int nb = 0;
    for (size_t i = 0; i < parts_.size(); i++) {
        auto t = parts_[i].d.type;
        if (t == PartType::Battery || t == PartType::ACSource || t == PartType::Ammeter || (t == PartType::Switch && parts_[i].d.closed)) branch[i] = nb++;
    }
    int n = nv + nb;
    std::vector<std::vector<double>> A(n, std::vector<double>(n, 0.0));
    std::vector<double> b(n, 0.0);
    auto stampG = [&](int a, int c, double g) {
        int ia = vidx[a], ic = vidx[c];
        if (ia >= 0) A[ia][ia] += g;
        if (ic >= 0) A[ic][ic] += g;
        if (ia >= 0 && ic >= 0) { A[ia][ic] -= g; A[ic][ia] -= g; }
    };
    auto stampI = [&](int from, int to, double i) {   // current source pushing i from node `from` to node `to` through the element
        if (vidx[from] >= 0) b[vidx[from]] -= i;
        if (vidx[to] >= 0) b[vidx[to]] += i;
    };
    for (int i = 0; i < nn; i++)
        if (vidx[i] >= 0) A[vidx[i]][vidx[i]] += 1e-12;   // tiny leak keeps floating islands solvable
    const double Gopen = 1e-12;
    {   // Parts that are not connected to the ground node form islands. Pin one node of every island to 0 V through 1 S (exactly zero net current flows there), otherwise the
        // 1e-12 S leak sits next to conductances up to 1e6 S and rounding noise turns into absurd voltages. Islands that hold a current source get a feeble pin so that an
        // unusable source shows its huge voltage instead of being hidden.
        std::vector<int> par(nn);
        std::iota(par.begin(), par.end(), 0);
        std::function<int(int)> fnd = [&](int x) { return par[x] == x ? x : par[x] = fnd(par[x]); };
        std::vector<char> hasCS(nn, 0);
        for (auto& p : parts_) {
            bool conducts = false;
            switch (p.d.type) {
                case PartType::Resistor: case PartType::Rheostat: case PartType::Inductor: case PartType::Battery: case PartType::ACSource: case PartType::Ammeter: case PartType::Voltmeter: conducts = true; break;
                case PartType::Bulb: case PartType::Fuse: case PartType::Diode: case PartType::LED: conducts = !p.burned; break;
                case PartType::Switch: conducts = p.d.closed; break;
                case PartType::Capacitor: conducts = dt <= 1e8; break;
                case PartType::SparkGap: conducts = p.arcing; break;
                case PartType::CurrentSource: hasCS[p.n0] = hasCS[p.n1] = 1; break;
            }
            if (conducts) par[fnd(p.n0)] = fnd(p.n1);
        }
        std::vector<char> pinned(nn, 0), csRoot(nn, 0);
        for (int i = 0; i < nn; i++) if (hasCS[i]) csRoot[fnd(i)] = 1;
        int gr = fnd(ground);
        for (int i = 0; i < nn; i++) {
            int r = fnd(i);
            if (r == gr || pinned[r] || vidx[i] < 0) continue;
            pinned[r] = 1;
            A[vidx[i]][vidx[i]] += csRoot[r] ? 1e-9 : 1.0;
        }
    }
    for (size_t i = 0; i < parts_.size(); i++) {
        P& p = parts_[i];
        int a = p.n0, c = p.n1;
        switch (p.d.type) {
            case PartType::Resistor: stampG(a, c, 1.0 / std::max(p.d.value, 1e-9)); break;
            case PartType::Bulb: stampG(a, c, p.burned ? Gopen : 1.0 / std::max(p.d.value, 1e-9)); break;
            case PartType::Voltmeter: stampG(a, c, 1e-9); break;
            case PartType::Rheostat: stampG(a, c, 1.0 / std::max(p.d.value * std::clamp(p.d.value2, 0.0, 1.0), 0.01)); break;
            case PartType::Fuse: stampG(a, c, p.burned ? Gopen : 1.0 / 0.02); break;
            case PartType::CurrentSource: stampG(a, c, Gopen); stampI(a, c, p.d.value); break;   // tiny internal conductance: an open circuit gives a huge but finite voltage, without perturbing a loaded source
            case PartType::Inductor: {
                double g = dt > 1e8 ? 1e6 : std::min(dt / std::max(p.d.value, 1e-9), 1e6);
                stampG(a, c, g);
                if (dt <= 1e8) stampI(a, c, p.il);
                break;
            }
            case PartType::Diode: case PartType::LED: {
                if (p.burned) { stampG(a, c, Gopen); break; }
                double nvt = diodeN(p.d.type) * kVt, Is = diodeIs(p.d);
                double vd = std::min(p.vd, 100 * nvt);
                double e = std::exp(vd / nvt);
                double g = Is / nvt * e + 1e-12, I = Is * (e - 1) + 1e-12 * vd;
                stampG(a, c, g);
                stampI(a, c, I - g * vd);
                break;
            }
            case PartType::Switch:
                if (!p.d.closed) stampG(a, c, Gopen);
                break;
            case PartType::SparkGap:
                stampG(a, c, p.arcing ? (1.0 / kArcResistance) : Gopen);
                break;
            case PartType::Capacitor: {
                // vcap = V(terminal 1) - V(terminal 0) of the previous step. Backward Euler: i(0->1) = -(C/dt) (w_new - w_old)
                if (dt > 1e8) stampG(a, c, Gopen);        // DC: open circuit
                else {
                    double g = p.d.value / dt;
                    stampG(a, c, g);
                    stampI(a, c, g * p.vcap);
                }
                break;
            }
            default: break;
        }
    }
    // branch rows:  V(c) - V(a) + r*I = E   (I flows a -> c through the part, i.e. out of the + terminal into the circuit)
    for (size_t i = 0; i < parts_.size(); i++) {
        if (branch[i] < 0) continue;
        P& p = parts_[i];
        int row = nv + branch[i];
        int a = p.n0, c = p.n1;
        double E = p.d.type == PartType::Battery ? p.d.value : (p.d.type == PartType::ACSource ? p.d.value * std::sin(2 * 3.14159265358979323846 * p.d.value2 * t_) : 0.0);
        double r = p.d.type == PartType::Battery ? p.d.value2 : (p.d.type == PartType::Switch || p.d.type == PartType::ACSource ? 1e-6 : 0.0);
        if (vidx[c] >= 0) A[row][vidx[c]] += 1;
        if (vidx[a] >= 0) A[row][vidx[a]] -= 1;
        A[row][row] += r;
        b[row] = E;
        // KCL: the branch current leaves node c and enters node a  (current flows a -> c inside the part)
        if (vidx[c] >= 0) A[vidx[c]][row] -= 1;
        if (vidx[a] >= 0) A[vidx[a]][row] += 1;
    }
    if (n == 0) { ok_ = true; volt_.assign(nn, 0.0); }
    else {
        std::vector<double> x = b;
        std::vector<std::vector<double>> A0 = A;
        ok_ = gauss(A, x);
        if (!ok_) {   // loops made only of ideal branches (two ammeters in parallel, a closed switch across an ammeter ...): give each branch a tiny, different resistance
            A = A0; x = b;
            for (int k = 0; k < nb; k++) A[nv + k][nv + k] += 1e-7 * (1 + k);
            ok_ = gauss(A, x);
        }
        if (!ok_) return false;
        volt_.assign(nn, 0.0);
        for (int i = 0; i < nn; i++) if (vidx[i] >= 0) volt_[i] = x[vidx[i]];
        // currents
        for (size_t i = 0; i < parts_.size(); i++) {
            P& p = parts_[i];
            PartState& s = st_[p.d.id];
            s.nodeA = p.n0; s.nodeB = p.n1;
            s.v = volt_[p.n1] - volt_[p.n0];
            switch (p.d.type) {
                case PartType::Battery: case PartType::ACSource: case PartType::Ammeter: case PartType::Switch:
                    s.i = (branch[i] >= 0) ? x[nv + branch[i]] : -s.v * Gopen;
                    break;
                case PartType::Resistor: s.i = (volt_[p.n0] - volt_[p.n1]) / std::max(p.d.value, 1e-9); break;
                case PartType::Bulb: s.i = p.burned ? 0.0 : (volt_[p.n0] - volt_[p.n1]) / std::max(p.d.value, 1e-9); break;
                case PartType::Voltmeter: s.i = (volt_[p.n0] - volt_[p.n1]) * 1e-9; break;
                case PartType::Capacitor: s.i = 0; break;
                case PartType::Rheostat: s.i = (volt_[p.n0] - volt_[p.n1]) / std::max(p.d.value * std::clamp(p.d.value2, 0.0, 1.0), 0.01); break;
                case PartType::Fuse: s.i = p.burned ? 0.0 : (volt_[p.n0] - volt_[p.n1]) / 0.02; break;
                case PartType::CurrentSource: s.i = p.d.value; break;
                case PartType::SparkGap: s.i = p.arcing ? (volt_[p.n0] - volt_[p.n1]) / kArcResistance : 0.0; break;
                case PartType::Inductor: {
                    double g = dt > 1e8 ? 1e6 : std::min(dt / std::max(p.d.value, 1e-9), 1e6);
                    s.i = g * (volt_[p.n0] - volt_[p.n1]) + (dt > 1e8 ? 0.0 : p.il);
                    break;
                }
                case PartType::Diode: case PartType::LED: {
                    if (p.burned) { s.i = 0; break; }
                    double nvt = diodeN(p.d.type) * kVt, Is = diodeIs(p.d);
                    double vnew = volt_[p.n0] - volt_[p.n1];
                    // Newton step with SPICE-style junction limiting
                    double vcrit = nvt * std::log(nvt / (std::sqrt(2.0) * Is));
                    double vl = vnew;
                    if (vnew > vcrit && std::fabs(vnew - p.vd) > 2 * nvt) {
                        if (p.vd > 0) { double arg = 1 + (vnew - p.vd) / nvt; vl = arg > 0 ? p.vd + nvt * std::log(arg) : vcrit; }
                        else vl = nvt * std::log(std::max(vnew / nvt, 1.0));
                    }
                    if (std::fabs(vnew - p.vd) > 1e-7 + 1e-5 * std::fabs(vnew)) converged = false;
                    p.vd = vl;
                    s.i = Is * (std::exp(std::min(vnew, 100 * nvt) / nvt) - 1) + 1e-12 * vnew;
                    break;
                }
            }
        }
    }
    // (re)compute states that need history, update capacitor voltages
    if (!commit_) return true;
    for (size_t i = 0; i < parts_.size(); i++) {
        P& p = parts_[i];
        PartState& s = st_[p.d.id];
        s.nodeA = p.n0; s.nodeB = p.n1;
        if (n == 0) { s.v = 0; s.i = 0; }
        if (p.d.type == PartType::Capacitor) {
            double wnew = volt_.empty() ? 0.0 : volt_[p.n1] - volt_[p.n0];
            if (dt <= 1e8) {
                s.i = -(p.d.value / dt) * (wnew - p.vcap);
                p.vcap = wnew;
            } else s.i = 0;
            s.v = p.vcap;
            s.charge = p.d.value * p.vcap;
            s.energy = 0.5 * p.d.value * p.vcap * p.vcap;
        }
        if (p.d.type == PartType::Inductor) { p.il = s.i; s.energy = 0.5 * p.d.value * s.i * s.i; }
        s.power = std::fabs(s.v * s.i);
        s.supplying = (p.d.type == PartType::Battery || p.d.type == PartType::ACSource) && s.v * s.i > 0;
        if (p.d.type == PartType::LED) {
            double imax = p.d.value2 > 0 ? p.d.value2 : 0.05;
            s.brightness = p.burned ? 0.0 : std::clamp(std::fabs(s.i) / 0.02, 0.0, 3.0);
            if (!p.burned && std::fabs(s.i) > imax) p.burned = true;
            s.burned = p.burned;
        }
        if (p.d.type == PartType::Fuse) {
            if (!p.burned && std::fabs(s.i) > p.d.value) p.burned = true;
            s.burned = p.burned;
        }
        if (p.d.type == PartType::SparkGap && dt <= 1e8) {   // skip the fictitious t=0 DC operating-point solve: a gap in parallel with an open capacitor is a floating node there, not a real voltage
            if (!p.arcing && std::fabs(s.v) >= std::max(p.d.value, 1.0)) p.arcing = true;
            else if (p.arcing && std::fabs(s.i) < kArcHoldCurrent) p.arcing = false;
            s.arcing = p.arcing;
        }
        if (p.d.type == PartType::Bulb) {
            double rated = p.d.value2 > 0 ? p.d.value2 : 5.0;
            s.brightness = p.burned ? 0.0 : s.power / rated;
            if (!p.burned && s.power > 4.0 * rated) p.burned = true;   // overdriven bulb blows
            s.burned = p.burned;
        }
    }
    return true;
}

bool Circuit::solve(double dt) {
    bool anyNL = false;
    for (auto& p : parts_) if ((p.d.type == PartType::Diode || p.d.type == PartType::LED) && !p.burned) anyNL = true;
    bool conv = true, ok = true;
    commit_ = false;
    if (anyNL) {
        for (int it = 0; it < 150; it++) {
            ok = solveLinear(dt, conv);
            if (!ok || conv) break;
        }
    }
    commit_ = true;
    return solveLinear(dt, conv) && ok;
}

void Circuit::step(double dt) {
    if (parts_.empty()) return;
    bool dyn = false;
    for (auto& p : parts_) if (p.d.type == PartType::ACSource || p.d.type == PartType::Inductor) dyn = true;
    int sub = dyn ? 8 : 1;
    for (int k = 0; k < sub; k++) { t_ += dt / sub; solve(dt / sub); }
}

double Circuit::totalSourcePower() const {
    double s = 0;
    for (auto& p : parts_) {
        auto it = st_.find(p.d.id);
        if (it != st_.end() && it->second.supplying) s += it->second.power;
    }
    return s;
}
double Circuit::totalLoadPower() const {
    double s = 0;
    for (auto& p : parts_) {
        auto it = st_.find(p.d.id);
        if (it == st_.end()) continue;
        if (p.d.type == PartType::Resistor || p.d.type == PartType::Bulb) s += it->second.power;
    }
    return s;
}

}  // namespace phys
