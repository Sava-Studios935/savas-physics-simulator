// DC / RC circuit solver (modified nodal analysis). Parts are placed in the world and joined by wires.
#pragma once
#include "scene.h"
#include <map>
#include <vector>

namespace phys {

constexpr double kPartLength = 1.2;   // metres between the two terminals of a part

Vec2 partTerminal(const CircuitPart& p, int term);   // world position of terminal 0 / 1

struct PartState {
    double v = 0;            // voltage across the part: V(terminal 1) - V(terminal 0)
    double i = 0;            // current through the part, from terminal 0 to terminal 1
    double power = 0;        // |v * i|
    bool supplying = false;  // true when the part delivers power (battery)
    bool burned = false;     // bulb blown
    double brightness = 0;   // bulb: P / P_rated (1 = normal)
    double charge = 0;       // capacitor: stored charge
    double energy = 0;       // capacitor: stored energy
    int nodeA = -1, nodeB = -1;
    double flux = 0;         // inductor: stored energy 0.5 L i^2 is in `energy`
    bool arcing = false;     // spark gap: currently ionised/conducting
};

class Circuit {
public:
    void load(const Scene& s);                      // (re)build topology, capacitors start at their initial voltage
    void updateParams(const Scene& s);              // live edits (values, switch state) without resetting capacitor voltages
    void step(double dt);                           // advance by dt (backward Euler for capacitors) and solve
    bool empty() const { return parts_.empty(); }
    const PartState* state(int partId) const;
    double nodeVoltage(int node) const { return node >= 0 && node < (int)volt_.size() ? volt_[node] : 0.0; }
    int nodeCount() const { return nodes_; }
    double totalSourcePower() const;
    double totalLoadPower() const;
    double time() const { return t_; }
    bool solved() const { return ok_; }

private:
    struct P { CircuitPart d; int n0 = -1, n1 = -1; double vcap = 0; bool burned = false; double vd = 0, il = 0; bool arcing = false; };
    bool solve(double dt);
    bool solveLinear(double dt, bool& converged);
    std::vector<P> parts_;
    std::map<int, PartState> st_;
    std::vector<double> volt_;
    std::vector<CircuitWire> wires_;
    int nodes_ = 0;
    double t_ = 0;
    bool commit_ = true;
    bool ok_ = true;
    void buildNodes();
};

}  // namespace phys
