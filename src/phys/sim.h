// Deterministic 2D physics simulation (Box2D) with explicit force bookkeeping.
#pragma once
#include "scene.h"
#include "circuit.h"
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>

class b2World;
class b2Body;
class b2MouseJoint;
class b2Contact;

namespace phys {

// All forces on one body in newtons (world frame). Contact forces are measured from the solver impulses.
struct ForceSet {
    Vec2 weight;      // m*g
    Vec2 normal;      // sum of normal (support) forces from contacts
    Vec2 friction;    // sum of friction forces from contacts
    Vec2 drag;        // air resistance
    Vec2 applied;     // user-applied force (+ mouse grab)
    Vec2 electric;    // q*E + Coulomb forces
    Vec2 gravity;     // mutual gravitational attraction between bodies
    Vec2 buoyancy;    // upthrust from the liquid
    Vec2 constraint;  // joint forces (rod / rope tension, spring, pivot reaction ...)
    Vec2 net;         // vector sum of everything above
    bool inContact = false;
    bool frictionStatic = true;   // static (sticking/rolling) or kinetic (sliding)
    double frictionLimit = 0;     // mu * |N| (max static friction, or kinetic friction when sliding)
    Vec2 contactPoint;            // average contact point (world)
    Vec2 surfaceNormal;           // unit normal pointing from the surface into the body
    double torque = 0;            // net torque about centre of mass (contact friction + applied)
};

struct ContactInfo {
    Vec2 point;
    Vec2 normalForce;    // force on this body
    Vec2 frictionForce;  // force on this body
    int otherId = -1;    // other object id (or -1 if static background)
    bool slipping = false;
};

struct BodyState {
    int id = 0;
    bool dynamic = true;
    Vec2 pos, vel;
    double angle = 0, angVel = 0;
    double mass = 0, inertia = 0;
    Vec2 accel;            // net force / mass
    Vec2 measuredAccel;    // finite difference of velocity (smoothed)
    double keTrans = 0, keRot = 0, pe = 0;
    Vec2 momentum;
    double angMomentum = 0;
    double gamma = 1;      // Lorentz factor
    ForceSet f;
};

struct HistorySample {
    float t, x, y, vx, vy, speed, ax, ay, ke, pe, fnet, fnormal, ffric, fdrag;
};

struct JointView {
    int id = 0;
    JointType type = JointType::Pivot;
    Vec2 pA, pB;             // anchors (world)
    Vec2 groundA, groundB;   // pulley wheels (world)
    double length = 0;       // current distance (Rod/Rope/Spring)
    double restLength = 0;
    Vec2 reaction;           // force on body B
    double tension = 0;      // |reaction| for rods, ropes, springs
    bool taut = true;
    double angleDeg = 0;     // Pivot: relative angle
    double angularSpeed = 0; // Pivot: relative angular speed (rad/s)
};

struct TorqueTerm {
    const char* name;
    Vec2 force;
    Vec2 point;
    double torque;           // (point - pivot) x force
};

struct ExplosionEvent {
    double time = 0;
    Vec2 pos;
    double energy = 0, fragKinetic = 0, blast = 0, heat = 0;
    int fragments = 0;
};

// Global quality knobs (set from the app settings; defaults reproduce the original behaviour).
struct SimQuality {
    int velIter = 14, posIter = 8;     // Box2D solver iterations per step
    int maxFragments = 400;            // oldest explosion fragments are removed above this count (0 = unlimited)
    bool fragSelfCollide = false;      // fragments of the same explosion collide with each other
    bool ccdAlways = false;            // continuous collision for every body (slower); otherwise only for fast bodies and fragments
};
SimQuality& simQuality();

class Simulation {
public:
    Simulation();
    ~Simulation();
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    // (Re)build the world from a scene description; time restarts at 0.
    void load(const Scene& s);
    void reset() { load(initial_); }
    const Scene& initial() const { return initial_; }

    // One fixed step (env.timeStep).
    void step();
    // Advance by real elapsed time * speed using fixed steps. Returns number of steps performed.
    int advance(double realDt, double speed, int maxSteps = 80);

    double time() const { return time_; }
    long stepCount() const { return steps_; }
    uint64_t stateHash() const;

    // Live parameter changes (do not reset the simulation).
    void setEnvironment(const Environment& e) { env_ = e; }
    const Environment& environment() const { return env_; }
    // Re-read material / force / mass parameters of existing objects from the scene (same ids).
    void syncParams(const Scene& s);
    // Write the current state (positions, velocities) into a scene's initial conditions.
    void captureTo(Scene& s) const;

    // Queries
    std::vector<int> ids() const;
    const BodyState* state(int id) const;
    const std::vector<HistorySample>& history(int id) const;
    const std::vector<Vec2>& trail(int id) const;
    const std::vector<ContactInfo>& contacts(int id) const;
    const ObjectDesc* desc(int id) const;                 // also finds fragments created by explosions
    std::vector<JointView> jointViews() const;
    std::vector<TorqueTerm> torqueTerms(int bodyId, Vec2 pivot) const;   // moment of every force about a pivot
    const std::vector<ExplosionEvent>& explosions() const { return explosions_; }
    const Circuit& circuit() const { return circuit_; }
    void detonate(int id);                                // explode now (manual trigger)
    double totalKinetic() const;                          // relativistic kinetic energy of all moving bodies
    // Relativistic force law helper (exposed for tests): force that a Newtonian integrator must apply for one
    // step so that the momentum p = gamma*m*v changes by exactly F*dt.
    static Vec2 relativisticForce(Vec2 v, Vec2 F, double m, double dt);
    void clearTrails();

    // Mouse interaction
    int pick(Vec2 p, double tolerance) const;        // topmost object id under p (or -1)
    bool grabBegin(int id, Vec2 worldPoint);
    void grabMove(Vec2 worldPoint);
    void grabEnd();
    bool grabbing() const { return grabId_ >= 0; }
    int grabId() const { return grabId_; }

    // Electricity helpers (all in SI)
    Vec2 electricFieldAt(Vec2 p, int excludeId = -1) const;
    Vec2 magneticFieldAt(Vec2 p, int excludeId = -1) const;   // in-plane field (tesla) of all magnets (dipoles)
    double potentialAt(Vec2 p, int excludeId = -1) const;

    struct Rec;  // implementation detail (public so the contact listener can use it)

private:
    friend class ContactTracker;
    friend class JointWatcher;
    void destroyWorld();
    Rec* createRec(const ObjectDesc& d);
    void createJoints(const Scene& s);
    void explode(Rec* r);
    void removeRec(Rec* r);
    void computeAppliedForces(Rec& r);
    void finishStep();
    void updateMassData(Rec& r);

    Scene initial_;
    Environment env_;
    std::unique_ptr<b2World> world_;
    b2Body* ground_ = nullptr;
    std::vector<std::unique_ptr<Rec>> recs_;
    std::unordered_map<int, Rec*> byId_;
    std::unordered_map<b2Contact*, bool> slipMap_;
    std::unique_ptr<class ContactTracker> tracker_;
    double time_ = 0;
    double acc_ = 0;
    long steps_ = 0;
    b2MouseJoint* mouse_ = nullptr;
    int grabId_ = -1;
    struct JointRec;
    std::vector<std::unique_ptr<JointRec>> joints_;
    std::unique_ptr<class JointWatcher> watcher_;
    std::vector<ExplosionEvent> explosions_;
    Circuit circuit_;
    int nextFragId_ = 1000000;
    std::vector<int> fragOrder_;   // ids of explosion fragments, oldest first
    int explosionSeq_ = 0;
    static const std::vector<HistorySample> kEmptyHist;
    static const std::vector<Vec2> kEmptyTrail;
    static const std::vector<ContactInfo> kEmptyContacts;
};

}  // namespace phys
