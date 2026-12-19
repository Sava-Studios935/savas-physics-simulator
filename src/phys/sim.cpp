#include "sim.h"
#include "geom.h"
#include <box2d/box2d.h>
#include <algorithm>
#include <cstring>

namespace phys {

const std::vector<HistorySample> Simulation::kEmptyHist;
const std::vector<Vec2> Simulation::kEmptyTrail;
const std::vector<ContactInfo> Simulation::kEmptyContacts;

static inline Vec2 toV(const b2Vec2& v) { return Vec2(v.x, v.y); }
static inline b2Vec2 toB(const Vec2& v) { return b2Vec2((float)v.x, (float)v.y); }

static double gammaOf(Vec2 v) {
    double b2 = v.len2() / (kC * kC);
    return b2 < 1.0 ? 1.0 / std::sqrt(1.0 - b2) : 1e9;
}
// kinetic energy (J) of a body with rest mass m moving at v:  (gamma-1) m c^2 = m v^2 gamma^2 / (gamma+1)
static double kineticEnergy(double m, Vec2 v) {
    double g = gammaOf(v);
    return m * v.len2() * g * g / (g + 1.0);
}
static double boundRadius(const ObjectDesc& d) {
    if (d.shape == ShapeType::Circle) return d.radius;
    if (d.shape == ShapeType::Chain) return 0;
    double r = 0;
    for (auto& p : localPolygon(d)) r = std::max(r, p.len());
    return r;
}

Vec2 Simulation::relativisticForce(Vec2 v, Vec2 F, double m, double dt) {
    double g = gammaOf(v);
    Vec2 p = v * (g * m);
    Vec2 p2 = p + F * dt;
    double pm2 = p2.len2();
    Vec2 v2 = p2 * (1.0 / std::sqrt(m * m + pm2 / (kC * kC)));
    return (v2 - v) * (m / dt);
}

// submerged part of a body (2D area, i.e. per metre of depth) below the liquid surface y = level
struct Submerged { double area = 0; Vec2 centroid; double total = 0; };

struct Simulation::Rec {
    int id = 0;
    ObjectDesc desc;
    b2Body* body = nullptr;
    bool dynamic = true;
    bool fragment = false;
    double appliedMass = -1;
    InertiaModel appliedInertia = InertiaModel::Disk;
    double appliedInertiaCustom = 0;

    // per-step accumulators (filled by the contact listener)
    std::vector<ContactInfo> stepContacts;
    double stepMuNormalSum = 0;  // sum of mu*|Fn|
    bool stepSlip = false;
    Vec2 mouseForce;
    Vec2 stepConstraint;
    double buoyTorque = 0;
    Vec2 buoyPoint;

    // results
    ForceSet raw;      // forces of the last step
    BodyState st;      // smoothed values
    bool havePrev = false;
    Vec2 prevVel;
    std::vector<ContactInfo> contacts;
    std::vector<HistorySample> hist;
    std::vector<Vec2> trail;
};

struct Simulation::JointRec {
    JointDesc d;
    b2Joint* j = nullptr;
    Rec* ra = nullptr;
    Rec* rb = nullptr;
    double restLength = 0;
};

class JointWatcher : public b2DestructionListener {
public:
    Simulation* sim = nullptr;
    void SayGoodbye(b2Fixture*) override {}
    void SayGoodbye(b2Joint* j) override;
};

class ContactTracker : public b2ContactListener {
public:
    Simulation* sim = nullptr;

    static Simulation::Rec* rec(b2Body* b) { return reinterpret_cast<Simulation::Rec*>(b->GetUserData().pointer); }

    void EndContact(b2Contact* c) override { sim->slipMap_.erase(c); }

    void PreSolve(b2Contact* c, const b2Manifold*) override {
        b2Body* ba = c->GetFixtureA()->GetBody();
        b2Body* bb = c->GetFixtureB()->GetBody();
        Simulation::Rec* ra = rec(ba);
        Simulation::Rec* rb = rec(bb);
        if (!ra || !rb) return;
        const Environment& env = sim->env_;
        double ms = std::sqrt(std::max(0.0, ra->desc.muStatic) * std::max(0.0, rb->desc.muStatic)) * env.frictionScale;
        double mk = std::sqrt(std::max(0.0, ra->desc.muKinetic) * std::max(0.0, rb->desc.muKinetic)) * env.frictionScale;
        b2WorldManifold wm;
        c->GetWorldManifold(&wm);
        int n = c->GetManifold()->pointCount;
        double vtMax = 0;
        b2Vec2 nrm = wm.normal;
        for (int i = 0; i < n; i++) {
            b2Vec2 va = ba->GetLinearVelocityFromWorldPoint(wm.points[i]);
            b2Vec2 vb = bb->GetLinearVelocityFromWorldPoint(wm.points[i]);
            b2Vec2 rel = vb - va;
            float vn = b2Dot(rel, nrm);
            b2Vec2 vt = rel - vn * nrm;
            vtMax = std::max(vtMax, (double)vt.Length());
        }
        bool slip = vtMax > 0.02;
        c->SetFriction((float)(slip ? mk : ms));
        double e = std::max(ra->desc.restitution, rb->desc.restitution) * env.restitutionScale;
        c->SetRestitution((float)std::min(1.0, std::max(0.0, e)));
        sim->slipMap_[c] = slip;
    }

    void PostSolve(b2Contact* c, const b2ContactImpulse* imp) override {
        b2Body* ba = c->GetFixtureA()->GetBody();
        b2Body* bb = c->GetFixtureB()->GetBody();
        Simulation::Rec* ra = rec(ba);
        Simulation::Rec* rb = rec(bb);
        if (!ra || !rb) return;
        b2WorldManifold wm;
        c->GetWorldManifold(&wm);
        int n = std::min<int>(c->GetManifold()->pointCount, imp->count);
        if (n == 0) return;
        double dt = sim->env_.timeStep;
        Vec2 nrm = toV(wm.normal);
        Vec2 tan(nrm.y, -nrm.x);
        double sumN = 0, sumT = 0;
        Vec2 pt;
        for (int i = 0; i < n; i++) {
            double jn = imp->normalImpulses[i], jt = imp->tangentImpulses[i];
            sumN += jn;
            sumT += jt;
            pt += toV(wm.points[i]) * jn;
        }
        if (sumN > 1e-12) pt = pt / sumN;
        else pt = toV(wm.points[0]);
        Vec2 fN = nrm * (sumN / dt);
        Vec2 fT = tan * (sumT / dt);
        auto it = sim->slipMap_.find(c);
        bool slip = it != sim->slipMap_.end() && it->second;
        double muNow = c->GetFriction();
        // on body B the force is +, on body A it is -
        ContactInfo ib;
        ib.point = pt;
        ib.normalForce = fN;
        ib.frictionForce = fT;
        ib.otherId = ra->id;
        ib.slipping = slip;
        ContactInfo ia = ib;
        ia.normalForce = -fN;
        ia.frictionForce = -fT;
        ia.otherId = rb->id;
        if (rb->dynamic) {
            rb->stepContacts.push_back(ib);
            rb->stepMuNormalSum += muNow * fN.len();
            rb->stepSlip = rb->stepSlip || slip;
        }
        if (ra->dynamic) {
            ra->stepContacts.push_back(ia);
            ra->stepMuNormalSum += muNow * fN.len();
            ra->stepSlip = ra->stepSlip || slip;
        }
    }
};

Simulation::Simulation() {
    tracker_.reset(new ContactTracker());
    tracker_->sim = this;
    watcher_.reset(new JointWatcher());
    watcher_->sim = this;
}
Simulation::~Simulation() { destroyWorld(); }

void JointWatcher::SayGoodbye(b2Joint* j) {
    for (auto& jr : sim->joints_)
        if (jr->j == j) jr->j = nullptr;
}

void Simulation::destroyWorld() {
    mouse_ = nullptr;
    grabId_ = -1;
    joints_.clear();
    recs_.clear();
    byId_.clear();
    fragOrder_.clear();
    explosionSeq_ = 0;
    slipMap_.clear();
    ground_ = nullptr;
    explosions_.clear();
    world_.reset();
}

void Simulation::updateMassData(Rec& r) {
    if (!r.dynamic) return;
    b2MassData md;
    md.mass = (float)r.desc.mass;
    md.center.SetZero();
    md.I = (float)momentOfInertia(r.desc);
    r.body->SetMassData(&md);
    r.appliedMass = r.desc.mass;
    r.appliedInertia = r.desc.inertia;
    r.appliedInertiaCustom = r.desc.inertiaCustom;
}

namespace {
// closest solid along a segment (used so that explosion fragments never start inside the floor, a wall or a crate)
struct ClosestHit : b2RayCastCallback {
    float frac = 2.0f;
    b2Vec2 normal;
    float ReportFixture(b2Fixture*, const b2Vec2&, const b2Vec2& n, float f) override { frac = f; normal = n; return f; }
};
}  // namespace

SimQuality& simQuality() { static SimQuality q; return q; }

Simulation::Rec* Simulation::createRec(const ObjectDesc& dIn) {
    std::unique_ptr<Rec> r(new Rec());
    ObjectDesc d = dIn;
    clampSpeed(d);
    r->id = d.id;
    r->desc = d;
    r->dynamic = d.type == BodyType::Dynamic && d.shape != ShapeType::Chain;
    b2BodyDef bd;
    bd.type = r->dynamic ? b2_dynamicBody : b2_staticBody;
    bd.position = toB(d.pos);
    bd.angle = (float)d.angle;
    if (r->dynamic) {
        bd.linearVelocity = toB(d.vel);
        bd.angularVelocity = (float)d.angVel;
        bd.bullet = simQuality().ccdAlways;
        bd.fixedRotation = d.fixedRotation;
    }
    bd.userData.pointer = reinterpret_cast<uintptr_t>(r.get());
    b2Body* body = world_->CreateBody(&bd);
    r->body = body;
    double area = std::max(1e-6, shapeArea(d));
    double density = r->dynamic ? std::max(1e-12, d.mass) / area : 0.0;
    b2FixtureDef fd;
    fd.density = (float)std::min(density, 1e30);
    fd.friction = (float)d.muStatic;
    fd.restitution = (float)d.restitution;
    switch (d.shape) {
        case ShapeType::Circle: {
            b2CircleShape cs;
            cs.m_radius = (float)d.radius;
            fd.shape = &cs;
            body->CreateFixture(&fd);
            break;
        }
        case ShapeType::Chain: {
            std::vector<b2Vec2> pts;
            for (auto& p : d.points) pts.push_back(toB(p));
            if (pts.size() >= 2) {
                // two chains (forward + reversed) so both sides are solid, with correct ghost vertices
                b2ChainShape ch;
                ch.CreateChain(pts.data(), (int)pts.size(), pts.front() + (pts.front() - pts[1]), pts.back() + (pts.back() - pts[pts.size() - 2]));
                b2FixtureDef f2;
                f2.shape = &ch;
                f2.friction = (float)d.muStatic;
                f2.restitution = (float)d.restitution;
                body->CreateFixture(&f2);
                std::vector<b2Vec2> rev(pts.rbegin(), pts.rend());
                b2ChainShape ch2;
                ch2.CreateChain(rev.data(), (int)rev.size(), rev.front() + (rev.front() - rev[1]), rev.back() + (rev.back() - rev[rev.size() - 2]));
                f2.shape = &ch2;
                body->CreateFixture(&f2);
            }
            break;
        }
        default: {
            auto pieces = collisionPieces(d);
            double totalA = 0;
            for (auto& pc : pieces) totalA += std::fabs(polyArea(pc));
            for (auto& pc : pieces) {
                double pa = std::fabs(polyArea(pc));
                if (pa < 1e-7 || pc.size() < 3 || pc.size() > 32) continue;
                std::vector<b2Vec2> v;
                for (auto& p : pc) v.push_back(toB(p));
                b2PolygonShape ps;
                ps.Set(v.data(), (int)v.size());
                fd.shape = &ps;
                fd.density = (float)std::min(r->dynamic ? std::max(1e-12, d.mass) / std::max(1e-9, totalA) : 0.0, 1e30);
                body->CreateFixture(&fd);
            }
            break;
        }
    }
    updateMassData(*r);
    Rec* raw = r.get();
    byId_[r->id] = raw;
    recs_.push_back(std::move(r));
    return raw;
}

void Simulation::createJoints(const Scene& s) {
    for (const JointDesc& jd : s.joints) {
        Rec* A = jd.a >= 0 && byId_.count(jd.a) ? byId_[jd.a] : nullptr;
        Rec* B = jd.b >= 0 && byId_.count(jd.b) ? byId_[jd.b] : nullptr;
        if (jd.a >= 0 && !A) continue;
        if (jd.b >= 0 && !B) continue;
        if (!A && !B) continue;
        if (A && B && A == B) continue;
        b2Body* bA = A ? A->body : ground_;
        b2Body* bB = B ? B->body : ground_;
        auto worldOf = [&](Rec* r, Vec2 a) { return r ? toV(r->body->GetPosition()) + a.rot(r->body->GetAngle()) : a; };
        Vec2 wA = worldOf(A, jd.anchorA), wB = worldOf(B, jd.anchorB);
        double L = jd.length > 0 ? jd.length : (wB - wA).len();
        std::unique_ptr<JointRec> jr(new JointRec());
        jr->d = jd;
        jr->ra = A;
        jr->rb = B;
        jr->restLength = L;
        switch (jd.type) {
            case JointType::Pivot: {
                b2RevoluteJointDef def;
                def.bodyA = bA;
                def.bodyB = bB;
                def.localAnchorA = toB(jd.anchorA);
                def.localAnchorB = toB(jd.anchorB);
                def.referenceAngle = bB->GetAngle() - bA->GetAngle();
                def.enableLimit = jd.limit;
                def.lowerAngle = (float)(jd.lowerDeg * 3.14159265358979323846 / 180.0);
                def.upperAngle = (float)(jd.upperDeg * 3.14159265358979323846 / 180.0);
                def.enableMotor = jd.motor;
                def.motorSpeed = (float)jd.motorSpeed;
                def.maxMotorTorque = (float)jd.motorTorque;
                jr->j = world_->CreateJoint(&def);
                break;
            }
            case JointType::Rod:
            case JointType::Rope:
            case JointType::Spring: {
                b2DistanceJointDef def;
                def.bodyA = bA;
                def.bodyB = bB;
                def.localAnchorA = toB(jd.anchorA);
                def.localAnchorB = toB(jd.anchorB);
                def.length = (float)std::max(L, 0.01);
                if (jd.type == JointType::Rod) {
                    def.minLength = def.maxLength = def.length;
                } else if (jd.type == JointType::Rope) {
                    def.minLength = (float)b2_linearSlop;
                    def.maxLength = def.length;
                } else {
                    def.minLength = (float)b2_linearSlop;
                    def.maxLength = 1.0e7f;
                    def.stiffness = (float)jd.stiffness;
                    def.damping = (float)jd.damping;
                }
                jr->j = world_->CreateJoint(&def);
                break;
            }
            case JointType::Pulley: {
                b2PulleyJointDef def;
                def.Initialize(bA, bB, toB(jd.groundA), toB(jd.groundB), toB(wA), toB(wB), (float)std::max(0.01, jd.ratio));
                jr->j = world_->CreateJoint(&def);
                break;
            }
            case JointType::Weld: {
                b2WeldJointDef def;
                def.bodyA = bA;
                def.bodyB = bB;
                def.localAnchorA = toB(jd.anchorA);
                def.localAnchorB = toB(jd.anchorB);
                def.referenceAngle = bB->GetAngle() - bA->GetAngle();
                jr->j = world_->CreateJoint(&def);
                break;
            }
            case JointType::Slider: {
                b2PrismaticJointDef def;
                def.Initialize(bA, bB, toB(wA), toB(jd.axis.unit()));
                jr->j = world_->CreateJoint(&def);
                break;
            }
        }
        if (jr->j) joints_.push_back(std::move(jr));
    }
}

void Simulation::load(const Scene& s) {
    destroyWorld();
    initial_ = s;
    env_ = s.env;
    time_ = 0;
    steps_ = 0;
    acc_ = 0;
    nextFragId_ = 1000000;
    world_.reset(new b2World(b2Vec2(0, 0)));
    world_->SetAllowSleeping(false);
    world_->SetContinuousPhysics(true);
    world_->SetContactListener(tracker_.get());
    world_->SetDestructionListener(watcher_.get());
    b2BodyDef gd;
    ground_ = world_->CreateBody(&gd);

    for (const ObjectDesc& d : s.objects) createRec(d);
    createJoints(s);
    circuit_.load(s);

    // initial state / forces (weight only; contact forces appear after the first step)
    for (auto& r : recs_) {
        r->raw = ForceSet();
        computeAppliedForces(*r);
        r->body->SetAwake(true);
    }
    world_->ClearForces();
    for (auto& r : recs_) {
        BodyState& st = r->st;
        st.id = r->id;
        st.dynamic = r->dynamic;
        st.mass = r->dynamic ? r->desc.mass : 0;
        st.pos = toV(r->body->GetPosition());
        st.vel = toV(r->body->GetLinearVelocity());
        st.angle = r->body->GetAngle();
        st.angVel = r->body->GetAngularVelocity();
        st.inertia = r->dynamic ? r->body->GetInertia() : 0;
        st.f = r->raw;
        st.f.net = st.f.weight + st.f.drag + st.f.applied + st.f.electric + st.f.gravity + st.f.buoyancy;
        st.gamma = gammaOf(st.vel);
        st.accel = r->dynamic ? st.f.net / std::max(1e-300, st.mass) : Vec2();
        st.measuredAccel = st.accel;
        Vec2 g = env_.gravityVec();
        st.keTrans = kineticEnergy(st.mass, st.vel);
        st.keRot = 0.5 * st.inertia * st.angVel * st.angVel;
        st.pe = -st.mass * g.dot(st.pos);
        st.momentum = st.vel * (st.mass * st.gamma);
        st.angMomentum = st.inertia * st.angVel;
        r->trail.clear();
        r->trail.push_back(st.pos);
    }
}

static Submerged submergedPart(const ObjectDesc& d, Vec2 pos, double angle, double level) {
    Submerged out;
    if (d.shape == ShapeType::Circle) {
        double R = d.radius, h = level - (pos.y - R);
        out.total = 3.14159265358979323846 * R * R;
        if (h <= 0) return out;
        if (h >= 2 * R) { out.area = out.total; out.centroid = pos; return out; }
        double th = 2 * std::acos((R - h) / R);
        out.area = 0.5 * R * R * (th - std::sin(th));
        double cy = pos.y - 4 * R * std::pow(std::sin(th / 2), 3) / (3 * (th - std::sin(th)));
        out.centroid = Vec2(pos.x, cy);
        return out;
    }
    Vec2 sum;
    for (auto& pc : collisionPieces(d)) {
        Poly w;
        for (auto& p : pc) w.push_back(pos + p.rot(angle));
        out.total += std::fabs(polyArea(w));
        Poly c = clipY(w, level, true);
        if (c.size() < 3) continue;
        double a = std::fabs(polyArea(c));
        if (a < 1e-12) continue;
        out.area += a;
        sum += polyCentroid(c) * a;
    }
    if (out.area > 0) out.centroid = sum / out.area;
    return out;
}

void Simulation::computeAppliedForces(Rec& r) {
    if (!r.dynamic) return;
    const double dt = env_.timeStep;
    const double m = r.desc.mass;
    Vec2 g = env_.gravityVec();
    r.raw.weight = g * m;
    Vec2 pos = toV(r.body->GetPosition());
    Vec2 v = toV(r.body->GetLinearVelocity());
    // --- liquid (buoyancy and drag)
    double subFrac = 0;
    r.buoyTorque = 0;
    if (env_.fluidDensity > 0) {
        Submerged sm = submergedPart(r.desc, pos, r.body->GetAngle(), env_.fluidLevel);
        if (sm.area > 0) {
            subFrac = sm.total > 0 ? std::min(1.0, sm.area / sm.total) : 0;
            Vec2 Fb = g * (-env_.fluidDensity * sm.area);
            r.raw.buoyancy = Fb;
            r.buoyPoint = sm.centroid;
            r.buoyTorque = (sm.centroid - pos).cross(Fb);
        }
    }
    // --- drag in air (and liquid): quadratic + linear
    Vec2 vrel = v - env_.wind;
    double sp = vrel.len();
    double A = r.desc.refArea > 0 ? r.desc.refArea : autoRefArea(r.desc);
    double rhoEff = env_.airDensity * (1 - subFrac) + env_.fluidDensity * subFrac;
    double kq = 0.5 * rhoEff * r.desc.dragCd * A;
    double stokes = 0;   // viscous drag in the liquid: 6 pi eta R (R of the equal-area disk)
    if (env_.fluidDensity > 0 && subFrac > 0) stokes = 6.0 * 3.14159265358979 * env_.fluidViscosity * std::sqrt(A / 3.14159265358979) * subFrac;
    Vec2 Fd = vrel * (-(kq * sp + env_.linearDrag + stokes));
    double maxF = m * sp / dt;  // a drag force must never reverse the relative motion within one step
    if (Fd.len() > maxF) Fd = Fd * (maxF / std::max(1e-300, Fd.len()));
    r.raw.drag = Fd;
    r.raw.applied = r.desc.force;
    // --- electric
    Vec2 Fe = env_.electricField * r.desc.charge;
    if (env_.coulomb && r.desc.charge != 0) {
        const double soft2 = 0.02 * 0.02;
        for (auto& o : recs_) {
            if (o.get() == &r || o->desc.charge == 0) continue;
            Vec2 d = pos - toV(o->body->GetPosition());
            double r2 = d.len2() + soft2;
            double inv = 1.0 / (r2 * std::sqrt(r2));
            Fe += d * (env_.coulombK * r.desc.charge * o->desc.charge * inv);
        }
    }
    // --- magnetism: Lorentz force of a uniform B on moving charges, dipole-dipole forces and torques, soft iron
    double Tmag = 0;
    if (env_.bField != 0 && r.desc.charge != 0) Fe += Vec2(v.y, -v.x) * (r.desc.charge * env_.bField);
    if (r.desc.magnet != 0 || r.desc.ferro) {
        const double c = 1e-7;   // mu0 / 4 pi
        double Ri = boundRadius(r.desc);
        double ang = r.body->GetAngle();
        Vec2 mi = Vec2(std::cos(ang), std::sin(ang)) * r.desc.magnet;
        if (r.desc.magnet != 0) {
            for (auto& o : recs_) {
                if (o.get() == &r || o->desc.magnet == 0) continue;
                Vec2 d = pos - toV(o->body->GetPosition());
                double dist = d.len();
                if (dist < 1e-9) continue;
                double rr = std::max(dist, Ri + boundRadius(o->desc));
                Vec2 rh = d / dist, rv = rh * rr;
                double ao = o->body->GetAngle();
                Vec2 mj = Vec2(std::cos(ao), std::sin(ao)) * o->desc.magnet;
                double A = mj.dot(rv), B = mi.dot(rv), r2 = rr * rr, r5 = r2 * r2 * rr, r7 = r5 * r2;
                Fe += (rv * mj.dot(mi) / r5 + (mj * B + mi * A) / r5 - rv * (5.0 * A * B / r7)) * (3.0 * c);
                Vec2 Bj = (rh * (3.0 * mj.dot(rh)) - mj) * (c / (rr * r2));
                Tmag += mi.cross(Bj);
            }
        } else {
            double h = std::max(0.01, 0.05 * Ri);
            auto b2 = [&](Vec2 p) { return magneticFieldAt(p, r.id).len2(); };
            Vec2 grad((b2(pos + Vec2(h, 0)) - b2(pos - Vec2(h, 0))) / (2 * h), (b2(pos + Vec2(0, h)) - b2(pos - Vec2(0, h))) / (2 * h));
            Fe += grad * (0.5 * r.desc.ferroAlpha);
        }
    }
    r.raw.electric = Fe;
    // --- mutual gravitation
    if (env_.mutualGravity) {
        Vec2 Fg;
        double Ri = boundRadius(r.desc);
        for (auto& o : recs_) {
            if (o.get() == &r) continue;
            double mo = o->desc.mass;
            if (mo <= 0 || o->desc.shape == ShapeType::Chain) continue;
            Vec2 d = toV(o->body->GetPosition()) - pos;
            double dist = d.len();
            double dEff = std::max(dist, Ri + boundRadius(o->desc));   // no singularity when bodies touch
            if (dist < 1e-12) continue;
            Fg += d * (env_.bigG * m * mo / (dEff * dEff * dist));
        }
        r.raw.gravity = Fg;
    }
    Vec2 F = r.raw.weight + r.raw.drag + r.raw.applied + r.raw.electric + r.raw.gravity + r.raw.buoyancy;
    // --- special relativity: p = gamma m v
    if (v.len() > 3e4 || F.len() * dt / std::max(m, 1e-300) > 3e4) F = relativisticForce(v, F, m, dt);
    r.body->ApplyForceToCenter(toB(F), true);
    double tq = r.desc.torque + r.buoyTorque + Tmag;
    if (env_.fluidDensity > 0 && subFrac > 0 && env_.fluidViscosity > 0) {   // rotational viscous damping 8 pi eta R^3 w
        double Rr = std::sqrt(A / 3.14159265358979), w = r.body->GetAngularVelocity();
        double dq = -8.0 * 3.14159265358979 * env_.fluidViscosity * Rr * Rr * Rr * subFrac * w;
        double lim = r.body->GetInertia() * std::fabs(w) / dt;
        tq += std::clamp(dq, -lim, lim);
    }
    if (tq != 0) r.body->ApplyTorque((float)tq, true);
}

// ---- explosions ------------------------------------------------------------------------------------------
void Simulation::removeRec(Rec* r) {
    for (auto& jr : joints_) {
        if (jr->ra == r) jr->ra = nullptr;
        if (jr->rb == r) jr->rb = nullptr;
    }
    if (grabId_ == r->id) grabEnd();
    int id = r->id;
    world_->DestroyBody(r->body);
    byId_.erase(id);
    recs_.erase(std::remove_if(recs_.begin(), recs_.end(), [&](const std::unique_ptr<Rec>& p) { return p.get() == r; }), recs_.end());
}

void Simulation::detonate(int id) {
    auto it = byId_.find(id);
    if (it != byId_.end() && it->second->dynamic) explode(it->second);
}

void Simulation::explode(Rec* r) {
    ObjectDesc d = r->desc;
    const double m = d.mass;
    Vec2 c = toV(r->body->GetPosition());
    Vec2 v = toV(r->body->GetLinearVelocity());
    double ang = r->body->GetAngle();
    double E = std::max(0.0, d.blastEnergy);
    double fk = std::max(0.0, d.fragKinetic), bs = std::max(0.0, d.blastShare);
    if (fk + bs > 1.0) { double k = 1.0 / (fk + bs); fk *= k; bs *= k; }
    int N = std::max(2, std::min(200, d.fragments));
    double area = std::max(1e-4, shapeArea(d));
    removeRec(r);

    ExplosionEvent ev;
    ev.time = time_;
    ev.pos = c;
    ev.energy = E;
    ev.fragments = N;
    // fragments: equal masses, evenly spaced directions -> momentum is conserved exactly
    double mf = m / N;
    double rf = std::max(0.02, std::sqrt(area / (3.14159265358979323846 * N)) * 0.85);
    double ring = rf / std::sin(3.14159265358979323846 / N) * 1.02;
    double eFrag = E * fk;                 // total kinetic energy given to the fragments (centre-of-mass frame)
    double eEach = eFrag / N;
    double ratio = eEach / (mf * kC * kC);
    double vf;
    if (ratio < 1e-8) vf = std::sqrt(2 * eEach / mf);
    else { double gam = 1 + ratio; vf = kC * std::sqrt(1 - 1 / (gam * gam)); }
    vf = std::min(vf, kC * (1 - 1e-9));
    std::vector<int> fragIds;
    for (int k = 0; k < N; k++) {
        double phi = ang + 2 * 3.14159265358979323846 * k / N;
        Vec2 u(std::cos(phi), std::sin(phi));
        ObjectDesc f;
        f.id = nextFragId_++;
        f.name = d.name + " fragment";
        f.shape = ShapeType::Circle;
        f.radius = rf;
        f.mass = mf;
        f.pos = c + u * ring;
        {
            ClosestHit hit;
            Vec2 tip = c + u * (ring + rf * 1.05);
            if ((tip - c).len() > 1e-9) world_->RayCast(&hit, toB(c), toB(tip));
            if (hit.frac <= 1.0f) {
                // something solid is in the way: start just in front of it instead of inside it
                double reach = (tip - c).len() * hit.frac - rf * 1.05;
                f.pos = c + u * std::max(0.0, reach);
            }
        }
        f.vel = v + u * vf;
        f.muStatic = d.muStatic; f.muKinetic = d.muKinetic; f.restitution = d.restitution;
        f.dragCd = d.dragCd; f.refArea = 0;
        f.inertia = InertiaModel::Disk;
        f.color = d.color;
        f.type = BodyType::Dynamic;
        Rec* nr = createRec(f);
        nr->fragment = true;
        nr->body->SetBullet(true);
        if (!simQuality().fragSelfCollide)
            for (b2Fixture* fx = nr->body->GetFixtureList(); fx; fx = fx->GetNext()) {
                b2Filter fl = fx->GetFilterData();
                fl.groupIndex = (int16)(-(1 + (explosionSeq_ % 30000)));
                fx->SetFilterData(fl);
            }
        fragOrder_.push_back(f.id);
        nr->raw = ForceSet();
        computeAppliedForces(*nr);
        nr->st.id = nr->id; nr->st.dynamic = true; nr->st.mass = mf;
        nr->st.pos = f.pos; nr->st.vel = f.vel; nr->st.gamma = gammaOf(f.vel);
        nr->st.inertia = nr->body->GetInertia();
        nr->st.f = nr->raw;
        nr->trail.push_back(f.pos);
        fragIds.push_back(f.id);
    }
    explosionSeq_++;
    world_->ClearForces();
    ev.fragKinetic = eFrag;
    // keep the scene playable: drop the oldest fragments above the limit
    if (simQuality().maxFragments > 0) {
        while ((int)fragOrder_.size() > simQuality().maxFragments) {
            int oid = fragOrder_.front();
            fragOrder_.erase(fragOrder_.begin());
            auto it = byId_.find(oid);
            if (it != byId_.end()) removeRec(it->second);
        }
    }
    // blast wave: the fraction of the circular wave front intercepted by a body is its width / (2 pi d)
    double eBlast = E * bs, used = 0;
    struct Hit { Rec* r; double w; Vec2 u; };
    std::vector<Hit> hits;
    double wsum = 0;
    for (auto& o : recs_) {
        if (!o->dynamic || o->fragment) continue;
        Vec2 dvec = toV(o->body->GetPosition()) - c;
        double dist = std::max(dvec.len(), 0.05);
        double width = 2 * boundRadius(o->desc);
        double w = std::min(1.0, width / (2 * 3.14159265358979323846 * dist));
        hits.push_back({o.get(), w, dvec.len() > 1e-9 ? dvec.unit() : Vec2(0, 1)});
        wsum += w;
    }
    double norm = wsum > 1.0 ? 1.0 / wsum : 1.0;
    for (auto& h : hits) {
        double e = eBlast * h.w * norm;
        if (e <= 0) continue;
        Vec2 vb = toV(h.r->body->GetLinearVelocity());
        double mb = h.r->desc.mass;
        double vu = vb.dot(h.u);
        double dv = -vu + std::sqrt(vu * vu + 2 * e / mb);   // exact: kinetic energy rises by e
        Vec2 vn = vb + h.u * dv;
        double sp = vn.len(), vmax = kC * (1 - 1e-9);
        if (sp >= vmax) vn = vn * (vmax / sp);
        h.r->body->SetLinearVelocity(toB(vn));
        h.r->body->SetAwake(true);
        used += e;
    }
    ev.blast = used;
    ev.heat = E - eFrag - used;
    explosions_.push_back(ev);
}

double Simulation::totalKinetic() const {
    double e = 0;
    for (auto& r : recs_) {
        if (!r->dynamic) continue;
        e += kineticEnergy(r->desc.mass, toV(r->body->GetLinearVelocity())) + 0.5 * r->body->GetInertia() * r->body->GetAngularVelocity() * r->body->GetAngularVelocity();
    }
    return e;
}

void Simulation::step() {
    if (!world_) return;
    const double dt = env_.timeStep;
    // detonate charges whose fuse has run out
    {
        std::vector<Rec*> boom;
        for (auto& r : recs_)
            if (r->dynamic && r->desc.explosive && r->desc.fuse >= 0 && time_ + 1e-9 >= r->desc.fuse) boom.push_back(r.get());
        for (Rec* r : boom) explode(r);
    }
    for (auto& r : recs_) {
        r->stepContacts.clear();
        r->stepMuNormalSum = 0;
        r->stepSlip = false;
        r->stepConstraint = Vec2();
        r->raw = ForceSet();
        if (r->dynamic) {
            if (r->appliedMass != r->desc.mass || r->appliedInertia != r->desc.inertia || r->appliedInertiaCustom != r->desc.inertiaCustom)
                updateMassData(*r);
            r->prevVel = toV(r->body->GetLinearVelocity());
            r->havePrev = true;
        }
    }
    for (auto& r : recs_) computeAppliedForces(*r);
    if (mouse_) {
        Rec* gr = byId_.count(grabId_) ? byId_[grabId_] : nullptr;
        if (gr) gr->body->SetAwake(true);
    }
    // continuous collision only where it matters: fast bodies (they would jump through thin things), not resting piles
    if (!simQuality().ccdAlways)
        for (auto& r : recs_) {
            if (!r->dynamic || r->fragment) continue;
            b2Vec2 vv = r->body->GetLinearVelocity();
            r->body->SetBullet(vv.Length() * (float)dt > 0.4f * (float)boundRadius(r->desc));
        }
    world_->Step((float)dt, std::max(1, simQuality().velIter), std::max(1, simQuality().posIter));
    world_->ClearForces();
    // speed limit: nothing may reach c (a float cannot hold values closer than ~32 m/s at this speed)
    {
        const float vmaxf = (float)(kC * (1.0 - 1e-9));
        for (auto& r : recs_) {
            if (!r->dynamic) continue;
            b2Vec2 vv = r->body->GetLinearVelocity();
            float sp = vv.Length();
            if (!(sp < vmaxf)) r->body->SetLinearVelocity((sp > 0 ? vmaxf / sp : 0.f) * vv);
        }
    }
    // joint reaction forces (force on body B, opposite on body A)
    for (auto& jr : joints_) {
        if (!jr->j) continue;
        Vec2 R = toV(jr->j->GetReactionForce((float)(1.0 / dt)));
        if (jr->rb && jr->rb->dynamic) jr->rb->stepConstraint += R;
        if (jr->ra && jr->ra->dynamic) jr->ra->stepConstraint -= R;
    }
    circuit_.step(dt);
    time_ += dt;
    steps_++;
    finishStep();
}

void Simulation::finishStep() {
    const double dt = env_.timeStep;
    const double alpha = 1.0 - std::exp(-dt / 0.04);
    Vec2 g = env_.gravityVec();
    const long histEvery = std::max(1L, (long)std::llround(1.0 / 60.0 / dt));
    for (auto& rp : recs_) {
        Rec& r = *rp;
        if (!r.dynamic) {
            r.st.id = r.id;
            r.st.dynamic = false;
            r.st.pos = toV(r.body->GetPosition());
            r.st.angle = r.body->GetAngle();
            continue;
        }
        ForceSet& f = r.raw;
        Vec2 pos = toV(r.body->GetPosition());
        Vec2 com = toV(r.body->GetWorldCenter());
        Vec2 fn, ft, cp;
        double wsum = 0, torque = r.desc.torque + r.buoyTorque;
        bool inContact = false;
        for (auto& c : r.stepContacts) {
            fn += c.normalForce;
            ft += c.frictionForce;
            double w = c.normalForce.len() + 1e-12;
            cp += c.point * w;
            wsum += w;
            torque += (c.point - com).cross(c.normalForce + c.frictionForce);
            if (c.normalForce.len() > 1e-9) inContact = true;
        }
        f.normal = fn;
        f.friction = ft;
        f.constraint = r.stepConstraint;
        f.inContact = inContact;
        f.contactPoint = wsum > 0 ? cp / wsum : pos;
        f.surfaceNormal = fn.unit();
        f.frictionStatic = !r.stepSlip;
        f.frictionLimit = r.stepMuNormalSum;
        // mouse spring
        if (mouse_ && grabId_ == r.id) {
            Vec2 mf = toV(mouse_->GetReactionForce((float)(1.0 / dt)));
            f.applied += mf;
        }
        f.torque = torque;
        f.net = f.weight + f.normal + f.friction + f.drag + f.applied + f.electric + f.gravity + f.buoyancy + f.constraint;

        BodyState& st = r.st;
        st.id = r.id;
        st.dynamic = true;
        st.mass = r.desc.mass;
        st.inertia = r.body->GetInertia();
        st.pos = pos;
        st.vel = toV(r.body->GetLinearVelocity());
        st.gamma = gammaOf(st.vel);
        st.angle = r.body->GetAngle();
        st.angVel = r.body->GetAngularVelocity();
        auto lerp = [&](Vec2& dst, const Vec2& src) { dst = dst + (src - dst) * alpha; };
        bool first = (steps_ == 1) || r.hist.empty();
        ForceSet& s = st.f;
        if (first) {
            s = f;
        } else {
            lerp(s.weight, f.weight);
            lerp(s.normal, f.normal);
            lerp(s.friction, f.friction);
            lerp(s.drag, f.drag);
            lerp(s.applied, f.applied);
            lerp(s.electric, f.electric);
            lerp(s.gravity, f.gravity);
            lerp(s.buoyancy, f.buoyancy);
            lerp(s.constraint, f.constraint);
            s.frictionLimit += (f.frictionLimit - s.frictionLimit) * alpha;
            s.torque += (f.torque - s.torque) * alpha;
        }
        s.inContact = f.inContact || (s.normal.len() > 1e-3 * std::max(1.0, st.mass * g.len()) && !first);
        s.frictionStatic = f.frictionStatic;
        s.contactPoint = f.contactPoint;
        s.surfaceNormal = s.normal.unit();
        if (!f.inContact && s.normal.len() < 1e-3 * std::max(1.0, st.mass * g.len())) {
            s.inContact = false;
            s.normal = Vec2();
            s.friction = Vec2();
        }
        s.net = s.weight + s.normal + s.friction + s.drag + s.applied + s.electric + s.gravity + s.buoyancy + s.constraint;
        // acceleration: Newton's law for slow bodies, F/(gamma^3 m) along v and F/(gamma m) across v when relativistic
        if (st.gamma > 1.0 + 1e-9) {
            Vec2 u = st.vel.unit();
            double fpar = s.net.dot(u);
            Vec2 fperp = s.net - u * fpar;
            st.accel = u * (fpar / (st.gamma * st.gamma * st.gamma * std::max(1e-300, st.mass))) + fperp / (st.gamma * std::max(1e-300, st.mass));
        } else st.accel = s.net / std::max(1e-300, st.mass);
        Vec2 meas = (st.vel - r.prevVel) / dt;
        if (first) st.measuredAccel = meas;
        else lerp(st.measuredAccel, meas);
        st.keTrans = kineticEnergy(st.mass, st.vel);
        st.keRot = 0.5 * st.inertia * st.angVel * st.angVel;
        st.pe = -st.mass * g.dot(st.pos);
        if (env_.mutualGravity) {
            for (auto& o : recs_) {
                if (o.get() == &r || o->desc.mass <= 0 || o->desc.shape == ShapeType::Chain) continue;
                double dist = (toV(o->body->GetPosition()) - pos).len();
                double dEff = std::max(dist, boundRadius(r.desc) + boundRadius(o->desc));
                st.pe -= 0.5 * env_.bigG * st.mass * o->desc.mass / std::max(dEff, 1e-9);
            }
        }
        if (env_.fluidDensity > 0 && std::fabs(g.y) > 0) {
            // buoyancy potential: -integral of F_b dy (upthrust grows linearly with immersion); report mgh only
        }
        st.momentum = st.vel * (st.mass * st.gamma);
        st.angMomentum = st.inertia * st.angVel;
        r.contacts = r.stepContacts;

        if (steps_ % histEvery == 0) {
            HistorySample h;
            h.t = (float)time_;
            h.x = (float)st.pos.x;
            h.y = (float)st.pos.y;
            h.vx = (float)st.vel.x;
            h.vy = (float)st.vel.y;
            h.speed = (float)st.vel.len();
            h.ax = (float)st.accel.x;
            h.ay = (float)st.accel.y;
            h.ke = (float)(st.keTrans + st.keRot);
            h.pe = (float)st.pe;
            h.fnet = (float)s.net.len();
            h.fnormal = (float)s.normal.len();
            h.ffric = (float)s.friction.len();
            h.fdrag = (float)s.drag.len();
            r.hist.push_back(h);
            if (r.hist.size() > 6000) r.hist.erase(r.hist.begin(), r.hist.begin() + 1000);
            r.trail.push_back(st.pos);
            if (r.trail.size() > (r.fragment ? 400u : 3000u)) r.trail.erase(r.trail.begin(), r.trail.begin() + (r.fragment ? 100 : 500));
        }
    }
}

int Simulation::advance(double realDt, double speed, int maxSteps) {
    if (!world_) return 0;
    const double dt = env_.timeStep;
    acc_ += realDt * speed;
    int n = 0;
    while (acc_ >= dt && n < maxSteps) {
        step();
        acc_ -= dt;
        n++;
    }
    if (n >= maxSteps) acc_ = 0;  // running slower than real time: drop the backlog
    return n;
}

uint64_t Simulation::stateHash() const {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        for (int i = 0; i < 4; i++) {
            h ^= (u >> (8 * i)) & 0xFF;
            h *= 1099511628211ull;
        }
    };
    for (auto& r : recs_) {
        if (!r->dynamic) continue;
        b2Vec2 p = r->body->GetPosition(), v = r->body->GetLinearVelocity();
        mix(p.x);
        mix(p.y);
        mix(v.x);
        mix(v.y);
        mix(r->body->GetAngle());
        mix(r->body->GetAngularVelocity());
    }
    return h;
}

void Simulation::syncParams(const Scene& s) {
    env_.g = s.env.g;
    env_ = s.env;
    for (auto& r : recs_) {
        const ObjectDesc* d = s.find(r->id);
        if (!d) continue;
        ObjectDesc& o = r->desc;
        o.name = d->name;
        o.muStatic = d->muStatic;
        o.muKinetic = d->muKinetic;
        o.restitution = d->restitution;
        o.dragCd = d->dragCd;
        o.refArea = d->refArea;
        o.charge = d->charge;
        o.force = d->force;
        o.torque = d->torque;
        o.color = d->color;
        o.inertia = d->inertia;
        o.inertiaCustom = d->inertiaCustom;
        o.explosive = d->explosive;
        o.blastEnergy = d->blastEnergy;
        o.fuse = d->fuse;
        o.fragments = d->fragments;
        o.fragKinetic = d->fragKinetic;
        o.blastShare = d->blastShare;
        if (!r->dynamic) o.mass = d->mass;   // static bodies may still be gravity sources
        if (r->dynamic) {
            o.mass = d->mass;
            if (o.fixedRotation != d->fixedRotation) {
                o.fixedRotation = d->fixedRotation;
                r->body->SetFixedRotation(d->fixedRotation);
                updateMassData(*r);
            }
        }
        for (b2Fixture* f = r->body->GetFixtureList(); f; f = f->GetNext()) {
            f->SetFriction((float)o.muStatic);
            f->SetRestitution((float)o.restitution);
        }
    }
    circuit_.updateParams(s);
    // keep the stored initial scene in sync as well (parameters only)
    initial_.env = s.env;
    initial_.parts = s.parts;
}

void Simulation::captureTo(Scene& s) const {
    for (auto& r : recs_) {
        ObjectDesc* d = s.find(r->id);
        if (!d || !r->dynamic) continue;
        d->pos = toV(r->body->GetPosition());
        d->angle = r->body->GetAngle();
        d->vel = toV(r->body->GetLinearVelocity());
        d->angVel = r->body->GetAngularVelocity();
    }
}

std::vector<int> Simulation::ids() const {
    std::vector<int> v;
    for (auto& r : recs_) v.push_back(r->id);
    return v;
}
const BodyState* Simulation::state(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? nullptr : &it->second->st;
}
const std::vector<HistorySample>& Simulation::history(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? kEmptyHist : it->second->hist;
}
const std::vector<Vec2>& Simulation::trail(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? kEmptyTrail : it->second->trail;
}
const std::vector<ContactInfo>& Simulation::contacts(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? kEmptyContacts : it->second->contacts;
}
const ObjectDesc* Simulation::desc(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? nullptr : &it->second->desc;
}

std::vector<JointView> Simulation::jointViews() const {
    std::vector<JointView> out;
    const double dt = env_.timeStep;
    for (auto& jr : joints_) {
        if (!jr->j) continue;
        JointView v;
        v.id = jr->d.id;
        v.type = jr->d.type;
        v.pA = toV(jr->j->GetAnchorA());
        v.pB = toV(jr->j->GetAnchorB());
        v.restLength = jr->restLength;
        v.length = (v.pB - v.pA).len();
        v.reaction = toV(jr->j->GetReactionForce((float)(1.0 / dt)));
        v.tension = v.reaction.len();
        v.taut = v.tension > 1e-9;
        if (jr->d.type == JointType::Pulley) {
            auto* pj = static_cast<b2PulleyJoint*>(jr->j);
            v.groundA = toV(pj->GetGroundAnchorA());
            v.groundB = toV(pj->GetGroundAnchorB());
        }
        if (jr->d.type == JointType::Pivot) {
            auto* rj = static_cast<b2RevoluteJoint*>(jr->j);
            v.angleDeg = rj->GetJointAngle() * 180.0 / 3.14159265358979323846;
            v.angularSpeed = rj->GetJointSpeed();
        }
        out.push_back(v);
    }
    return out;
}

std::vector<TorqueTerm> Simulation::torqueTerms(int id, Vec2 pivot) const {
    std::vector<TorqueTerm> out;
    auto it = byId_.find(id);
    if (it == byId_.end() || !it->second->dynamic) return out;
    const Rec& r = *it->second;
    Vec2 com = toV(r.body->GetWorldCenter());
    auto add = [&](const char* n, Vec2 F, Vec2 pt) {
        if (F.len() < 1e-12) return;
        out.push_back({n, F, pt, (pt - pivot).cross(F)});
    };
    add("weight", r.raw.weight, com);
    add("gravity", r.raw.gravity, com);
    add("applied", r.raw.applied, com);
    add("electric", r.raw.electric, com);
    add("drag", r.raw.drag, com);
    add("buoyancy", r.raw.buoyancy, r.buoyPoint);
    for (auto& c : r.contacts) {
        add("normal", c.normalForce, c.point);
        add("friction", c.frictionForce, c.point);
    }
    for (auto& jr : joints_) {
        if (!jr->j || (jr->ra != &r && jr->rb != &r)) continue;
        Vec2 R = toV(jr->j->GetReactionForce((float)(1.0 / env_.timeStep)));
        if (jr->ra == &r) add("joint", R * -1.0, toV(jr->j->GetAnchorA()));
        else add("joint", R, toV(jr->j->GetAnchorB()));
    }
    return out;
}

void Simulation::clearTrails() {
    for (auto& r : recs_) {
        r->trail.clear();
        r->trail.push_back(r->st.pos);
        r->hist.clear();
    }
}

static double distToSegment(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    double l2 = ab.len2();
    double t = l2 > 0 ? std::max(0.0, std::min(1.0, (p - a).dot(ab) / l2)) : 0;
    return (p - (a + ab * t)).len();
}

int Simulation::pick(Vec2 p, double tol) const {
    for (int i = (int)recs_.size() - 1; i >= 0; i--) {
        Rec& r = *recs_[i];
        if (r.desc.shape == ShapeType::Chain) {
            for (size_t k = 0; k + 1 < r.desc.points.size(); k++) {
                Vec2 a = toV(r.body->GetPosition()) + r.desc.points[k].rot(r.body->GetAngle());
                Vec2 b = toV(r.body->GetPosition()) + r.desc.points[k + 1].rot(r.body->GetAngle());
                if (distToSegment(p, a, b) <= tol) return r.id;
            }
            continue;
        }
        for (b2Fixture* f = r.body->GetFixtureList(); f; f = f->GetNext())
            if (f->TestPoint(toB(p))) return r.id;
        if (r.desc.shape == ShapeType::Circle && (p - toV(r.body->GetPosition())).len() <= r.desc.radius + tol * 0.5) return r.id;
    }
    return -1;
}

bool Simulation::grabBegin(int id, Vec2 wp) {
    grabEnd();
    auto it = byId_.find(id);
    if (it == byId_.end() || !it->second->dynamic || !world_) return false;
    b2MouseJointDef jd;
    jd.bodyA = ground_;
    jd.bodyB = it->second->body;
    jd.target = toB(wp);
    jd.maxForce = (float)(2000.0 * std::max(1.0, it->second->desc.mass) * std::max(1.0, env_.g));
    b2LinearStiffness(jd.stiffness, jd.damping, 6.0f, 0.8f, jd.bodyA, jd.bodyB);
    mouse_ = (b2MouseJoint*)world_->CreateJoint(&jd);
    grabId_ = id;
    return true;
}
void Simulation::grabMove(Vec2 wp) {
    if (mouse_) mouse_->SetTarget(toB(wp));
}
void Simulation::grabEnd() {
    if (mouse_ && world_) world_->DestroyJoint(mouse_);
    mouse_ = nullptr;
    grabId_ = -1;
}

Vec2 Simulation::magneticFieldAt(Vec2 p, int excludeId) const {
    Vec2 B;
    for (auto& o : recs_) {
        if (o->id == excludeId || o->desc.magnet == 0) continue;
        Vec2 d = p - toV(o->body->GetPosition());
        double dist = d.len();
        double ang = o->body->GetAngle();
        Vec2 m = Vec2(std::cos(ang), std::sin(ang)) * o->desc.magnet;
        double r = std::max(dist, 0.8 * boundRadius(o->desc));
        Vec2 rh = dist > 1e-9 ? d / dist : Vec2(1, 0);
        B += (rh * (3.0 * m.dot(rh)) - m) * (1e-7 / (r * r * r));
    }
    return B;
}

Vec2 Simulation::electricFieldAt(Vec2 p, int excludeId) const {
    Vec2 E = env_.electricField;
    if (!env_.coulomb) return E;
    for (auto& r : recs_) {
        if (r->id == excludeId || r->desc.charge == 0) continue;
        Vec2 d = p - toV(r->body->GetPosition());
        double r2 = d.len2() + 1e-4;
        E += d * (env_.coulombK * r->desc.charge / (r2 * std::sqrt(r2)));
    }
    return E;
}
double Simulation::potentialAt(Vec2 p, int excludeId) const {
    double V = -env_.electricField.dot(p);
    if (!env_.coulomb) return V;
    for (auto& r : recs_) {
        if (r->id == excludeId || r->desc.charge == 0) continue;
        Vec2 d = p - toV(r->body->GetPosition());
        V += env_.coulombK * r->desc.charge / std::sqrt(d.len2() + 1e-4);
    }
    return V;
}

}  // namespace phys
