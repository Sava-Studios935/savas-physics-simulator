// Additional formulas: statics and levers, angular motion, electric circuits, optics, acoustics, nuclear physics, relativity, space.
// (included inside buildFormulas(); uses add(), V(), C, P)
{
    const char* S = "Statics & levers";
    add(L, S, "Moment of a force", "M = F\\,d", "M = F*d", "Moment (torque) of a force about a pivot; d is the perpendicular distance from the pivot to the line of the force.",
        {V("M", "M", "moment", "N·m", 50), V("F", "F", "force", "N", 100), V("d", "d", "perpendicular distance", "m", 0.5, P)});
    add(L, S, "Lever law (balance)", "F_1 d_1 = F_2 d_2", "F1*d1 = F2*d2", "A lever or seesaw balances when the clockwise and anticlockwise moments are equal.",
        {V("F1", "F_1", "force 1", "N", 400), V("d1", "d_1", "arm 1", "m", 1, P), V("F2", "F_2", "force 2", "N", 100), V("d2", "d_2", "arm 2", "m", 4, P)});
    add(L, S, "Seesaw with masses", "m_1 d_1 = m_2 d_2", "m1*d1 = m2*d2", "The same law written with masses (g cancels).",
        {V("m1", "m_1", "mass 1", "kg", 40, P, "mass"), V("d1", "d_1", "distance 1", "m", 1, P), V("m2", "m_2", "mass 2", "kg", 10, P), V("d2", "d_2", "distance 2", "m", 4, P)});
    add(L, S, "Mechanical advantage of a lever", "MA = \\frac{L_e}{L_l}", "MA = Le/Ll", "Ratio of the effort arm to the load arm: how many times the lever multiplies your force.",
        {V("MA", "MA", "mechanical advantage", "", 4), V("Le", "L_e", "effort arm", "m", 2, P), V("Ll", "L_l", "load arm", "m", 0.5, P)});
    add(L, S, "Centre of mass of two bodies", "x_{cm} = \\frac{m_1 x_1 + m_2 x_2}{m_1 + m_2}", "xcm = (m1*x1 + m2*x2)/(m1 + m2)", "The balance point of two masses on a line.",
        {V("xcm", "x_{cm}", "centre of mass position", "m", 0.8), V("m1", "m_1", "mass 1", "kg", 4, P), V("x1", "x_1", "position 1", "m", 0), V("m2", "m_2", "mass 2", "kg", 1, P), V("x2", "x_2", "position 2", "m", 4)});
    add(L, S, "Pulley system", "F = \\frac{W}{n}", "F = W/n", "With n supporting rope segments the effort is n times smaller (but the rope is n times longer).",
        {V("F", "F", "effort", "N", 250), V("W", "W", "load weight", "N", 1000), V("n", "n", "supporting ropes", "", 4, P)});
    add(L, S, "Holding a load on a slope", "F = m g \\sin\\theta", "F = m*g*sind(theta)", "Force along the slope that keeps a block at rest when friction is neglected.",
        {V("F", "F", "holding force", "N", 490.5), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravity", "m/s²", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "°", 30, P)});
    add(L, S, "Torque from a weight", "\\tau = m g d", "tau = m*g*d", "Moment of a weight hanging at horizontal distance d from the pivot.",
        {V("tau", "\\tau", "torque", "N·m", 98.1), V("m", "m", "mass", "kg", 10, P, "mass"), V("g", "g", "gravity", "m/s²", 9.81, C, "g"), V("d", "d", "horizontal distance", "m", 1, P)});
    add(L, S, "Beam supported at both ends", "R_A = W\\frac{L - x}{L}", "RA = W*(L - x)/L", "Reaction at support A when a load W sits at distance x from A (beam length L).",
        {V("RA", "R_A", "reaction at A", "N", 750), V("W", "W", "load", "N", 1000), V("L", "L", "beam length", "m", 4, P), V("x", "x", "load position from A", "m", 1)});

    const char* R = "Rotation";
    add(L, R, "Angular velocity (constant α)", "\\omega = \\omega_0 + \\alpha\\,t", "omega = omega0 + alpha*t", "Rotation with constant angular acceleration.",
        {V("omega", "\\omega", "final angular velocity", "rad/s", 20), V("omega0", "\\omega_0", "initial angular velocity", "rad/s", 0), V("alpha", "\\alpha", "angular acceleration", "rad/s²", 4), V("t", "t", "time", "s", 5, P)});
    add(L, R, "Angle turned (constant α)", "\\theta = \\omega_0 t + \\frac{1}{2}\\alpha t^{2}", "theta = omega0*t + 0.5*alpha*t^2", "Angle swept with constant angular acceleration (radians).",
        {V("theta", "\\theta", "angle turned", "rad", 50), V("omega0", "\\omega_0", "initial angular velocity", "rad/s", 0), V("alpha", "\\alpha", "angular acceleration", "rad/s²", 4), V("t", "t", "time", "s", 5, P)});
    add(L, R, "Angular velocity without time", "\\omega^{2} = \\omega_0^{2} + 2\\alpha\\theta", "omega^2 = omega0^2 + 2*alpha*theta", "Link between angular speed, acceleration and angle.",
        {V("omega", "\\omega", "final angular velocity", "rad/s", 20), V("omega0", "\\omega_0", "initial angular velocity", "rad/s", 0), V("alpha", "\\alpha", "angular acceleration", "rad/s²", 4), V("theta", "\\theta", "angle turned", "rad", 50)});
    add(L, R, "Tangential speed and acceleration", "a_t = \\alpha\\, r", "at = alpha*r", "A point at radius r speeds up along the circle with a_t = α r (v = ω r).",
        {V("at", "a_t", "tangential acceleration", "m/s²", 2), V("alpha", "\\alpha", "angular acceleration", "rad/s²", 4), V("r", "r", "radius", "m", 0.5, P, "radius")});
    add(L, R, "Rotational power", "P = \\tau\\,\\omega", "P = tau*omega", "Power delivered by a torque on a rotating shaft.",
        {V("P", "P", "power", "W", 1000), V("tau", "\\tau", "torque", "N·m", 50), V("omega", "\\omega", "angular velocity", "rad/s", 20)});
    add(L, R, "Rotational work", "W = \\tau\\,\\theta", "W = tau*theta", "Work done by a constant torque turning through an angle θ.",
        {V("W", "W", "work", "J", 500), V("tau", "\\tau", "torque", "N·m", 50), V("theta", "\\theta", "angle turned", "rad", 10)});
    add(L, R, "Uniform rod about its end", "I = \\frac{1}{3} m L^{2}", "I = m*L^2/3", "Moment of inertia of a thin rod pivoted at one end.",
        {V("I", "I", "moment of inertia", "kg·m²", 3), V("m", "m", "mass", "kg", 3, P, "mass"), V("L", "L", "length", "m", 1.732, P)});
    add(L, R, "Uniform rod about its centre", "I = \\frac{1}{12} m L^{2}", "I = m*L^2/12", "Moment of inertia of a thin rod pivoted at its middle.",
        {V("I", "I", "moment of inertia", "kg·m²", 0.25), V("m", "m", "mass", "kg", 3, P, "mass"), V("L", "L", "length", "m", 1, P)});
    add(L, R, "Parallel-axis theorem", "I = I_{cm} + m d^{2}", "I = Icm + m*d^2", "Moment of inertia about an axis parallel to one through the centre of mass.",
        {V("I", "I", "moment of inertia", "kg·m²", 1.5), V("Icm", "I_{cm}", "moment about the centre", "kg·m²", 1), V("m", "m", "mass", "kg", 2, P, "mass"), V("d", "d", "distance between axes", "m", 0.5, P)});
    add(L, R, "Rod on a pivot: angular acceleration", "\\alpha = \\frac{m g d}{I}", "alpha = m*g*d/I", "Angular acceleration of a body released with its centre of mass a distance d from the pivot.",
        {V("alpha", "\\alpha", "angular acceleration", "rad/s²", 14.7), V("m", "m", "mass", "kg", 2, P, "mass"), V("g", "g", "gravity", "m/s²", 9.81, C, "g"), V("d", "d", "centre of mass distance", "m", 0.5, P), V("I", "I", "moment of inertia", "kg·m²", 0.667, P)});

    const char* E = "Electric circuits";
    add(L, E, "Resistors in series", "R = R_1 + R_2 + R_3", "R = R1 + R2 + R3", "The same current flows through all of them; the resistances add.",
        {V("R", "R", "total resistance", "Ω", 18, P), V("R1", "R_1", "resistor 1", "Ω", 4, P), V("R2", "R_2", "resistor 2", "Ω", 6, P), V("R3", "R_3", "resistor 3", "Ω", 8, P)});
    add(L, E, "Two resistors in parallel", "R = \\frac{R_1 R_2}{R_1 + R_2}", "R = R1*R2/(R1 + R2)", "Product over sum.",
        {V("R", "R", "total resistance", "Ω", 2.4, P), V("R1", "R_1", "resistor 1", "Ω", 4, P), V("R2", "R_2", "resistor 2", "Ω", 6, P)});
    add(L, E, "Three resistors in parallel", "\\frac{1}{R} = \\frac{1}{R_1} + \\frac{1}{R_2} + \\frac{1}{R_3}", "1/R = 1/R1 + 1/R2 + 1/R3", "The same voltage across each branch; the conductances add.",
        {V("R", "R", "total resistance", "Ω", 2, P), V("R1", "R_1", "resistor 1", "Ω", 4, P), V("R2", "R_2", "resistor 2", "Ω", 6, P), V("R3", "R_3", "resistor 3", "Ω", 12, P)});
    add(L, E, "Voltage divider", "V_{out} = V_{in}\\frac{R_2}{R_1 + R_2}", "Vout = Vin*R2/(R1 + R2)", "Two resistors in series share the voltage in proportion to their resistance.",
        {V("Vout", "V_{out}", "voltage across R₂", "V", 6), V("Vin", "V_{in}", "supply voltage", "V", 9), V("R1", "R_1", "resistor 1", "Ω", 100, P), V("R2", "R_2", "resistor 2", "Ω", 200, P)});
    add(L, E, "Current divider", "I_1 = I\\frac{R_2}{R_1 + R_2}", "I1 = I*R2/(R1 + R2)", "A current splits between two parallel branches; the smaller resistance gets more.",
        {V("I1", "I_1", "current in R₁", "A", 1.2), V("I", "I", "total current", "A", 2), V("R1", "R_1", "resistor 1", "Ω", 4, P), V("R2", "R_2", "resistor 2", "Ω", 6, P)});
    add(L, E, "Battery with internal resistance", "\\mathcal{E} = I\\,(R + r)", "EMF = I*(R + r)", "Kirchhoff's loop rule for one battery and one load.",
        {V("EMF", "\\mathcal{E}", "EMF", "V", 9), V("I", "I", "current", "A", 0.8824), V("R", "R", "load resistance", "Ω", 10, P), V("r", "r", "internal resistance", "Ω", 0.2, P)});
    add(L, E, "Terminal voltage", "U = \\mathcal{E} - I\\,r", "U = EMF - I*r", "Voltage at the battery terminals while it delivers current I.",
        {V("U", "U", "terminal voltage", "V", 8.8), V("EMF", "\\mathcal{E}", "EMF", "V", 9), V("I", "I", "current", "A", 1), V("r", "r", "internal resistance", "Ω", 0.2, P)});
    add(L, E, "Power in a resistor (I²R)", "P = I^{2} R", "P = I^2*R", "Heat produced per second in a resistor.",
        {V("P", "P", "power", "W", 24), V("I", "I", "current", "A", 2), V("R", "R", "resistance", "Ω", 6, P)});
    add(L, E, "Power in a resistor (V²/R)", "P = \\frac{V^{2}}{R}", "P = V^2/R", "Power from the voltage across a resistor.",
        {V("P", "P", "power", "W", 24), V("V", "V", "voltage", "V", 12), V("R", "R", "resistance", "Ω", 6, P)});
    add(L, E, "Joule heating", "Q = I^{2} R\\,t", "Q = I^2*R*t", "Heat released in a resistor in time t.",
        {V("Q", "Q", "heat", "J", 1440), V("I", "I", "current", "A", 2), V("R", "R", "resistance", "Ω", 6, P), V("t", "t", "time", "s", 60, P)});
    add(L, E, "Resistance of a wire", "R = \\rho\\frac{L}{A}", "R = rho*L/A", "Copper: ρ ≈ 1.68×10⁻⁸ Ω·m, aluminium 2.65×10⁻⁸, iron 9.7×10⁻⁸.",
        {V("R", "R", "resistance", "Ω", 33.6), V("rho", "\\rho", "resistivity", "Ω·m", 1.68e-8, P), V("L", "L", "length", "m", 100, P), V("A", "A", "cross-section area", "m²", 5e-8, P)});
    add(L, E, "Resistance and temperature", "R = R_0\\,(1 + \\alpha\\,\\Delta T)", "R = R0*(1 + alpha*dT)", "Metals: resistance grows almost linearly with temperature (copper α ≈ 0.0039 /K).",
        {V("R", "R", "resistance", "Ω", 11.17, P), V("R0", "R_0", "resistance at the start", "Ω", 10, P), V("alpha", "\\alpha", "temperature coefficient", "1/K", 0.0039), V("dT", "\\Delta T", "temperature change", "K", 30)});
    add(L, E, "Current and charge", "I = \\frac{Q}{t}", "I = Q/t", "Current is charge per second.",
        {V("I", "I", "current", "A", 2), V("Q", "Q", "charge", "C", 10), V("t", "t", "time", "s", 5, P)});
    add(L, E, "RC time constant", "\\tau = R\\,C", "tau = R*C", "After one time constant a charging capacitor reaches 63 % of the supply voltage.",
        {V("tau", "\\tau", "time constant", "s", 1, P), V("R", "R", "resistance", "Ω", 1000, P), V("C", "C", "capacitance", "F", 1e-3, P)});
    add(L, E, "Capacitor charging", "V_C = \\mathcal{E}\\left(1 - e^{-t/RC}\\right)", "VC = EMF*(1 - exp(-t/(R*C)))", "Voltage across a capacitor charged through a resistor.",
        {V("VC", "V_C", "capacitor voltage", "V", 5.69), V("EMF", "\\mathcal{E}", "supply voltage", "V", 9), V("t", "t", "time", "s", 1, P), V("R", "R", "resistance", "Ω", 1000, P), V("C", "C", "capacitance", "F", 1e-3, P)});
    add(L, E, "Capacitor discharging", "V_C = V_0\\,e^{-t/RC}", "VC = V0*exp(-t/(R*C))", "Voltage across a capacitor that discharges through a resistor.",
        {V("VC", "V_C", "capacitor voltage", "V", 3.31), V("V0", "V_0", "initial voltage", "V", 9), V("t", "t", "time", "s", 1, P), V("R", "R", "resistance", "Ω", 1000, P), V("C", "C", "capacitance", "F", 1e-3, P)});
    add(L, E, "Capacitors in series", "\\frac{1}{C} = \\frac{1}{C_1} + \\frac{1}{C_2}", "1/C = 1/C1 + 1/C2", "Series capacitors: the total is smaller than the smallest.",
        {V("C", "C", "total capacitance", "F", 4e-6, P), V("C1", "C_1", "capacitor 1", "F", 6e-6, P), V("C2", "C_2", "capacitor 2", "F", 12e-6, P)});
    add(L, E, "Capacitors in parallel", "C = C_1 + C_2", "C = C1 + C2", "Parallel capacitors add.",
        {V("C", "C", "total capacitance", "F", 18e-6, P), V("C1", "C_1", "capacitor 1", "F", 6e-6, P), V("C2", "C_2", "capacitor 2", "F", 12e-6, P)});
    add(L, E, "Parallel-plate capacitor", "C = \\varepsilon_0\\frac{A}{d}", "C = eps0*A/d", "Capacitance of two parallel plates of area A separated by d (vacuum).",
        {V("C", "C", "capacitance", "F", 8.854e-11, P), V("eps0", "\\varepsilon_0", "permittivity of free space", "F/m", 8.8541878128e-12, C), V("A", "A", "plate area", "m²", 0.01, P), V("d", "d", "gap", "m", 0.001, P)});
    add(L, E, "Inductor voltage", "V = L\\frac{\\Delta I}{\\Delta t}", "V = L*dI/dt", "A changing current induces a voltage in an inductor.",
        {V("V", "V", "induced voltage", "V", 20), V("L", "L", "inductance", "H", 0.5, P), V("dI", "\\Delta I", "current change", "A", 2), V("dt", "\\Delta t", "time", "s", 0.05, P)});
    add(L, E, "Energy stored in an inductor", "E = \\frac{1}{2} L I^{2}", "E = 0.5*L*I^2", "Magnetic energy stored in an inductor.",
        {V("E", "E", "energy", "J", 1), V("L", "L", "inductance", "H", 0.5, P), V("I", "I", "current", "A", 2)});
    add(L, E, "Inductance of a solenoid", "L = \\mu_0\\frac{N^{2} A}{\\ell}", "L = mu0*N^2*A/len", "A long coil with N turns, cross-section A and length ℓ.",
        {V("L", "L", "inductance", "H", 0.00158, P), V("mu0", "\\mu_0", "permeability of free space", "T·m/A", 1.25663706212e-6, C), V("N", "N", "turns", "", 1000, P), V("A", "A", "cross-section area", "m²", 0.001, P), V("len", "\\ell", "length", "m", 0.8, P)});
    add(L, E, "RL time constant", "\\tau = \\frac{L}{R}", "tau = L/R", "How fast the current in an inductive circuit builds up.",
        {V("tau", "\\tau", "time constant", "s", 0.05, P), V("L", "L", "inductance", "H", 0.5, P), V("R", "R", "resistance", "Ω", 10, P)});
    add(L, E, "AC: RMS voltage", "V_{rms} = \\frac{V_p}{\\sqrt{2}}", "Vrms = Vp/sqrt(2)", "A 325 V peak mains voltage is 230 V RMS.",
        {V("Vrms", "V_{rms}", "RMS voltage", "V", 229.8), V("Vp", "V_p", "peak voltage", "V", 325, P)});
    add(L, E, "Capacitive reactance", "X_C = \\frac{1}{2\\pi f C}", "XC = 1/(2*pi*f*C)", "Opposition of a capacitor to AC.",
        {V("XC", "X_C", "reactance", "Ω", 3183, P), V("f", "f", "frequency", "Hz", 50, P), V("C", "C", "capacitance", "F", 1e-6, P)});
    add(L, E, "Inductive reactance", "X_L = 2\\pi f L", "XL = 2*pi*f*L", "Opposition of an inductor to AC.",
        {V("XL", "X_L", "reactance", "Ω", 157.1, P), V("f", "f", "frequency", "Hz", 50, P), V("L", "L", "inductance", "H", 0.5, P)});
    add(L, E, "Series RLC impedance", "Z = \\sqrt{R^{2} + (X_L - X_C)^{2}}", "Z = sqrt(R^2 + (XL - XC)^2)", "Total opposition of a series R, L, C circuit to AC.",
        {V("Z", "Z", "impedance", "Ω", 3027.4, P), V("R", "R", "resistance", "Ω", 100, P), V("XL", "X_L", "inductive reactance", "Ω", 157.1), V("XC", "X_C", "capacitive reactance", "Ω", 3183, P)});
    add(L, E, "LC resonance", "f = \\frac{1}{2\\pi\\sqrt{L C}}", "f = 1/(2*pi*sqrt(L*C))", "Natural frequency of an LC circuit.",
        {V("f", "f", "resonant frequency", "Hz", 225.1, P), V("L", "L", "inductance", "H", 0.5, P), V("C", "C", "capacitance", "F", 1e-6, P)});
    add(L, E, "Transformer", "\\frac{V_1}{V_2} = \\frac{N_1}{N_2}", "V1/V2 = N1/N2", "Voltage ratio equals turns ratio (ideal transformer).",
        {V("V1", "V_1", "primary voltage", "V", 230, P), V("V2", "V_2", "secondary voltage", "V", 12, P), V("N1", "N_1", "primary turns", "", 1150, P), V("N2", "N_2", "secondary turns", "", 60, P)});
    add(L, E, "Wheatstone bridge", "\\frac{R_1}{R_2} = \\frac{R_3}{R_4}", "R1/R2 = R3/R4", "The bridge is balanced (no current in the meter) when the ratios are equal.",
        {V("R1", "R_1", "resistor 1", "Ω", 100, P), V("R2", "R_2", "resistor 2", "Ω", 200, P), V("R3", "R_3", "resistor 3", "Ω", 150, P), V("R4", "R_4", "resistor 4", "Ω", 300, P)});

    const char* OP = "Optics";
    add(L, OP, "Refractive index", "n = \\frac{c}{v}", "n = c/v", "Light is slower in matter. Water 1.33, glass 1.5, diamond 2.42.",
        {V("n", "n", "refractive index", "", 1.5, P), V("c", "c", "speed of light", "m/s", 299792458, C), V("v", "v", "speed in the medium", "m/s", 199861639, P)});
    add(L, OP, "Law of reflection", "\\theta_r = \\theta_i", "theta_r = theta_i", "The angle of reflection equals the angle of incidence (both measured from the normal).",
        {V("theta_r", "\\theta_r", "angle of reflection", "°", 35), V("theta_i", "\\theta_i", "angle of incidence", "°", 35)});
    add(L, OP, "Snell's law (refraction)", "n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2", "n1*sind(t1) = n2*sind(t2)", "Light bends towards the normal when it enters a denser medium.",
        {V("n1", "n_1", "index 1", "", 1, P), V("t1", "\\theta_1", "angle 1", "°", 45, P), V("n2", "n_2", "index 2", "", 1.5, P), V("t2", "\\theta_2", "angle 2", "°", 28.1, P)});
    add(L, OP, "Critical angle (total internal reflection)", "\\sin\\theta_c = \\frac{n_2}{n_1}", "sind(thc) = n2/n1", "Beyond this angle (going from a denser to a less dense medium) all the light is reflected.",
        {V("thc", "\\theta_c", "critical angle", "°", 41.81, P), V("n1", "n_1", "denser medium index", "", 1.5, P), V("n2", "n_2", "other medium index", "", 1, P)});
    add(L, OP, "Mirror and thin-lens equation", "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}", "1/f = 1/do + 1/di", "Object distance dₒ, image distance dᵢ, focal length f. Real-is-positive convention (virtual image: dᵢ < 0).",
        {V("f", "f", "focal length", "m", 0.1), V("do", "d_o", "object distance", "m", 0.3, P), V("di", "d_i", "image distance", "m", 0.15)});
    add(L, OP, "Magnification", "m = -\\frac{d_i}{d_o} = \\frac{h_i}{h_o}", "m = -di/do", "Negative m: the image is inverted.",
        {V("m", "m", "magnification", "", -0.5), V("di", "d_i", "image distance", "m", 0.15), V("do", "d_o", "object distance", "m", 0.3, P)});
    add(L, OP, "Image height", "h_i = m\\,h_o", "hi = m*ho", "Height of the image.",
        {V("hi", "h_i", "image height", "m", -0.05), V("m", "m", "magnification", "", -0.5), V("ho", "h_o", "object height", "m", 0.1, P)});
    add(L, OP, "Spherical mirror focal length", "f = \\frac{R}{2}", "f = R/2", "A spherical mirror focuses at half its radius of curvature.",
        {V("f", "f", "focal length", "m", 0.1), V("R", "R", "radius of curvature", "m", 0.2, P)});
    add(L, OP, "Lensmaker's equation", "\\frac{1}{f} = (n - 1)\\left(\\frac{1}{R_1} - \\frac{1}{R_2}\\right)", "1/f = (n - 1)*(1/R1 - 1/R2)", "Focal length of a thin lens from its refractive index and the radii of its faces.",
        {V("f", "f", "focal length", "m", 0.1), V("n", "n", "refractive index", "", 1.5, P), V("R1", "R_1", "radius of face 1", "m", 0.1, P), V("R2", "R_2", "radius of face 2", "m", -0.1)});
    add(L, OP, "Lens power", "P = \\frac{1}{f}", "P = 1/f", "Optical power in dioptres (1 D = 1/m).",
        {V("P", "P", "power", "D", 10), V("f", "f", "focal length", "m", 0.1)});
    add(L, OP, "Two thin lenses in contact", "\\frac{1}{f} = \\frac{1}{f_1} + \\frac{1}{f_2}", "1/f = 1/f1 + 1/f2", "Powers add.",
        {V("f", "f", "combined focal length", "m", 0.0667), V("f1", "f_1", "focal length 1", "m", 0.1), V("f2", "f_2", "focal length 2", "m", 0.2)});
    add(L, OP, "Apparent depth", "d_{app} = d\\,\\frac{n_2}{n_1}", "dapp = d*n2/n1", "A pool looks shallower than it is (n₁ = water, n₂ = air).",
        {V("dapp", "d_{app}", "apparent depth", "m", 1.5), V("d", "d", "real depth", "m", 2, P), V("n1", "n_1", "index of the medium", "", 1.333, P), V("n2", "n_2", "index of the observer's medium", "", 1, P)});
    add(L, OP, "Prism: refractive index from minimum deviation", "n = \\frac{\\sin\\frac{A + D}{2}}{\\sin\\frac{A}{2}}", "n = sind((A + D)/2)/sind(A/2)", "A is the apex angle of the prism, D the minimum deviation.",
        {V("n", "n", "refractive index", "", 1.5, P), V("A", "A", "apex angle", "°", 60, P), V("D", "D", "minimum deviation", "°", 37.18, P)});
    add(L, OP, "Double slit / diffraction grating", "d\\sin\\theta = m\\,\\lambda", "d*sind(theta) = m*lambda", "Bright fringes appear at angles where the path difference is a whole number of wavelengths.",
        {V("d", "d", "slit spacing", "m", 2e-6, P), V("theta", "\\theta", "angle of the fringe", "°", 17.1), V("m", "m", "order", "", 1), V("lambda", "\\lambda", "wavelength", "m", 5.88e-7, P)});
    add(L, OP, "Double slit: fringe spacing", "\\Delta y = \\frac{\\lambda L}{d}", "dy = lambda*L/d", "Distance between neighbouring bright fringes on a screen at distance L.",
        {V("dy", "\\Delta y", "fringe spacing", "m", 0.0012, P), V("lambda", "\\lambda", "wavelength", "m", 6e-7, P), V("L", "L", "screen distance", "m", 2, P), V("d", "d", "slit spacing", "m", 0.001, P)});
    add(L, OP, "Single slit: dark fringes", "a\\sin\\theta = m\\,\\lambda", "a*sind(theta) = m*lambda", "Minima of the diffraction pattern of a slit of width a.",
        {V("a", "a", "slit width", "m", 1e-5, P), V("theta", "\\theta", "angle of the minimum", "°", 3.44), V("m", "m", "order", "", 1), V("lambda", "\\lambda", "wavelength", "m", 6e-7, P)});
    add(L, OP, "Rayleigh criterion", "\\theta = 1.22\\frac{\\lambda}{D}", "theta = 1.22*lambda/D", "Smallest angle (radians) a circular aperture of diameter D can resolve.",
        {V("theta", "\\theta", "smallest angle", "rad", 1.22e-5, P), V("lambda", "\\lambda", "wavelength", "m", 5e-7, P), V("D", "D", "aperture diameter", "m", 0.05, P)});
    add(L, OP, "Brewster's angle", "\\tan\\theta_B = \\frac{n_2}{n_1}", "tand(thB) = n2/n1", "At this angle the reflected light is completely polarised.",
        {V("thB", "\\theta_B", "Brewster angle", "°", 56.31, P), V("n1", "n_1", "index 1", "", 1, P), V("n2", "n_2", "index 2", "", 1.5, P)});
    add(L, OP, "Malus's law", "I = I_0\\cos^{2}\\theta", "I = I0*cosd(theta)^2", "Light through a second polariser turned by θ.",
        {V("I", "I", "transmitted intensity", "W/m²", 50), V("I0", "I_0", "incident intensity", "W/m²", 100, P), V("theta", "\\theta", "angle between polarisers", "°", 45)});
    add(L, OP, "Thin film (constructive interference)", "2\\,n\\,t = \\left(m + \\frac{1}{2}\\right)\\lambda", "2*n*t = (m + 0.5)*lambda", "Soap film or oil slick: reflected light is brightest when this holds (one phase flip).",
        {V("n", "n", "film index", "", 1.33, P), V("t", "t", "film thickness", "m", 1.05e-7, P), V("m", "m", "order", "", 0), V("lambda", "\\lambda", "wavelength in air", "m", 5.6e-7, P)});
    add(L, OP, "Light intensity from a lamp", "I = \\frac{P}{4\\pi r^{2}}", "I = P/(4*pi*r^2)", "Intensity falls off with the square of the distance.",
        {V("I", "I", "intensity", "W/m²", 0.0796, P), V("P", "P", "power", "W", 100, P), V("r", "r", "distance", "m", 10, P)});
    add(L, OP, "Optical fibre numerical aperture", "NA = \\sqrt{n_1^{2} - n_2^{2}}", "NA^2 = n1^2 - n2^2", "Light entering within the acceptance cone is guided by total internal reflection.",
        {V("NA", "NA", "numerical aperture", "", 0.2425, P), V("n1", "n_1", "core index", "", 1.48, P), V("n2", "n_2", "cladding index", "", 1.46, P)});

    const char* AC = "Acoustics";
    add(L, AC, "Wavelength of sound", "\\lambda = \\frac{v}{f}", "lambda = v/f", "Wavelength from speed and frequency.",
        {V("lambda", "\\lambda", "wavelength", "m", 0.78, P), V("v", "v", "speed of sound", "m/s", 343, P), V("f", "f", "frequency", "Hz", 440, P)});
    add(L, AC, "Speed of sound in air vs temperature", "v = 331.3\\sqrt{1 + \\frac{T}{273.15}}", "v = 331.3*sqrt(1 + T/273.15)", "T is the air temperature in °C (about 343 m/s at 20 °C).",
        {V("v", "v", "speed of sound", "m/s", 343.2, P), V("T", "T", "temperature", "°C", 20)});
    add(L, AC, "Speed of sound in a gas", "v = \\sqrt{\\frac{\\gamma R T}{M}}", "v = sqrt(gamma*8.314462618*T/M)", "γ = 1.4 for air, M = 0.029 kg/mol, T in kelvin.",
        {V("v", "v", "speed of sound", "m/s", 343.2, P), V("gamma", "\\gamma", "adiabatic index", "", 1.4, P), V("T", "T", "temperature", "K", 293.15, P), V("M", "M", "molar mass", "kg/mol", 0.02897, P)});
    add(L, AC, "Speed of sound in a liquid or solid", "v = \\sqrt{\\frac{B}{\\rho}}", "v = sqrt(B/rho)", "B is the bulk modulus (water 2.2 GPa, density 1000 kg/m³ gives 1480 m/s).",
        {V("v", "v", "speed of sound", "m/s", 1483, P), V("B", "B", "bulk modulus", "Pa", 2.2e9, P), V("rho", "\\rho", "density", "kg/m³", 1000, P)});
    add(L, AC, "Sound intensity from a source", "I = \\frac{P}{4\\pi r^{2}}", "I = P/(4*pi*r^2)", "A point source radiating in all directions.",
        {V("I", "I", "intensity", "W/m²", 7.96e-4, P), V("P", "P", "acoustic power", "W", 1, P), V("r", "r", "distance", "m", 10, P)});
    add(L, AC, "Sound level change with distance", "L_2 - L_1 = 20\\log_{10}\\frac{r_1}{r_2}", "L2 - L1 = 20*log10(r1/r2)", "Doubling the distance lowers the level by about 6 dB.",
        {V("L2", "L_2", "level at distance 2", "dB", 74), V("L1", "L_1", "level at distance 1", "dB", 80), V("r1", "r_1", "distance 1", "m", 1, P), V("r2", "r_2", "distance 2", "m", 2, P)});
    add(L, AC, "Sum of two sound levels", "L = 10\\log_{10}\\left(10^{L_1/10} + 10^{L_2/10}\\right)", "L = 10*log10(10^(L1/10) + 10^(L2/10))", "Two equal sources add only 3 dB.",
        {V("L", "L", "total level", "dB", 83), V("L1", "L_1", "level 1", "dB", 80), V("L2", "L_2", "level 2", "dB", 80)});
    add(L, AC, "Sound pressure level", "L_p = 20\\log_{10}\\frac{p}{p_0}", "Lp = 20*log10(p/p0)", "p₀ = 20 µPa is the hearing threshold.",
        {V("Lp", "L_p", "sound pressure level", "dB", 94), V("p", "p", "RMS pressure", "Pa", 1, P), V("p0", "p_0", "reference pressure", "Pa", 2e-5, C)});
    add(L, AC, "Intensity from pressure", "I = \\frac{p^{2}}{\\rho\\,v}", "I = p^2/(rho*v)", "Plane wave: intensity from RMS pressure, air density and speed of sound.",
        {V("I", "I", "intensity", "W/m²", 0.00243, P), V("p", "p", "RMS pressure", "Pa", 1, P), V("rho", "\\rho", "air density", "kg/m³", 1.2, P), V("v", "v", "speed of sound", "m/s", 343, P)});
    add(L, AC, "Doppler effect (general)", "f' = f\\,\\frac{v + v_o}{v - v_s}", "fp = f*(v + vo)/(v - vs)", "Observer speed vₒ toward the source is positive, source speed vₛ toward the observer is positive.",
        {V("fp", "f'", "observed frequency", "Hz", 480), V("f", "f", "source frequency", "Hz", 440, P), V("v", "v", "speed of sound", "m/s", 343, P), V("vo", "v_o", "observer speed", "m/s", 0), V("vs", "v_s", "source speed", "m/s", 28.5)});
    add(L, AC, "Doppler effect (source receding)", "f' = f\\,\\frac{v}{v + v_s}", "fp = f*v/(v + vs)", "Observed frequency when the source moves away from you.",
        {V("fp", "f'", "observed frequency", "Hz", 406), V("f", "f", "source frequency", "Hz", 440, P), V("v", "v", "speed of sound", "m/s", 343, P), V("vs", "v_s", "source speed", "m/s", 28.5)});
    add(L, AC, "Beat frequency", "f_{beat} = |f_1 - f_2|", "fbeat = abs(f1 - f2)", "Two close tones make the loudness pulsate at the difference frequency.",
        {V("fbeat", "f_{beat}", "beat frequency", "Hz", 4), V("f1", "f_1", "frequency 1", "Hz", 440, P), V("f2", "f_2", "frequency 2", "Hz", 444, P)});
    add(L, AC, "Vibrating string: harmonics", "f_n = \\frac{n}{2L}\\sqrt{\\frac{T}{\\mu}}", "fn = n/(2*L)*sqrt(T/mu)", "Standing waves on a string fixed at both ends; μ is the mass per metre.",
        {V("fn", "f_n", "frequency of harmonic n", "Hz", 440, P), V("n", "n", "harmonic number", "", 1, P), V("L", "L", "string length", "m", 0.3, P), V("T", "T", "tension", "N", 68.3, P), V("mu", "\\mu", "mass per length", "kg/m", 0.00098, P)});
    add(L, AC, "Open pipe: harmonics", "f_n = \\frac{n\\,v}{2L}", "fn = n*v/(2*L)", "Flute-like pipe open at both ends: all harmonics n = 1, 2, 3 ...",
        {V("fn", "f_n", "frequency of harmonic n", "Hz", 264.2, P), V("n", "n", "harmonic number", "", 1, P), V("v", "v", "speed of sound", "m/s", 343, P), V("L", "L", "pipe length", "m", 0.65, P)});
    add(L, AC, "Closed pipe: harmonics", "f_n = \\frac{n\\,v}{4L}", "fn = n*v/(4*L)", "Pipe closed at one end: only odd harmonics n = 1, 3, 5 ... exist.",
        {V("fn", "f_n", "frequency of harmonic n", "Hz", 132.1, P), V("n", "n", "odd harmonic number", "", 1, P), V("v", "v", "speed of sound", "m/s", 343, P), V("L", "L", "pipe length", "m", 0.65, P)});
    add(L, AC, "Mach number", "M = \\frac{v}{v_{sound}}", "M = v/vsound", "Mach 1 is the speed of sound.",
        {V("M", "M", "Mach number", "", 2, P), V("v", "v", "speed of the object", "m/s", 686, P, "speed"), V("vsound", "v_{sound}", "speed of sound", "m/s", 343, P)});
    add(L, AC, "Mach cone angle (sonic boom)", "\\sin\\mu = \\frac{v_{sound}}{v}", "sind(mu) = vsound/v", "Half-angle of the shock cone behind an object moving faster than sound.",
        {V("mu", "\\mu", "cone half-angle", "°", 30, P), V("vsound", "v_{sound}", "speed of sound", "m/s", 343, P), V("v", "v", "speed of the object", "m/s", 686, P, "speed")});
    add(L, AC, "Echo distance", "d = \\frac{v\\,t}{2}", "d = v*t/2", "The sound travels there and back.",
        {V("d", "d", "distance", "m", 171.5, P), V("v", "v", "speed of sound", "m/s", 343, P), V("t", "t", "echo delay", "s", 1, P)});
    add(L, AC, "Reverberation time (Sabine)", "T_{60} = 0.161\\frac{V}{A}", "T60 = 0.161*V/A", "V is the room volume (m³), A the total absorption (m² of perfect absorber).",
        {V("T60", "T_{60}", "reverberation time", "s", 1.61, P), V("V", "V", "room volume", "m³", 200, P), V("A", "A", "total absorption", "m²", 20, P)});

    const char* NU = "Nuclear physics";
    add(L, NU, "Binding energy from mass defect", "E_b = \\Delta m\\, c^{2} = \\Delta m\\cdot 931.494\\,\\text{MeV/u}", "Eb = dm*931.49410242", "Δm in atomic mass units u; the result is in MeV.",
        {V("Eb", "E_b", "binding energy", "MeV", 28.296, P), V("dm", "\\Delta m", "mass defect", "u", 0.030377, P)});
    add(L, NU, "Mass defect", "\\Delta m = Z\\,m_H + (A - Z)\\,m_n - m_{atom}", "dm = Z*mH + (A - Z)*mn - matom", "Using atomic masses (hydrogen atom instead of proton, so the electrons cancel).",
        {V("dm", "\\Delta m", "mass defect", "u", 0.030377, P), V("Z", "Z", "protons", "", 2, P), V("mH", "m_H", "mass of ¹H atom", "u", 1.00782503223, C), V("A", "A", "nucleons", "", 4, P), V("mn", "m_n", "neutron mass", "u", 1.00866491588, C), V("matom", "m_{atom}", "mass of the atom", "u", 4.00260325413, P)});
    add(L, NU, "Binding energy per nucleon", "\\frac{E_b}{A}", "Ea = Eb/A", "A measure of how tightly the nucleus is bound (iron-56 is the most stable, about 8.8 MeV).",
        {V("Ea", "E_b/A", "binding energy per nucleon", "MeV", 7.074, P), V("Eb", "E_b", "binding energy", "MeV", 28.296, P), V("A", "A", "nucleons", "", 4, P)});
    add(L, NU, "Energy released in a reaction (Q-value)", "Q = (\\Sigma m_{in} - \\Sigma m_{out})\\cdot 931.494\\,\\text{MeV/u}", "Q = (min - mout)*931.49410242", "Masses in u. D + T → He-4 + n releases 17.59 MeV.",
        {V("Q", "Q", "energy released", "MeV", 17.59), V("min", "\\Sigma m_{in}", "total mass before", "u", 5.030121), V("mout", "\\Sigma m_{out}", "total mass after", "u", 5.011234)});
    add(L, NU, "Energy of N reactions", "E = N\\,Q", "E = N*Q*1.602176634e-13", "Q in MeV per reaction, the result in joules.",
        {V("E", "E", "total energy", "J", 3.2e10), V("N", "N", "number of reactions", "", 1e21, P), V("Q", "Q", "energy per reaction", "MeV", 200, P)});
    add(L, NU, "Energy from fissioning uranium-235", "E = \\frac{m}{M}\\,N_A\\,Q", "E = m/M*NA*Q*1.602176634e-13", "Complete fission of 1 kg of U-235 gives about 8×10¹³ J (about 20 kilotons of TNT).",
        {V("E", "E", "energy", "J", 8.2e13, P), V("m", "m", "mass of U-235", "kg", 1, P, "mass"), V("M", "M", "molar mass", "kg/mol", 0.2350439, C), V("NA", "N_A", "Avogadro constant", "1/mol", 6.02214076e23, C), V("Q", "Q", "energy per fission", "MeV", 200, P)});
    add(L, NU, "Activity of a sample", "A = \\lambda\\,N", "A = lambda*N", "Number of decays per second (becquerel).",
        {V("A", "A", "activity", "Bq", 1e5, P), V("lambda", "\\lambda", "decay constant", "1/s", 0.1, P), V("N", "N", "nuclei", "", 1e6, P)});
    add(L, NU, "Decay constant from half-life", "\\lambda = \\frac{\\ln 2}{T_{1/2}}", "lambda = ln(2)/T", "Link between the decay constant and the half-life.",
        {V("lambda", "\\lambda", "decay constant", "1/s", 0.0693, P), V("T", "T_{1/2}", "half-life", "s", 10, P)});
    add(L, NU, "Mean lifetime", "\\tau = \\frac{1}{\\lambda} = \\frac{T_{1/2}}{\\ln 2}", "tau = 1/lambda", "Average time a nucleus survives.",
        {V("tau", "\\tau", "mean lifetime", "s", 14.43, P), V("lambda", "\\lambda", "decay constant", "1/s", 0.0693, P)});
    add(L, NU, "Nuclear radius", "R = r_0\\,A^{1/3}", "R = r0*A^(1/3)", "r₀ ≈ 1.2 fm = 1.2×10⁻¹⁵ m. Nuclear matter has constant density.",
        {V("R", "R", "radius", "m", 7.1e-15, P), V("r0", "r_0", "radius constant", "m", 1.2e-15, P), V("A", "A", "nucleons", "", 208, P)});
    add(L, NU, "Coulomb barrier for fusion", "U = k_e\\frac{Z_1 Z_2 e^{2}}{r}", "U = ke*Z1*Z2*e^2/r", "Energy needed to push two nuclei to distance r against their repulsion (in joules).",
        {V("U", "U", "barrier", "J", 2.3e-14, P), V("ke", "k_e", "Coulomb constant", "N·m²/C²", 8.9875517923e9, C), V("Z1", "Z_1", "charge number 1", "", 1, P), V("Z2", "Z_2", "charge number 2", "", 1, P), V("e", "e", "elementary charge", "C", 1.602176634e-19, C), V("r", "r", "distance", "m", 1e-14, P)});
    add(L, NU, "Chain reaction", "N = N_0\\,k^{n}", "N = N0*k^n", "Neutrons after n generations when each fission causes k further fissions (k > 1: runaway).",
        {V("N", "N", "neutrons", "", 9.095e7, P), V("N0", "N_0", "starting neutrons", "", 1, P), V("k", "k", "multiplication factor", "", 2.5, P), V("n", "n", "generations", "", 20, P)});
    add(L, NU, "Shielding (attenuation)", "I = I_0\\,e^{-\\mu x}", "I = I0*exp(-mu*x)", "Radiation intensity behind a layer of thickness x.",
        {V("I", "I", "intensity behind the shield", "", 37, P), V("I0", "I_0", "incident intensity", "", 100, P), V("mu", "\\mu", "attenuation coefficient", "1/m", 100, P), V("x", "x", "thickness", "m", 0.01, P)});
    add(L, NU, "Absorbed dose", "D = \\frac{E}{m}", "D = E/m", "Energy absorbed per kilogram: 1 gray = 1 J/kg.",
        {V("D", "D", "absorbed dose", "Gy", 0.01, P), V("E", "E", "absorbed energy", "J", 0.7, P), V("m", "m", "mass of tissue", "kg", 70, P, "mass")});

    const char* SP = "Space & black holes";
    add(L, SP, "Schwarzschild radius", "r_s = \\frac{2 G M}{c^{2}}", "rs = 2*G*M/c^2", "Radius of the event horizon of a non-rotating black hole.",
        {V("rs", "r_s", "Schwarzschild radius", "m", 2953, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 1.989e30, P, "mass"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, SP, "Photon sphere", "r_{ph} = \\frac{3 G M}{c^{2}}", "rph = 3*G*M/c^2", "Light can orbit a black hole at 1.5 Schwarzschild radii (unstable orbit).",
        {V("rph", "r_{ph}", "photon sphere radius", "m", 4430, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 1.989e30, P, "mass"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, SP, "Innermost stable circular orbit (ISCO)", "r_{isco} = \\frac{6 G M}{c^{2}}", "risco = 6*G*M/c^2", "Closest stable orbit around a non-rotating black hole (3 Schwarzschild radii).",
        {V("risco", "r_{isco}", "ISCO radius", "m", 8860, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 1.989e30, P, "mass"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, SP, "Gravitational time dilation", "\\Delta t_0 = \\Delta t\\sqrt{1 - \\frac{r_s}{r}}", "dt0 = dt*sqrt(1 - rs/r)", "A clock at radius r runs slower than one far away.",
        {V("dt0", "\\Delta t_0", "time on the clock at r", "s", 0.7071, P), V("dt", "\\Delta t", "time far away", "s", 1, P), V("rs", "r_s", "Schwarzschild radius", "m", 2953, P), V("r", "r", "radius", "m", 5906, P)});
    add(L, SP, "Gravitational redshift", "f_{obs} = f_{em}\\sqrt{1 - \\frac{r_s}{r}}", "fobs = fem*sqrt(1 - rs/r)", "Light climbing out of a gravity well loses frequency.",
        {V("fobs", "f_{obs}", "observed frequency", "Hz", 3.536e14, P), V("fem", "f_{em}", "emitted frequency", "Hz", 5e14, P), V("rs", "r_s", "Schwarzschild radius", "m", 2953, P), V("r", "r", "emission radius", "m", 5906, P)});
    add(L, SP, "Light bending near a star", "\\alpha = \\frac{4 G M}{c^{2} b}", "alpha = 4*G*M/(c^2*b)", "Deflection angle in radians for a ray passing at impact parameter b (weak field). The Sun grazing: 1.75 arcseconds.",
        {V("alpha", "\\alpha", "deflection angle", "rad", 8.49e-6, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 1.989e30, P, "mass"), V("c", "c", "speed of light", "m/s", 299792458, C), V("b", "b", "impact parameter", "m", 6.957e8, P)});
    add(L, SP, "Hawking temperature", "T = \\frac{\\hbar c^{3}}{8\\pi G M k_B}", "T = hbar*c^3/(8*pi*G*M*kB)", "A black hole radiates like a black body; heavier ones are colder.",
        {V("T", "T", "temperature", "K", 6.17e-8, P), V("hbar", "\\hbar", "reduced Planck constant", "J·s", 1.054571817e-34, C), V("c", "c", "speed of light", "m/s", 299792458, C), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 1.989e30, P, "mass"), V("kB", "k_B", "Boltzmann constant", "J/K", 1.380649e-23, C)});
    add(L, SP, "Vis-viva equation", "v^{2} = G M\\left(\\frac{2}{r} - \\frac{1}{a}\\right)", "v^2 = G*M*(2/r - 1/a)", "Orbital speed at distance r on an orbit with semi-major axis a.",
        {V("v", "v", "orbital speed", "m/s", 29784, P, "speed"), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "central mass", "kg", 1.989e30, P), V("r", "r", "distance", "m", 1.496e11, P), V("a", "a", "semi-major axis", "m", 1.496e11, P)});
    add(L, SP, "Tidal force", "F_t = \\frac{2 G M m\\,\\Delta r}{r^{3}}", "Ft = 2*G*M*m*dr/r^3", "Difference in gravity across an object of length Δr (spaghettification near a black hole).",
        {V("Ft", "F_t", "tidal force", "N", 3.883e-4, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "central mass", "kg", 5.97e24, P), V("m", "m", "mass of the object", "kg", 70, P, "mass"), V("dr", "\\Delta r", "length of the object", "m", 1.8, P), V("r", "r", "distance from the centre", "m", 6.371e6, P)});
    add(L, SP, "Gravitational binding energy of a sphere", "U = \\frac{3 G M^{2}}{5 R}", "U = 3*G*M^2/(5*R)", "Energy needed to pull a uniform sphere completely apart.",
        {V("U", "U", "binding energy", "J", 2.24e32, P), V("G", "G", "gravitational constant", "N·m²/kg²", 6.6743e-11, C), V("M", "M", "mass", "kg", 5.97e24, P), V("R", "R", "radius", "m", 6.371e6, P)});
    add(L, SP, "Hubble's law", "v = H_0\\,d", "v = H0*d", "Recession speed of a distant galaxy; H₀ ≈ 2.27×10⁻¹⁸ 1/s (70 km/s per megaparsec).",
        {V("v", "v", "recession speed", "m/s", 7.0e7, P, "speed"), V("H0", "H_0", "Hubble constant", "1/s", 2.27e-18, P), V("d", "d", "distance", "m", 3.086e25, P)});

    const char* M = "Modern physics";
    add(L, M, "Lorentz factor", "\\gamma = \\frac{1}{\\sqrt{1 - v^{2}/c^{2}}}", "gamma = 1/sqrt(1 - v^2/c^2)", "How much time dilates and lengths contract at speed v.",
        {V("gamma", "\\gamma", "Lorentz factor", "", 1.667, P), V("v", "v", "speed", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Relativistic momentum", "p = \\gamma\\,m\\,v", "p = m*v/sqrt(1 - v^2/c^2)", "Momentum grows without limit as v approaches c.",
        {V("p", "p", "momentum", "kg·m/s", 4.0e8, P), V("m", "m", "mass", "kg", 1, P, "mass"), V("v", "v", "speed", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Relativistic velocity addition", "u = \\frac{v + w}{1 + v w/c^{2}}", "u = (v + w)/(1 + v*w/c^2)", "Speeds never add up to more than c.",
        {V("u", "u", "resulting speed", "m/s", 2.646e8, P), V("v", "v", "speed 1", "m/s", 1.8e8), V("w", "w", "speed 2", "m/s", 1.8e8), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Relativistic Doppler effect", "f' = f\\sqrt{\\frac{1 + \\beta}{1 - \\beta}},\\quad \\beta = \\frac{v}{c}", "fp = f*sqrt((1 + v/c)/(1 - v/c))", "Light from a source approaching you at speed v is blueshifted.",
        {V("fp", "f'", "observed frequency", "Hz", 1.5023e15, P), V("f", "f", "emitted frequency", "Hz", 5e14, P), V("v", "v", "speed (approaching)", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
}
