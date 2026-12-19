# Derivations part 1: kinematics, forces, energy, rotation, oscillations.  S(en, sr, es, fr, de, tex)
def S(en, sr, es, fr, de, tex=""): return (en, sr, es, fr, de, tex)
D = []
def add(title, kind, steps): D.append((title, kind, steps))

add("Velocity after time t", 0, [
 S("Acceleration is the rate of change of velocity.", "Ubrzanje je brzina promene brzine.", "La aceleración es la rapidez de cambio de la velocidad.", "L'accélération est la vitesse de variation de la vitesse.", "Beschleunigung ist die Änderungsrate der Geschwindigkeit.", r"a = \frac{dv}{dt}"),
 S("For constant a, integrate both sides from 0 to t.", "Za konstantno a integrališi obe strane od 0 do t.", "Con a constante, integra ambos lados de 0 a t.", "Pour a constant, intégrer les deux membres de 0 à t.", "Für konstantes a beide Seiten von 0 bis t integrieren.", r"\int_{v_0}^{v} dv = \int_0^{t} a\,dt"),
 S("The integral of a constant is the constant times the interval.", "Integral konstante je konstanta puta interval.", "La integral de una constante es la constante por el intervalo.", "L'intégrale d'une constante est la constante fois l'intervalle.", "Das Integral einer Konstanten ist die Konstante mal das Intervall.", r"v - v_0 = a\,t \quad\Rightarrow\quad v = v_0 + a\,t"),
])
add("Displacement (constant acceleration)", 0, [
 S("Velocity is the rate of change of position.", "Brzina je brzina promene položaja.", "La velocidad es la rapidez de cambio de la posición.", "La vitesse est la vitesse de variation de la position.", "Geschwindigkeit ist die Änderungsrate des Ortes.", r"v = \frac{ds}{dt}"),
 S("Insert v = v0 + a t and integrate from 0 to t.", "Zameni v = v0 + a t i integrališi od 0 do t.", "Sustituye v = v0 + a t e integra de 0 a t.", "Remplacer v = v0 + a t et intégrer de 0 à t.", "v = v0 + a t einsetzen und von 0 bis t integrieren.", r"s = \int_0^{t} (v_0 + a\,t')\,dt'"),
 S("Integrate term by term.", "Integrališi član po član.", "Integra término a término.", "Intégrer terme à terme.", "Term für Term integrieren.", r"s = v_0 t + \frac{1}{2} a t^{2}"),
])
add("Velocity without time", 0, [
 S("Solve v = v0 + a t for the time.", "Reši v = v0 + a t po vremenu.", "Despeja el tiempo de v = v0 + a t.", "Résoudre v = v0 + a t pour le temps.", "v = v0 + a t nach der Zeit auflösen.", r"t = \frac{v - v_0}{a}"),
 S("Insert it into s = (v0 + v) t / 2, the average velocity times the time.", "Zameni u s = (v0 + v) t / 2, srednja brzina puta vreme.", "Sustitúyelo en s = (v0 + v) t / 2, velocidad media por tiempo.", "Le reporter dans s = (v0 + v) t / 2, vitesse moyenne fois temps.", "In s = (v0 + v) t / 2 einsetzen, mittlere Geschwindigkeit mal Zeit.", r"s = \frac{v_0 + v}{2}\cdot\frac{v - v_0}{a}"),
 S("The product (v + v0)(v - v0) is a difference of squares.", "Proizvod (v + v0)(v - v0) je razlika kvadrata.", "El producto (v + v0)(v - v0) es una diferencia de cuadrados.", "Le produit (v + v0)(v - v0) est une différence de carrés.", "Das Produkt (v + v0)(v - v0) ist eine Differenz von Quadraten.", r"2 a s = v^{2} - v_0^{2} \quad\Rightarrow\quad v^{2} = v_0^{2} + 2 a s"),
])
add("Free fall: impact speed", 0, [
 S("Without friction the potential energy turns into kinetic energy.", "Bez trenja potencijalna energija prelazi u kinetičku.", "Sin rozamiento la energía potencial se convierte en cinética.", "Sans frottement, l'énergie potentielle devient cinétique.", "Ohne Reibung wird potentielle Energie zu kinetischer.", r"m g h = \frac{1}{2} m v^{2}"),
 S("The mass cancels. Solve for v.", "Masa se skraćuje. Reši po v.", "La masa se cancela. Despeja v.", "La masse se simplifie. Résoudre pour v.", "Die Masse kürzt sich. Nach v auflösen.", r"v = \sqrt{2 g h}"),
])
add("Projectile: time of flight", 0, [
 S("Vertical motion with acceleration -g.", "Vertikalno kretanje sa ubrzanjem -g.", "Movimiento vertical con aceleración -g.", "Mouvement vertical d'accélération -g.", "Vertikale Bewegung mit der Beschleunigung -g.", r"y(t) = v_0\sin\theta\, t - \frac{1}{2} g t^{2}"),
 S("The projectile is back on the ground when y = 0 (apart from t = 0).", "Projektil je opet na tlu kada je y = 0 (osim za t = 0).", "El proyectil vuelve al suelo cuando y = 0 (aparte de t = 0).", "Le projectile retombe quand y = 0 (hors t = 0).", "Das Geschoss ist wieder am Boden, wenn y = 0 (außer bei t = 0).", r"0 = t\left(v_0\sin\theta - \frac{1}{2} g t\right)"),
 S("Solve for t.", "Reši po t.", "Despeja t.", "Résoudre pour t.", "Nach t auflösen.", r"T = \frac{2 v_0\sin\theta}{g}"),
])
add("Projectile: range", 0, [
 S("Horizontally there is no acceleration, so x grows linearly with time.", "Horizontalno nema ubrzanja, pa x raste linearno sa vremenom.", "Horizontalmente no hay aceleración, así que x crece linealmente con el tiempo.", "Horizontalement il n'y a pas d'accélération : x croît linéairement.", "Horizontal gibt es keine Beschleunigung, x wächst linear mit der Zeit.", r"R = v_0\cos\theta\cdot T"),
 S("Insert the time of flight.", "Zameni vreme leta.", "Sustituye el tiempo de vuelo.", "Insérer la durée du vol.", "Flugzeit einsetzen.", r"R = v_0\cos\theta\cdot\frac{2 v_0\sin\theta}{g}"),
 S("Use the identity 2 sin(theta) cos(theta) = sin(2 theta).", "Iskoristi identitet 2 sin(theta) cos(theta) = sin(2 theta).", "Usa la identidad 2 sen(theta) cos(theta) = sen(2 theta).", "Utiliser l'identité 2 sin(theta) cos(theta) = sin(2 theta).", "Identität 2 sin(theta) cos(theta) = sin(2 theta) benutzen.", r"R = \frac{v_0^{2}\sin(2\theta)}{g}"),
])
add("Projectile: maximum height", 0, [
 S("At the top the vertical velocity is zero. Use v² = v0² + 2 a s with a = -g.", "Na vrhu je vertikalna brzina nula. Koristi v² = v0² + 2 a s sa a = -g.", "En el punto más alto la velocidad vertical es cero. Usa v² = v0² + 2 a s con a = -g.", "Au sommet la vitesse verticale est nulle. Utiliser v² = v0² + 2 a s avec a = -g.", "Am höchsten Punkt ist die vertikale Geschwindigkeit null. v² = v0² + 2 a s mit a = -g benutzen.", r"0 = (v_0\sin\theta)^{2} - 2 g H"),
 S("Solve for H.", "Reši po H.", "Despeja H.", "Résoudre pour H.", "Nach H auflösen.", r"H = \frac{v_0^{2}\sin^{2}\theta}{2 g}"),
])
add("Work–energy theorem", 0, [
 S("Write Newton's second law with a = v dv/ds.", "Napiši drugi Njutnov zakon sa a = v dv/ds.", "Escribe la segunda ley de Newton con a = v dv/ds.", "Écrire la deuxième loi de Newton avec a = v dv/ds.", "Zweites Newtonsches Gesetz mit a = v dv/ds schreiben.", r"F = m a = m v\frac{dv}{ds}"),
 S("Work is the integral of the force over the distance.", "Rad je integral sile po putu.", "El trabajo es la integral de la fuerza a lo largo del camino.", "Le travail est l'intégrale de la force le long du trajet.", "Arbeit ist das Integral der Kraft über den Weg.", r"W_{net} = \int F\,ds = \int_{v_0}^{v} m v\,dv"),
 S("Integrate.", "Integrališi.", "Integra.", "Intégrer.", "Integrieren.", r"W_{net} = \frac{1}{2} m v^{2} - \frac{1}{2} m v_0^{2}"),
])
add("Kinetic energy", 0, [
 S("Start from the work–energy theorem for a body that starts at rest (v0 = 0).", "Kreni od teoreme o radu i energiji za telo koje kreće iz mirovanja (v0 = 0).", "Parte del teorema trabajo-energía para un cuerpo que parte del reposo (v0 = 0).", "Partir du théorème travail-énergie pour un corps initialement au repos (v0 = 0).", "Vom Arbeits-Energie-Satz für einen Körper ausgehen, der aus der Ruhe startet (v0 = 0).", r"W = \frac{1}{2} m v^{2} - 0"),
 S("The work done to bring it up to speed v is stored as kinetic energy.", "Rad uložen da se telo dovede do brzine v pohranjen je kao kinetička energija.", "El trabajo realizado para llevarlo a la velocidad v se almacena como energía cinética.", "Le travail fourni pour atteindre la vitesse v est stocké en énergie cinétique.", "Die Arbeit, um es auf die Geschwindigkeit v zu bringen, ist als kinetische Energie gespeichert.", r"E_k = \frac{1}{2} m v^{2}"),
])
add("Elastic potential energy", 0, [
 S("The spring force grows linearly, F = k x. The work to stretch it from 0 to x is the area under that line.", "Sila opruge raste linearno, F = k x. Rad za istezanje od 0 do x je površina ispod te linije.", "La fuerza del resorte crece linealmente, F = k x. El trabajo para estirarlo de 0 a x es el área bajo esa recta.", "La force du ressort croît linéairement, F = k x. Le travail pour l'étirer de 0 à x est l'aire sous cette droite.", "Die Federkraft wächst linear, F = k x. Die Arbeit zum Dehnen von 0 bis x ist die Fläche unter dieser Geraden.", r"W = \int_0^{x} k x'\,dx'"),
 S("Integrate.", "Integrališi.", "Integra.", "Intégrer.", "Integrieren.", r"E_s = \frac{1}{2} k x^{2}"),
])
add("Gravitational potential energy", 0, [
 S("Lifting a body slowly needs a force equal to its weight over the height h.", "Sporo podizanje tela traži silu jednaku težini duž visine h.", "Levantar un cuerpo lentamente requiere una fuerza igual a su peso a lo largo de la altura h.", "Soulever lentement un corps demande une force égale à son poids sur la hauteur h.", "Langsames Anheben erfordert eine Kraft gleich dem Gewicht über die Höhe h.", r"W = F\,h = m g\,h"),
 S("That work is stored as potential energy (g is nearly constant near the ground).", "Taj rad se čuva kao potencijalna energija (g je skoro konstantno blizu tla).", "Ese trabajo se almacena como energía potencial (g es casi constante cerca del suelo).", "Ce travail est stocké en énergie potentielle (g est quasi constant près du sol).", "Diese Arbeit ist als potentielle Energie gespeichert (g ist nahe dem Boden fast konstant).", r"E_p = m g h"),
])
add("Centripetal acceleration", 0, [
 S("In uniform circular motion the speed v stays the same but the velocity turns by the angle omega·dt.", "U ravnomernom kružnom kretanju brzina v ostaje ista, ali se vektor brzine okreće za ugao omega·dt.", "En el movimiento circular uniforme la rapidez v no cambia, pero la velocidad gira el ángulo omega·dt.", "Dans le mouvement circulaire uniforme, la vitesse v reste la même mais le vecteur tourne de l'angle omega·dt.", "Bei gleichförmiger Kreisbewegung bleibt der Betrag v gleich, aber die Geschwindigkeit dreht sich um den Winkel omega·dt.", r"|d\vec v| \approx v\,d\phi = v\,\omega\,dt"),
 S("The change points towards the centre. Acceleration is change per time.", "Promena je usmerena ka centru. Ubrzanje je promena u jedinici vremena.", "El cambio apunta hacia el centro. La aceleración es el cambio por unidad de tiempo.", "La variation pointe vers le centre. L'accélération est la variation par unité de temps.", "Die Änderung zeigt zum Zentrum. Beschleunigung ist die Änderung pro Zeit.", r"a_c = v\,\omega"),
 S("Use v = omega r.", "Iskoristi v = omega r.", "Usa v = omega r.", "Utiliser v = omega r.", "v = omega r benutzen.", r"a_c = \frac{v^{2}}{r} = \omega^{2} r"),
])
add("Surface gravity", 0, [
 S("The weight at the surface equals the gravitational force.", "Težina na površini jednaka je gravitacionoj sili.", "El peso en la superficie es igual a la fuerza gravitatoria.", "Le poids à la surface est égal à la force gravitationnelle.", "Das Gewicht an der Oberfläche ist gleich der Gravitationskraft.", r"m g = G\frac{M m}{r^{2}}"),
 S("Cancel the mass m.", "Skrati masu m.", "Cancela la masa m.", "Simplifier la masse m.", "Masse m kürzen.", r"g = \frac{G M}{r^{2}}"),
])
add("Orbital speed", 0, [
 S("In a circular orbit gravity supplies the centripetal force.", "U kružnoj orbiti gravitacija daje centripetalnu silu.", "En una órbita circular la gravedad aporta la fuerza centrípeta.", "Sur une orbite circulaire, la gravité fournit la force centripète.", "Auf einer Kreisbahn liefert die Gravitation die Zentripetalkraft.", r"\frac{G M m}{r^{2}} = \frac{m v^{2}}{r}"),
 S("Cancel m and one factor r.", "Skrati m i jedan faktor r.", "Cancela m y un factor r.", "Simplifier m et un facteur r.", "m und einen Faktor r kürzen.", r"v = \sqrt{\frac{G M}{r}}"),
])
add("Escape speed", 0, [
 S("Escaping means the kinetic energy equals the work against gravity from r to infinity.", "Bekstvo znači da je kinetička energija jednaka radu protiv gravitacije od r do beskonačnosti.", "Escapar significa que la energía cinética iguala el trabajo contra la gravedad de r al infinito.", "S'échapper signifie que l'énergie cinétique égale le travail contre la gravité de r à l'infini.", "Entkommen heißt: kinetische Energie gleich Arbeit gegen die Gravitation von r bis unendlich.", r"\frac{1}{2} m v^{2} = \int_r^{\infty}\frac{G M m}{r'^{2}}\,dr'"),
 S("The integral equals G M m / r.", "Integral je jednak G M m / r.", "La integral vale G M m / r.", "L'intégrale vaut G M m / r.", "Das Integral ist gleich G M m / r.", r"\frac{1}{2} m v^{2} = \frac{G M m}{r}"),
 S("Solve for v.", "Reši po v.", "Despeja v.", "Résoudre pour v.", "Nach v auflösen.", r"v_{esc} = \sqrt{\frac{2 G M}{r}}"),
])
add("Kepler's third law", 0, [
 S("For a circular orbit set gravity equal to the centripetal force, with v = 2 pi r / T.", "Za kružnu orbitu izjednači gravitaciju sa centripetalnom silom, uz v = 2 pi r / T.", "Para una órbita circular iguala la gravedad a la fuerza centrípeta, con v = 2 pi r / T.", "Pour une orbite circulaire, égaler gravité et force centripète, avec v = 2 pi r / T.", "Für eine Kreisbahn Gravitation gleich Zentripetalkraft setzen, mit v = 2 pi r / T.", r"\frac{G M m}{r^{2}} = m\left(\frac{2\pi}{T}\right)^{2} r"),
 S("Solve for T squared. (For an ellipse r becomes the semi-major axis.)", "Reši po T na kvadrat. (Za elipsu r postaje velika poluosa.)", "Despeja T al cuadrado. (Para una elipse r pasa a ser el semieje mayor.)", "Résoudre pour T au carré. (Pour une ellipse r devient le demi-grand axe.)", "Nach T zum Quadrat auflösen. (Bei einer Ellipse wird r zur großen Halbachse.)", r"T^{2} = \frac{4\pi^{2} r^{3}}{G M}"),
])
add("Terminal velocity", 0, [
 S("At terminal velocity weight and drag balance, so the acceleration is zero.", "Pri graničnoj brzini težina i otpor se uravnoteže, pa je ubrzanje nula.", "A la velocidad límite el peso y la resistencia se equilibran y la aceleración es cero.", "À la vitesse limite, poids et traînée s'équilibrent : l'accélération est nulle.", "Bei der Endgeschwindigkeit halten sich Gewicht und Luftwiderstand die Waage, die Beschleunigung ist null.", r"m g = \frac{1}{2}\rho\, C_d\, A\, v_t^{2}"),
 S("Solve for v_t.", "Reši po v_t.", "Despeja v_t.", "Résoudre pour v_t.", "Nach v_t auflösen.", r"v_t = \sqrt{\frac{2 m g}{\rho\, C_d\, A}}"),
])
add("Sliding down an incline", 0, [
 S("Perpendicular to the slope there is no acceleration, so the normal force balances the weight component.", "Upravno na kosinu nema ubrzanja, pa normalna sila uravnotežuje komponentu težine.", "Perpendicular a la pendiente no hay aceleración: la normal equilibra la componente del peso.", "Perpendiculairement à la pente, pas d'accélération : la normale équilibre la composante du poids.", "Senkrecht zur Schräge gibt es keine Beschleunigung: Die Normalkraft gleicht die Gewichtskomponente aus.", r"N = m g\cos\theta"),
 S("Along the slope: weight component minus kinetic friction.", "Duž kosine: komponenta težine minus kinetičko trenje.", "A lo largo de la pendiente: componente del peso menos rozamiento cinético.", "Le long de la pente : composante du poids moins frottement cinétique.", "Entlang der Schräge: Gewichtskomponente minus Gleitreibung.", r"m a = m g\sin\theta - \mu_k N"),
 S("Insert N and divide by m.", "Zameni N i podeli sa m.", "Sustituye N y divide por m.", "Insérer N et diviser par m.", "N einsetzen und durch m teilen.", r"a = g(\sin\theta - \mu_k\cos\theta)"),
])
add("Rolling down an incline", 0, [
 S("Translation along the slope and rotation about the centre (I = k m r², a = alpha r).", "Translacija duž kosine i rotacija oko centra (I = k m r², a = alpha r).", "Traslación a lo largo de la pendiente y rotación alrededor del centro (I = k m r², a = alpha r).", "Translation le long de la pente et rotation autour du centre (I = k m r², a = alpha r).", "Translation entlang der Schräge und Rotation um den Schwerpunkt (I = k m r², a = alpha r).", r"m a = m g\sin\theta - f, \qquad f\,r = k m r^{2}\,\frac{a}{r}"),
 S("The second equation gives f = k m a. Insert it in the first.", "Druga jednačina daje f = k m a. Zameni u prvu.", "La segunda ecuación da f = k m a. Sustitúyela en la primera.", "La deuxième équation donne f = k m a. La reporter dans la première.", "Die zweite Gleichung liefert f = k m a. In die erste einsetzen.", r"m a = m g\sin\theta - k m a"),
 S("Solve for a.", "Reši po a.", "Despeja a.", "Résoudre pour a.", "Nach a auflösen.", r"a = \frac{g\sin\theta}{1 + k}"),
])
add("Uniform rod about its end", 0, [
 S("Cut the rod into slices dm = (m/L) dx at distance x from the axis. The moment of inertia adds m r² of every slice.", "Iseci štap na delove dm = (m/L) dx na rastojanju x od ose. Moment inercije sabira m r² svih delova.", "Corta la varilla en trozos dm = (m/L) dx a distancia x del eje. El momento de inercia suma m r² de cada trozo.", "Découper la tige en tranches dm = (m/L) dx à la distance x de l'axe. Le moment d'inertie additionne m r² de chaque tranche.", "Den Stab in Scheiben dm = (m/L) dx im Abstand x von der Achse zerlegen. Das Trägheitsmoment summiert m r² aller Scheiben.", r"I = \int x^{2}\,dm = \int_0^{L} x^{2}\,\frac{m}{L}\,dx"),
 S("Integrate.", "Integrališi.", "Integra.", "Intégrer.", "Integrieren.", r"I = \frac{m}{L}\cdot\frac{L^{3}}{3} = \frac{1}{3} m L^{2}"),
])
add("Uniform rod about its centre", 0, [
 S("The same integral, but the axis is in the middle: x runs from -L/2 to L/2.", "Isti integral, ali je osa u sredini: x ide od -L/2 do L/2.", "La misma integral, pero con el eje en el centro: x va de -L/2 a L/2.", "La même intégrale, mais avec l'axe au milieu : x va de -L/2 à L/2.", "Dasselbe Integral, aber die Achse liegt in der Mitte: x läuft von -L/2 bis L/2.", r"I = \frac{m}{L}\int_{-L/2}^{L/2} x^{2}\,dx"),
 S("Evaluate.", "Izračunaj.", "Evalúa.", "Calculer.", "Auswerten.", r"I = \frac{m}{L}\cdot\frac{2}{3}\left(\frac{L}{2}\right)^{3} = \frac{1}{12} m L^{2}"),
])
add("Parallel-axis theorem", 0, [
 S("Measure positions from the centre of mass: the distance to the new axis is u + d.", "Mere položaje od centra mase: rastojanje do nove ose je u + d.", "Mide las posiciones desde el centro de masa: la distancia al nuevo eje es u + d.", "Mesurer les positions depuis le centre de masse : la distance au nouvel axe est u + d.", "Orte vom Schwerpunkt aus messen: Der Abstand zur neuen Achse ist u + d.", r"I = \int (u + d)^{2}\,dm = \int u^{2}dm + 2d\int u\,dm + d^{2}\int dm"),
 S("The middle integral vanishes, because u is measured from the centre of mass.", "Srednji integral je nula, jer se u meri od centra mase.", "La integral central se anula, porque u se mide desde el centro de masa.", "L'intégrale du milieu s'annule, car u est mesuré depuis le centre de masse.", "Das mittlere Integral verschwindet, weil u vom Schwerpunkt aus gemessen wird.", r"I = I_{cm} + m d^{2}"),
])
add("Rotational kinetic energy", 0, [
 S("Every piece of mass m_i moves with v_i = omega r_i.", "Svaki deo mase m_i kreće se brzinom v_i = omega r_i.", "Cada trozo de masa m_i se mueve con v_i = omega r_i.", "Chaque morceau de masse m_i se déplace à v_i = omega r_i.", "Jedes Massenstück m_i bewegt sich mit v_i = omega r_i.", r"E_r = \sum \frac{1}{2} m_i v_i^{2} = \frac{1}{2}\,\omega^{2}\sum m_i r_i^{2}"),
 S("The sum is the moment of inertia.", "Zbir je moment inercije.", "La suma es el momento de inercia.", "La somme est le moment d'inertie.", "Die Summe ist das Trägheitsmoment.", r"E_r = \frac{1}{2} I\,\omega^{2}"),
])
add("Spring–mass period", 0, [
 S("Newton's second law with Hooke's law.", "Drugi Njutnov zakon sa Hukovim zakonom.", "Segunda ley de Newton con la ley de Hooke.", "Deuxième loi de Newton avec la loi de Hooke.", "Zweites Newtonsches Gesetz mit dem Hookeschen Gesetz.", r"m\,\ddot{x} = -k\,x"),
 S("Try x = A cos(omega t). Two derivatives give -omega² x.", "Probaj x = A cos(omega t). Dva izvoda daju -omega² x.", "Prueba x = A cos(omega t). Dos derivadas dan -omega² x.", "Essayer x = A cos(omega t). Deux dérivées donnent -omega² x.", "x = A cos(omega t) ansetzen. Zwei Ableitungen ergeben -omega² x.", r"-m\omega^{2}x = -k x \quad\Rightarrow\quad \omega = \sqrt{\frac{k}{m}}"),
 S("The period is 2 pi / omega.", "Period je 2 pi / omega.", "El período es 2 pi / omega.", "La période est 2 pi / omega.", "Die Periode ist 2 pi / omega.", r"T = \frac{2\pi}{\omega} = 2\pi\sqrt{\frac{m}{k}}"),
])
add("Pendulum period", 0, [
 S("Along the arc gravity pulls back with m g sin(theta). For small angles sin(theta) is about theta.", "Duž luka gravitacija vraća sa m g sin(theta). Za male uglove sin(theta) je približno theta.", "A lo largo del arco la gravedad restituye con m g sen(theta). Para ángulos pequeños sen(theta) es casi theta.", "Le long de l'arc, la gravité rappelle avec m g sin(theta). Pour de petits angles sin(theta) vaut presque theta.", "Entlang des Bogens zieht die Gravitation mit m g sin(theta) zurück. Für kleine Winkel ist sin(theta) etwa theta.", r"m L\,\ddot{\theta} = -m g\sin\theta \approx -m g\,\theta"),
 S("This is the spring equation with omega² = g / L.", "To je jednačina opruge sa omega² = g / L.", "Es la ecuación del resorte con omega² = g / L.", "C'est l'équation du ressort avec omega² = g / L.", "Das ist die Federgleichung mit omega² = g / L.", r"\ddot{\theta} = -\frac{g}{L}\,\theta \quad\Rightarrow\quad \omega = \sqrt{\frac{g}{L}}"),
 S("Period.", "Period.", "Período.", "Période.", "Periode.", r"T = 2\pi\sqrt{\frac{L}{g}}"),
])
add("Doppler effect (source approaching)", 0, [
 S("In one period T the source advances v_s T towards the observer, so the wavelength is shortened.", "Za jedan period T izvor se primakne za v_s T ka posmatraču, pa se talasna dužina skraćuje.", "En un período T la fuente avanza v_s T hacia el observador, así que la longitud de onda se acorta.", "En une période T la source avance de v_s T vers l'observateur : la longueur d'onde diminue.", "In einer Periode T rückt die Quelle um v_s T auf den Beobachter zu, die Wellenlänge wird kürzer.", r"\lambda' = (v - v_s)\,T = \frac{v - v_s}{f}"),
 S("The observer hears the wave speed divided by the shortened wavelength.", "Posmatrač čuje brzinu talasa podeljenu skraćenom talasnom dužinom.", "El observador oye la velocidad de la onda dividida por la longitud de onda acortada.", "L'observateur entend la vitesse de l'onde divisée par la longueur d'onde réduite.", "Der Beobachter hört die Wellengeschwindigkeit geteilt durch die verkürzte Wellenlänge.", r"f' = \frac{v}{\lambda'} = f\,\frac{v}{v - v_s}"),
])
